#!/usr/bin/env python3
"""Auto-teste rapido para tools/bot/mge_bot.py (valida scan, api, precheck e context)."""

from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
BOT = [sys.executable, str(ROOT / "tools" / "bot" / "mge_bot.py")]
sys.path.insert(0, str(ROOT / "tools" / "bot"))
import bot_web  # noqa: E402


def run_bot(*args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run([*BOT, *args], cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")


def main() -> int:
    # 1) scan --json
    r_scan = run_bot("scan", "--json")
    assert r_scan.returncode == 0, f"scan falhou: {r_scan.stderr}\n{r_scan.stdout}"
    payload = json.loads(r_scan.stdout)
    assert payload["ok"] is True and len(payload["checks"]) == 5 and len(payload["largest_files"]) == 10

    # 2) api UiGpuBackend usingUber
    r_api = run_bot("api", "UiGpuBackend", "usingUber")
    assert r_api.returncode == 0 and "usingUber" in r_api.stdout, f"api falhou: {r_api.stdout}"

    # 3) precheck positivo em arquivos reais + negativo em arquivo temporario com defeitos
    r_pre_ok = run_bot("precheck", "apps/editor/ui_retained_cache.hpp", "apps/editor/ui_gpu_sink.hpp")
    assert r_pre_ok.returncode == 0, f"precheck valido falhou: {r_pre_ok.stdout}"

    with tempfile.NamedTemporaryFile("w", suffix=".hpp", dir=ROOT / "apps" / "editor", delete=False, encoding="utf-8") as tf:
        tmp_path = Path(tf.name)
        tf.write('#include "nao_existe_12345.hpp"\nvoid f() { auto* p = std::getenv("X"); }\n')
    try:
        r_pre_bad = run_bot("precheck", tmp_path.relative_to(ROOT).as_posix())
        assert r_pre_bad.returncode != 0, "precheck deveria falhar para header sem pragma/cstdlib/include invalido"
        assert "pragma once" in r_pre_bad.stdout and "cstdlib" in r_pre_bad.stdout and "nao_existe_12345.hpp" in r_pre_bad.stdout
    finally:
        tmp_path.unlink(missing_ok=True)

    # 4) context
    r_ctx = run_bot("context", "RetainedUiCache", "--limit", "5")
    assert r_ctx.returncode == 0 and "Definicoes" in r_ctx.stdout and "Testes" in r_ctx.stdout, f"context falhou: {r_ctx.stdout}"

    r_ctx2 = run_bot("context", "PlayWorldSnapshot", "--limit", "8")
    assert r_ctx2.returncode == 0, f"context PlayWorldSnapshot falhou: {r_ctx2.stdout}"
    non_empty = sum(
        1 for sec in ("Definicoes", "Chamadores", "Testes", "Documentos")
        if f"=== {sec} (" in r_ctx2.stdout and f"=== {sec} (0) ===" not in r_ctx2.stdout
    )
    assert non_empty >= 3, f"esperava >= 3 secoes preenchidas para PlayWorldSnapshot, veio:\n{r_ctx2.stdout}"

    r_ctx3 = run_bot("context", "playworldsnapshot captureplaysnapshot", "--limit", "5")
    assert r_ctx3.returncode == 0 and "play_snapshot.hpp" in r_ctx3.stdout, f"context multi-palavra falhou:\n{r_ctx3.stdout}"

    # 5) 12 comandos V2 (sem traceback; valida saida estruturada esperada)
    t0 = time.perf_counter()
    v2_cases = [
        (["symbols", "PlayWorldSnapshot", "--json"], lambda r: r.returncode == 0 and "PlayWorldSnapshot" in r.stdout),
        (["pch-audit", "apps/editor/CMakeLists.txt", "editor_state.hpp"], lambda r: r.returncode in (0, 1) and len(r.stdout.strip()) > 0),
        (["diff-check"], lambda r: r.returncode in (0, 1) and len((r.stdout + r.stderr).strip()) > 0),
        (["diff-audit", "apps/editor/ui_retained_cache.hpp"], lambda r: r.returncode in (0, 1) and len((r.stdout + r.stderr).strip()) > 0),
        (["sync-docs"], lambda r: r.returncode in (0, 1) and len((r.stdout + r.stderr).strip()) > 0),
        (["shader-parity"], lambda r: r.returncode in (0, 1) and len((r.stdout + r.stderr).strip()) > 0),
        (["ui-contrast"], lambda r: r.returncode in (0, 1) and len((r.stdout + r.stderr).strip()) > 0),
        (["ui-lint", "--limit", "5"], lambda r: r.returncode in (0, 1) and len((r.stdout + r.stderr).strip()) > 0),
        (["ui-i18n"], lambda r: r.returncode in (0, 1) and len((r.stdout + r.stderr).strip()) > 0),
        (["deps", "ui_retained_cache.hpp", "--layers"], lambda r: r.returncode == 0 and "DEPS" in r.stdout),
        (["corda", "usingUber", "--depth", "2"], lambda r: r.returncode == 0 and "CORDA" in r.stdout),
        (["hotspots", "--json"], lambda r: r.returncode == 0 and json.loads(r.stdout)["funcs_gt_80"]),
    ]
    with ThreadPoolExecutor(max_workers=4) as pool:   # comandos so leem: podem rodar juntos
        done = list(pool.map(lambda c: run_bot(*c[0]), v2_cases))
    for (argv, pred), res in zip(v2_cases, done):
        assert "Traceback" not in res.stderr, f"traceback em {argv}: {res.stderr}"
        assert pred(res), f"falhou {argv} (rc={res.returncode}):\nOUT:{res.stdout}\nERR:{res.stderr}"

    # 6) bot_web: parsing offline + 1 busca real leve
    assert bot_web.parse_ddg_json('{"Heading":"VK","AbstractText":"Desc","AbstractURL":"https://x"}', 2)[0]["title"] == "VK"
    assert bot_web.parse_ddg_html('<a class="result__a" href="https://a.com">Title</a>', 2)[0]["url"] == "https://a.com"
    assert bot_web.parse_so_json('{"items":[{"title":"Q&amp;A","link":"https://so","score":3,"is_answered":true}]}', 2)[0]["title"] == "Q&A"
    assert bot_web.parse_gh_json('{"items":[{"full_name":"a/b","stargazers_count":9,"html_url":"https://gh","description":"d"}]}', 2)[0]["url"] == "https://gh"
    gh_iss = bot_web.parse_gh_issues_json('{"items":[{"title":"Fix heap","html_url":"https://gh/1","state":"open","comments":4}]}', 2)
    assert gh_iss[0]["title"] == "Fix heap" and "state=open comments=4" in gh_iss[0]["snippet"]
    assert bot_web.parse_wiki_json('["q",["Vulkan"],["API"],["https://w"]]', 2)[0]["url"] == "https://w"
    assert len(bot_web.parse_arxiv_xml('<feed xmlns="http://www.w3.org/2005/Atom"><entry><title>T</title><id>http://ax</id><summary>S</summary></entry></feed>', 2)) == 1
    hn_res = bot_web.parse_hn_json('{"hits":[{"title":"HN Post","url":"https://hn","points":42,"num_comments":7}]}', 2)
    assert hn_res[0]["title"] == "HN Post" and "points=42 comments=7" in hn_res[0]["snippet"]
    oa_res = bot_web.parse_openalex_json('{"results":[{"display_name":"Paper","open_access":{"oa_url":"https://oa"},"publication_year":2024,"cited_by_count":12}]}', 2)
    assert oa_res[0]["url"] == "https://oa" and "year=2024 cited=12" in oa_res[0]["snippet"]
    assert bot_web.parse_tavily_json('{"results":[{"title":"Tv","url":"https://tv","content":"c"}]}', 2)[0]["url"] == "https://tv"
    assert bot_web.parse_exa_json('{"results":[{"title":"Ex","url":"https://ex","text":"t"}]}', 2)[0]["url"] == "https://ex"
    assert bot_web.parse_searxng_json('{"results":[{"title":"Sx","url":"https://sx","content":"c"}]}', 2)[0]["url"] == "https://sx"

    r_web = run_bot("web", "Vulkan dynamic rendering", "--limit", "2", "--json")
    assert r_web.returncode == 0 and "Traceback" not in r_web.stderr, f"web falhou: {r_web.stderr}"
    web_json = json.loads(r_web.stdout)
    assert len(web_json["results"]) >= 8

    dt = time.perf_counter() - t0
    print(f"test_mge_bot: OK (17 comandos: 4 V1 + 12 V2 + web em {dt:.2f}s)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
