#!/usr/bin/env python3
# Agente local: o Qwen do bionic (LM Studio, localhost:1235) procura codigo no repo com ferramentas so-leitura
# (grep, read, list) e, com --allow-edit, troca texto exato. Serve para economizar tokens do Claude em varreduras.
# O Qwen nao devolve tool_calls estruturado: escreve <tools>{"name":..,"arguments":{..}}</tools> no texto; este
# laco le esse bloco, executa e devolve o resultado. Uso:
#   python tools/bionic_agent.py "onde o Sprite Editor cria a textura da imagem?" [--steps 12] [--allow-edit]
import argparse, json, os, re, shutil, subprocess, sys, urllib.request

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
URL = "http://localhost:1235/v1/chat/completions"
MODEL = "qwen2.5-coder-7b-instruct-128k"   # sempre pelo nome: pedir outro modelo faz o LM Studio carregar (JIT)
SKIP_DIRS = {".git", "out", "build", "node_modules", ".superpowers", "Projeto Final", "DiligentCore", "_deps"}
MAX_OUT = 6000        # caracteres por resultado de ferramenta
CTX_BUDGET = 60000    # caracteres na conversa (~17k tokens; o modelo esta carregado com 27k de contexto)

SYSTEM = """You are a code search agent for a C++20 game engine repo (editor headers in apps/editor, engine in engine/,
UI library in third_party/SpriteUi, HLSL shaders in assets/shaders). Paths are relative to the repo root.
To use a tool, reply with ONLY one block, nothing else:
<tools>{"name": "<tool>", "arguments": {...}}</tools>
Tools:
- grep {"pattern": "<regex>", "path": "<dir or file, optional>", "glob": "<like *.hpp, optional>"} -> matching lines file:line:text
- read {"path": "<file>", "start": <first line, 1-based>, "count": <max 150>} -> numbered lines
- list {"path": "<dir>"} -> entries
- edit {"path": "<file>", "old": "<exact text, must be unique>", "new": "<replacement>"} -> only if enabled
When you know the answer, reply with <final>YOUR FULL EXPLANATION HERE</final> (several sentences): short, with file:line for every claim, and say what you did not verify.
Do not guess: search first. Read only the lines you need."""


def safe_path(p):
    full = os.path.abspath(os.path.join(ROOT, p or "."))
    if os.path.commonpath([full, ROOT]) != ROOT:
        raise ValueError("path outside the repo")
    return full


def clip(s):
    return s if len(s) <= MAX_OUT else s[:MAX_OUT] + f"\n[... cortado, {len(s) - MAX_OUT} caracteres a mais: refine a busca]"


def t_grep(a):
    pat, base = a.get("pattern", ""), safe_path(a.get("path", "."))
    if not pat:
        return "error: empty pattern"
    rg = shutil.which("rg")
    if rg:
        cmd = [rg, "-n", "--no-heading", "-m", "30", "-M", "300"]
        for d in SKIP_DIRS:
            cmd += ["-g", f"!{d}/**"]
        if a.get("glob"):
            cmd += ["-g", a["glob"]]
        cmd += ["-e", pat, base]
        out = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
    else:   # sem ripgrep: varredura em python (mais lenta)
        rx, lines = re.compile(pat), []
        import fnmatch
        for dp, dns, fns in os.walk(base):
            dns[:] = [d for d in dns if d not in SKIP_DIRS]
            for fn in fns:
                if a.get("glob") and not fnmatch.fnmatch(fn, a["glob"]):
                    continue
                fp = os.path.join(dp, fn)
                try:
                    with open(fp, encoding="utf-8", errors="replace") as f:
                        for i, ln in enumerate(f, 1):
                            if rx.search(ln):
                                lines.append(f"{fp}:{i}:{ln.rstrip()[:300]}")
                except OSError:
                    pass
            if len(lines) > 400:
                break
        out = "\n".join(lines)
    out = out.replace(ROOT + os.sep, "").replace(ROOT, "")
    return clip(out) or "no matches"


def t_read(a):
    fp = safe_path(a.get("path", ""))
    start, count = max(1, int(a.get("start", 1))), min(150, max(1, int(a.get("count", 80))))
    with open(fp, encoding="utf-8", errors="replace") as f:
        lines = f.readlines()
    seg = lines[start - 1:start - 1 + count]
    return clip("".join(f"{start + i}\t{l}" for i, l in enumerate(seg))) + f"\n[{len(lines)} lines total]"


def t_list(a):
    fp = safe_path(a.get("path", "."))
    return clip("\n".join(sorted(e + ("/" if os.path.isdir(os.path.join(fp, e)) else "") for e in os.listdir(fp))))


def t_edit(a, allowed):
    if not allowed:
        return "error: editing is disabled in this run; describe the change in <final> instead"
    fp = safe_path(a.get("path", ""))
    old, new = a.get("old", ""), a.get("new", "")
    with open(fp, encoding="utf-8", newline="") as f:
        src = f.read()
    n = src.count(old) if old else 0
    if n != 1:
        return f"error: 'old' found {n} times; it must match exactly once"
    with open(fp, "w", encoding="utf-8", newline="") as f:
        f.write(src.replace(old, new, 1))
    print(f"[edit] {os.path.relpath(fp, ROOT)}", file=sys.stderr)
    return "ok"


def ask(messages):
    body = json.dumps({"model": MODEL, "messages": messages, "max_tokens": 900, "temperature": 0.1}).encode()
    req = urllib.request.Request(URL, body, {"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=300) as r:
        return json.load(r)["choices"][0]["message"].get("content") or ""


def parse_call(text):
    # O Qwen varia o embrulho (<tools>, <matching>, ```json) e as vezes poe os argumentos soltos: aceita qualquer
    # objeto JSON com "name" de uma ferramenta conhecida.
    dec = json.JSONDecoder()
    for m in re.finditer(r"\{", text):
        try:
            obj, _ = dec.raw_decode(text, m.start())
        except json.JSONDecodeError:
            continue
        if isinstance(obj, dict) and obj.get("name") in ("grep", "read", "list", "edit"):
            args = obj.get("arguments")
            if not isinstance(args, dict):
                args = {k: v for k, v in obj.items() if k != "name"}
            return {"name": obj["name"], "arguments": args}
    return None


def check_refs(answer):
    # Confere cada "arquivo:linha" citado: modelo de 7B inventa caminhos. Marca o que nao existe.
    notes = []
    for path, line in set(re.findall(r"([\w./\\-]+\.(?:hpp|cpp|h|hlsl|py|cmake|txt|md))(?::(\d+))?", answer)):
        fp = os.path.join(ROOT, path)
        if not os.path.isfile(fp):
            notes.append(f"NAO EXISTE: {path}")
            continue
        with open(fp, encoding="utf-8", errors="replace") as f:
            n = sum(1 for _ in f)
        if line and int(line) > n:
            notes.append(f"LINHA FORA: {path}:{line} (arquivo tem {n})")
    return ("\n[verificacao] " + "; ".join(notes)) if notes else "\n[verificacao] caminhos citados existem"


def trim(messages):
    # Mantem system + tarefa; resultados antigos viram um marcador quando a conversa passa do orcamento.
    i = 2
    while sum(len(m["content"]) for m in messages) > CTX_BUDGET and i < len(messages) - 2:
        if messages[i]["role"] == "user" and not messages[i]["content"].startswith("[resultado antigo"):
            messages[i]["content"] = "[resultado antigo removido para caber no contexto]"
        i += 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("task")
    ap.add_argument("--steps", type=int, default=12)
    ap.add_argument("--allow-edit", action="store_true")
    ap.add_argument("--verbose", action="store_true")
    ap.add_argument("--file", action="append", default=[],
                    help="modo leitor (o forte do 7B): entrega arquivo[:ini-fim] numerado no prompt e responde de uma vez")
    args = ap.parse_args()
    if args.file:   # sem ferramentas: o modelo so le o que recebeu e aponta as linhas
        parts = []
        for spec in args.file:
            m = re.match(r"(.+?)(?::(\d+)-(\d+))?$", spec)
            fp, lo = safe_path(m.group(1)), int(m.group(2) or 1)
            with open(fp, encoding="utf-8", errors="replace") as f:
                lines = f.readlines()
            hi = int(m.group(3) or len(lines))
            parts.append(f"=== {os.path.relpath(fp, ROOT)} (lines {lo}-{hi}) ===\n" + "".join(f"{lo + i}\t{l}" for i, l in enumerate(lines[lo - 1:hi])))
        body = "\n".join(parts)
        if len(body) > CTX_BUDGET:
            print(f"erro: trecho com {len(body)} caracteres passa do orcamento {CTX_BUDGET}; use arquivo:ini-fim", file=sys.stderr)
            return 2
        sysmsg = "You read C++/HLSL source given with line numbers and answer precisely. Cite file:line for every claim. Only use what is in the given text; if it is not there, say 'not in the given text'."
        answer = ask([{"role": "system", "content": sysmsg}, {"role": "user", "content": body + "\n\nQUESTION: " + args.task}]).strip()
        print(answer + check_refs(answer))
        return 0
    messages = [{"role": "system", "content": SYSTEM}, {"role": "user", "content": args.task}]
    tools = {"grep": t_grep, "read": t_read, "list": t_list}
    used = 0
    seen = {}
    for step in range(args.steps):
        reply = ask(messages)
        fin = re.search(r"<final>(.*?)(</final>|$)", reply, re.S)
        call = parse_call(reply)
        if not call:
            if used == 0:   # resposta sem nenhuma busca = chute: exige ferramenta
                messages.append({"role": "assistant", "content": reply})
                messages.append({"role": "user", "content": "You did not use any tool, so that answer is a guess. Call grep first, using exactly <tools>{\"name\": \"grep\", \"arguments\": {\"pattern\": \"...\"}}</tools>."})
                continue
            answer = (fin.group(1) if fin else reply).strip()
            if len(answer) < 60 and step < args.steps - 1:   # "answer"/vazio: copiou o exemplo em vez de responder
                messages.append({"role": "assistant", "content": reply})
                messages.append({"role": "user", "content": "That is not an answer. Read the relevant lines with the read tool if needed, then write the real explanation inside <final>...</final>, with file:line."})
                continue
            print(answer + check_refs(answer))
            return 0
        used += 1
        name, a = call.get("name"), call.get("arguments") or {}
        key = json.dumps(call, sort_keys=True)
        if key in seen:   # 7B repete a mesma chamada em laco: avisa uma vez, na segunda forca a resposta
            seen[key] += 1
            messages.append({"role": "assistant", "content": reply})
            if seen[key] >= 3:
                break
            messages.append({"role": "user", "content": "You already ran exactly this call; its result is above. Use a DIFFERENT call (read the lines you need) or reply with <final>your full explanation</final>."})
            continue
        seen[key] = 1
        try:
            result = t_edit(a, args.allow_edit) if name == "edit" else tools[name](a) if name in tools else f"error: unknown tool {name}"
        except Exception as e:   # ferramenta falhou: o modelo recebe o erro e tenta outro caminho
            result = f"error: {e}"
        if args.verbose:
            print(f"[{step + 1}] {name} {json.dumps(a)[:160]} -> {len(result)} chars", file=sys.stderr)
        messages.append({"role": "assistant", "content": reply})
        messages.append({"role": "user", "content": f"Tool result ({name}):\n{result}"})
        trim(messages)
    messages.append({"role": "user", "content": "Stop searching. Reply now with <final>what you found so far</final>, with file:line."})
    answer = re.sub(r"</?final>", "", ask(messages)).strip()
    print(answer + check_refs(answer))
    return 0


if __name__ == "__main__":
    sys.exit(main())
