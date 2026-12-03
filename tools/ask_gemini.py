#!/usr/bin/env python3
"""Ask Google Gemini a question from the shell (used by Claude subagents).

Usage:
  python tools/ask_gemini.py "pergunta"
  python tools/ask_gemini.py -f engine/foo.cpp -f engine/foo.hpp "revise este código"
  echo "pergunta" | python tools/ask_gemini.py
Options:
  -m/--model   model id (default: $GEMINI_MODEL or gemini-3.8-flash)
  -f/--file    attach a text file's contents (repeatable)
  -s/--system  system instruction
  --max-tokens output token limit (default 8192)

Needs GEMINI_API_KEY in the environment. Standard library only.
"""
import argparse
import json
import os
import sys
import time
import urllib.error
import urllib.request

DEFAULT_MODEL = os.environ.get("GEMINI_MODEL", "gemini-3.8-flash")
FALLBACK_MODEL = "gemini-3.5-flash-lite"
URL = "https://generativelanguage.googleapis.com/v1beta/models/{}:generateContent"


def main() -> int:
    ap = argparse.ArgumentParser(description="Ask Gemini from the shell.")
    ap.add_argument("prompt", nargs="*", help="prompt text (or read from stdin)")
    ap.add_argument("-m", "--model", default=DEFAULT_MODEL)
    ap.add_argument("-f", "--file", action="append", default=[])
    ap.add_argument("-s", "--system")
    ap.add_argument("--max-tokens", type=int, default=8192)
    args = ap.parse_args()

    key = os.environ.get("GEMINI_API_KEY")
    if not key:
        print("error: GEMINI_API_KEY is not set", file=sys.stderr)
        return 2

    prompt = " ".join(args.prompt).strip()
    if not prompt and not sys.stdin.isatty():
        prompt = sys.stdin.read().strip()
    if not prompt:
        ap.error("no prompt given")

    parts = []
    for path in args.file:
        with open(path, encoding="utf-8", errors="replace") as fh:
            parts.append(f"=== FILE: {path} ===\n{fh.read()}\n=== END FILE ===")
    parts.append(prompt)

    body = {
        "contents": [{"role": "user", "parts": [{"text": "\n\n".join(parts)}]}],
        "generationConfig": {"maxOutputTokens": args.max_tokens},
    }
    if args.system:
        body["systemInstruction"] = {"parts": [{"text": args.system}]}

    payload = json.dumps(body).encode("utf-8")
    # Busy models (503/429) get two retries, then we fall back to a lighter model.
    attempts = [args.model] * 3
    if args.model != FALLBACK_MODEL:
        attempts.append(FALLBACK_MODEL)
    data = None
    for i, model in enumerate(attempts):
        req = urllib.request.Request(
            URL.format(model),
            data=payload,
            headers={"Content-Type": "application/json", "x-goog-api-key": key},
        )
        try:
            with urllib.request.urlopen(req, timeout=300) as resp:
                data = json.load(resp)
            break
        except urllib.error.HTTPError as e:
            msg = e.read().decode("utf-8", "replace")
            if e.code in (429, 503) and i + 1 < len(attempts):
                print(f"[{model} busy (HTTP {e.code}), retrying with {attempts[i + 1]}]", file=sys.stderr)
                time.sleep(2 * (i + 1))
                continue
            print(f"error: HTTP {e.code}: {msg}", file=sys.stderr)
            return 1
        except urllib.error.URLError as e:
            print(f"error: {e.reason}", file=sys.stderr)
            return 1

    cands = data.get("candidates") or []
    if not cands:
        print(f"error: no candidates: {json.dumps(data)[:500]}", file=sys.stderr)
        return 1
    text = "".join(p.get("text", "") for p in cands[0].get("content", {}).get("parts", []))
    sys.stdout.reconfigure(encoding="utf-8")
    print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
