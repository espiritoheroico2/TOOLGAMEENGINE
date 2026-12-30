#!/usr/bin/env python3
"""Modulo de pesquisa web multi-fonte do mge_bot (stdlib puro, sem bypass de CAPTCHA)."""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
import html
import json
import os
import re
import urllib.error
import urllib.parse
import urllib.request
import webbrowser
import xml.etree.ElementTree as ET

UA = "ToolEngine-MgeBot/1.0 (+https://github.com)"
DEFAULT_SOURCES = "ddg,so,gh,gh_issues,wiki,arxiv,hn,openalex"
BROWSER_URLS = {
    "google": "https://www.google.com/search?q={q}",
    "perplexity": "https://www.perplexity.ai/search?q={q}",
    "yahoo": "https://search.yahoo.com/search?p={q}",
    "ddg": "https://duckduckgo.com/?q={q}",
    "github": "https://github.com/search?q={q}",
}


def _fetch(url: str, timeout: float, accept: str = "application/json",
           data: bytes | None = None, extra_headers: dict[str, str] | None = None) -> str:
    hdrs = {"User-Agent": UA, "Accept": accept}
    if data is not None:
        hdrs["Content-Type"] = "application/json"
    if extra_headers:
        hdrs.update(extra_headers)
    req = urllib.request.Request(url, data=data, headers=hdrs)
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return resp.read().decode("utf-8", errors="replace")


def parse_ddg_json(raw: str, limit: int) -> list[dict]:
    data = json.loads(raw)
    out: list[dict] = []
    if data.get("AbstractText"):
        out.append({"title": data.get("Heading") or "DuckDuckGo", "url": data.get("AbstractURL", ""),
                    "snippet": data["AbstractText"][:180]})
    for item in data.get("RelatedTopics", []):
        if len(out) >= limit:
            break
        if isinstance(item, dict) and item.get("FirstURL"):
            out.append({"title": item.get("Text", "")[:90], "url": item["FirstURL"], "snippet": ""})
        elif isinstance(item, dict) and item.get("Topics"):
            for sub in item["Topics"]:
                if len(out) < limit and sub.get("FirstURL"):
                    out.append({"title": sub.get("Text", "")[:90], "url": sub["FirstURL"], "snippet": ""})
    return out[:limit]


def parse_ddg_html(raw: str, limit: int) -> list[dict]:
    pat = re.compile(r'<a[^>]+class="result__a"[^>]+href="([^"]+)"[^>]*>(.*?)</a>', re.DOTALL)
    out: list[dict] = []
    for href, title in pat.findall(raw):
        out.append({"title": html.unescape(re.sub(r"<[^>]+>", "", title)).strip(), "url": html.unescape(href), "snippet": ""})
        if len(out) >= limit:
            break
    return out


def parse_so_json(raw: str, limit: int) -> list[dict]:
    return [{"title": html.unescape(i.get("title", "")), "url": i.get("link", ""),
             "snippet": f"score={i.get('score', 0)} answered={i.get('is_answered', False)}"}
            for i in json.loads(raw).get("items", [])[:limit]]


def parse_gh_json(raw: str, limit: int) -> list[dict]:
    return [{"title": f"{i.get('full_name', '')} (*{i.get('stargazers_count', 0)})",
             "url": i.get("html_url", ""), "snippet": (i.get("description") or "")[:140]}
            for i in json.loads(raw).get("items", [])[:limit]]


def parse_gh_issues_json(raw: str, limit: int) -> list[dict]:
    return [{"title": i.get("title", ""), "url": i.get("html_url", ""),
             "snippet": f"state={i.get('state', '')} comments={i.get('comments', 0)}"}
            for i in json.loads(raw).get("items", [])[:limit]]


def parse_wiki_json(raw: str, limit: int) -> list[dict]:
    data = json.loads(raw)
    titles, descs, urls = (data[1] if len(data) > 1 else []), (data[2] if len(data) > 2 else []), (data[3] if len(data) > 3 else [])
    return [{"title": t, "url": urls[i] if i < len(urls) else "", "snippet": (descs[i] if i < len(descs) else "")[:140]}
            for i, t in enumerate(titles[:limit])]


def parse_arxiv_xml(raw: str, limit: int) -> list[dict]:
    ns = {"a": "http://www.w3.org/2005/Atom"}
    return [{"title": " ".join((e.findtext("a:title", "", ns) or "").split()),
             "url": (e.findtext("a:id", "", ns) or "").strip(),
             "snippet": " ".join((e.findtext("a:summary", "", ns) or "").split())[:140]}
            for e in ET.fromstring(raw).findall("a:entry", ns)[:limit]]


def parse_hn_json(raw: str, limit: int) -> list[dict]:
    out: list[dict] = []
    for h in json.loads(raw).get("hits", [])[:limit]:
        url = h.get("url") or f"https://news.ycombinator.com/item?id={h.get('objectID', '')}"
        out.append({"title": h.get("title", ""), "url": url,
                    "snippet": f"points={h.get('points', 0)} comments={h.get('num_comments', 0)}"})
    return out


def parse_openalex_json(raw: str, limit: int) -> list[dict]:
    out: list[dict] = []
    for w in json.loads(raw).get("results", [])[:limit]:
        oa = (w.get("open_access") or {}).get("oa_url")
        url = oa or w.get("doi") or w.get("id", "")
        out.append({"title": w.get("display_name") or w.get("title", ""), "url": url,
                    "snippet": f"year={w.get('publication_year', '')} cited={w.get('cited_by_count', 0)}"})
    return out


def parse_tavily_json(raw: str, limit: int) -> list[dict]:
    return [{"title": r.get("title", ""), "url": r.get("url", ""), "snippet": (r.get("content") or "")[:140]}
            for r in json.loads(raw).get("results", [])[:limit]]


def parse_exa_json(raw: str, limit: int) -> list[dict]:
    return [{"title": r.get("title", ""), "url": r.get("url", ""), "snippet": (r.get("text") or "")[:140]}
            for r in json.loads(raw).get("results", [])[:limit]]


def parse_searxng_json(raw: str, limit: int) -> list[dict]:
    return [{"title": r.get("title", ""), "url": r.get("url", ""), "snippet": (r.get("content") or "")[:140]}
            for r in json.loads(raw).get("results", [])[:limit]]


def _query_optional(src: str, query: str, limit: int, timeout: float) -> list[dict] | None:
    if src == "tavily":
        key = os.environ.get("TAVILY_API_KEY", "").strip()
        if not key:
            raise ValueError("TAVILY_API_KEY ausente")
        body = json.dumps({"api_key": key, "query": query, "max_results": limit}).encode("utf-8")
        return parse_tavily_json(_fetch("https://api.tavily.com/search", timeout, data=body), limit)
    if src == "exa":
        key = os.environ.get("EXA_API_KEY", "").strip()
        if not key:
            raise ValueError("EXA_API_KEY ausente")
        body = json.dumps({"query": query, "numResults": limit}).encode("utf-8")
        return parse_exa_json(_fetch("https://api.exa.ai/search", timeout, data=body, extra_headers={"x-api-key": key}), limit)
    if src == "searxng":
        base = os.environ.get("SEARXNG_URL", "").strip().rstrip("/")
        if not base:
            raise ValueError("SEARXNG_URL ausente")
        return parse_searxng_json(_fetch(f"{base}/search?q={urllib.parse.quote_plus(query)}&format=json", timeout), limit)
    return None


def _query_one(src: str, query: str, limit: int, timeout: float) -> dict:
    q = urllib.parse.quote_plus(query)
    try:
        opt = _query_optional(src, query, limit, timeout)
        if opt is not None:
            items = opt
        elif src == "ddg":
            items = parse_ddg_json(_fetch(f"https://api.duckduckgo.com/?q={q}&format=json&no_html=1", timeout), limit)
            if not items:
                items = parse_ddg_html(_fetch(f"https://html.duckduckgo.com/html/?q={q}", timeout, "text/html"), limit)
        elif src == "so":
            items = parse_so_json(_fetch(f"https://api.stackexchange.com/2.3/search/advanced?order=desc&sort=relevance&site=stackoverflow&pagesize={limit}&q={q}", timeout), limit)
        elif src == "gh":
            items = parse_gh_json(_fetch(f"https://api.github.com/search/repositories?q={q}&per_page={limit}", timeout), limit)
        elif src == "gh_issues":
            items = parse_gh_issues_json(_fetch(f"https://api.github.com/search/issues?q={q}&per_page={limit}", timeout), limit)
        elif src == "wiki":
            items = parse_wiki_json(_fetch(f"https://en.wikipedia.org/w/api.php?action=opensearch&search={q}&limit={limit}&format=json", timeout), limit)
        elif src == "arxiv":
            items = parse_arxiv_xml(_fetch(f"https://export.arxiv.org/api/query?search_query=all:{q}&max_results={limit}", timeout, "application/atom+xml"), limit)
        elif src == "hn":
            items = parse_hn_json(_fetch(f"https://hn.algolia.com/api/v1/search?query={q}&tags=story&hitsPerPage={limit}", timeout), limit)
        elif src == "openalex":
            items = parse_openalex_json(_fetch(f"https://api.openalex.org/works?search={q}&per-page={limit}", timeout), limit)
        else:
            return {"source": src, "status": "ERRO_FONTE", "items": []}
        return {"source": src, "status": "OK", "items": items}
    except (urllib.error.HTTPError, urllib.error.URLError, TimeoutError, OSError, ValueError, ET.ParseError) as exc:
        return {"source": src, "status": "INDISPONIVEL/BLOQUEADO", "error": str(exc)[:100], "items": []}


def _open_browser_tabs(query: str, engines_csv: str) -> list[str]:
    q = urllib.parse.quote_plus(query)
    opened: list[str] = []
    for eng in [e.strip().lower() for e in engines_csv.split(",") if e.strip()]:
        tmpl = BROWSER_URLS.get(eng)
        if tmpl:
            url = tmpl.format(q=q)
            webbrowser.open_new_tab(url)
            opened.append(url)
    return opened


def cmd_web(args: argparse.Namespace) -> int:
    sources = [s.strip().lower() for s in args.sources.split(",") if s.strip()]
    if args.sources == DEFAULT_SOURCES:
        for opt, env in (("tavily", "TAVILY_API_KEY"), ("exa", "EXA_API_KEY"), ("searxng", "SEARXNG_URL")):
            if os.environ.get(env, "").strip() and opt not in sources:
                sources.append(opt)
    with ThreadPoolExecutor(max_workers=max(1, len(sources))) as pool:
        results = list(pool.map(lambda s: _query_one(s, args.query, args.limit, args.timeout), sources))
    opened = _open_browser_tabs(args.query, args.browser_engines) if args.open_browser else []
    if args.json:
        print(json.dumps({"query": args.query, "results": results, "browser_urls": opened}, ensure_ascii=False, indent=2))
        return 0
    for r in results:
        print(f"=== {r['source'].upper()} [{r['status']}] ({len(r['items'])}) ===")
        if r["status"] != "OK" and r.get("error"):
            print(f"  motivo: {r['error']}")
        for it in r["items"]:
            print(f"  - {it['title']}\n    {it['url']}")
            if it.get("snippet"):
                print(f"    {it['snippet']}")
    if opened:
        print(f"\nAbas abertas no navegador: {len(opened)}")
    return 0


def register(sub: argparse._SubParsersAction) -> None:
    p = sub.add_parser("web", help="Pesquisa web multi-fonte em paralelo (sem bypass de CAPTCHA)")
    p.add_argument("query", help="Pergunta ou termos de busca")
    p.add_argument("--sources", default=DEFAULT_SOURCES)
    p.add_argument("--limit", type=int, default=5)
    p.add_argument("--timeout", type=float, default=8.0)
    p.add_argument("--json", action="store_true")
    p.add_argument("--open-browser", action="store_true")
    p.add_argument("--browser-engines", default="google,perplexity,yahoo,ddg,github")
    p.set_defaults(func=cmd_web)
