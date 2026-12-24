#!/usr/bin/env python3
"""Roda os testes. Ver docs/referencia/TESTES.md.

Uso: python tools/testes/run_tests.py [--rapido|--completo] [--plano] [--arquivos a b c] | --selfcheck
"""
import argparse, concurrent.futures, datetime, json, os, pathlib, posixpath, re, subprocess, sys, tempfile, time
import xml.etree.ElementTree as ET

import spriteui_tests


RAIZ = pathlib.Path(__file__).resolve().parents[2]
REGRAS = pathlib.Path(__file__).with_name("regras.json")
HISTORICO = RAIZ / "out" / "test_history.json"
LOGS = RAIZ / "out" / "testes_logs"
EDITOR = RAIZ / "Projeto Final" / "ToolEditor.exe"
# So nestas pastas o mapa fonte->teste basta: fora delas o mesmo .cpp tambem vai para o editor.
PASTAS_DE_TESTE = ("tests/", "apps/editor/tests/", "apps/gpu_test/", "third_party/SpriteUi/tests/")
GPU = re.compile("gpu|window_api|vulkan|d3d12|opengl")
RUIM = {"falha", "pulado", "ilegivel"}


def escolher(testes, arquivos, regras, historico, fontes):
    """testes {nome: labels}; arquivos None = nao se sabe. Devolve ({roda: motivo}, {pulado: ultima aprovacao})."""
    rodar = {}

    def marcar(nomes, motivo):
        for n in nomes:
            rodar.setdefault(n, motivo)

    def casam(padrao, partes):
        # "@gpu" numa alternativa = todo teste com esse rotulo (nomes de teste nao tem "@").
        achados = [n for n, rot in testes.items() if padrao and not n.startswith("selftest:")
                   and (re.fullmatch(padrao, n) or ("@gpu" in padrao and "gpu" in rot))]
        return achados + [n for n in testes if partes and n.startswith("selftest:") and re.fullmatch(partes, n[9:])]

    if historico is None:
        marcar(testes, "historico ilegivel")
    if arquivos is None:
        marcar(testes, "arquivos alterados desconhecidos")
    for a in arquivos or []:
        por_fonte = fontes.get(a, set()) & set(testes)
        marcar(por_fonte, "compila " + a)
        if por_fonte and a.startswith(PASTAS_DE_TESTE):
            continue
        regra = None
        if not re.fullmatch(regras.get("tudo", "(?!)"), a):
            for r in regras["regras"]:
                m = re.fullmatch(r["caminho"], a)
                if m:
                    regra = r
                    break
        if regra is None:
            marcar(testes, "sem regra para " + a)
        else:
            marcar(casam(regra.get("testes", ""), m.expand(regra.get("partes", ""))), "ligado a " + a)
    if arquivos:
        marcar(casam(regras.get("sempre", ""), ""), "roda em toda mudanca")
    pulados = {}
    for n in testes:
        h = (historico or {}).get(n)
        if not h:
            marcar([n], "novo, sem historico")
        elif h[-1]["r"] != "ok":
            marcar([n], "nao passou na ultima vez")
        elif any(e["r"] in RUIM for e in h):
            marcar([n], "instavel nas ultimas 10")
        if n not in rodar:
            pulados[n] = h[-1]["d"]
    return rodar, pulados


def ler_junit(caminho):
    """{nome: (resultado, segundos)}. Vazio se o arquivo nao der para ler."""
    try:
        casos = ET.parse(caminho).getroot().iter("testcase")
        saida = {}
        for c in casos:
            estado, pulo = c.get("status"), c.find("skipped")
            if estado == "run" and c.find("failure") is None:
                r = "ok"
            # "notrun" tambem e executavel sumido: so o que o proprio teste pediu vale como pulo.
            elif estado == "disabled" or (estado == "notrun" and pulo is not None and pulo.get("message", "").startswith("SKIP_")):
                r = "pulado"
            else:
                r = "falha"
            saida[c.get("name")] = (r, round(float(c.get("time") or 0), 3))
        return saida
    except (OSError, ET.ParseError, ValueError):
        return {}


def fontes_dos_testes(cmakes, comandos):
    """{fonte: {testes}} a partir dos CMakeLists {pasta: texto} e de {teste: executavel}."""
    por_exe = {}
    for nome, exe in comandos.items():
        por_exe.setdefault(exe, set()).add(nome)
    saida = {}
    for pasta, texto in cmakes.items():
        texto = re.sub(r"#.*", "", texto)
        for alvo, resto in re.findall(r"(?:add_executable|target_sources)\s*\(\s*([^\s)]+)([^)]*)\)", texto):
            for f in resto.split():
                if alvo in por_exe and f.endswith((".cpp", ".c")):
                    if f.startswith("${CMAKE_SOURCE_DIR}/"):
                        f = f[len("${CMAKE_SOURCE_DIR}/"):]
                    else:
                        f = posixpath.normpath(posixpath.join(pasta, f.replace("${CMAKE_CURRENT_SOURCE_DIR}/", "")))
                    saida.setdefault(f, set()).update(por_exe[alvo])
    return saida


def carregar(caminho):
    """{teste: [{r, d, s}]}; {} se nao existe; None se existe e nao da para confiar."""
    try:
        h = json.loads(pathlib.Path(caminho).read_text(encoding="utf-8"))["testes"]
        for entradas in h.values():
            for e in entradas:
                e["r"], e["d"], e["s"]
        return h
    except FileNotFoundError:
        return {}
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        return None


def salvar(caminho, historico):
    caminho = pathlib.Path(caminho)
    caminho.parent.mkdir(parents=True, exist_ok=True)
    # Temporario na mesma pasta + replace: um Ctrl+C no meio nao deixa JSON cortado.
    fd, tmp = tempfile.mkstemp(dir=caminho.parent, suffix=".tmp")
    with os.fdopen(fd, "w", encoding="utf-8") as f:
        json.dump({"versao": 1, "testes": historico}, f)
    os.replace(tmp, caminho)


def registrar(historico, resultados, quando):
    for nome, (r, s) in resultados.items():
        historico[nome] = (historico.get(nome, []) + [{"r": r, "d": quando, "s": s}])[-10:]


def descobrir(regras):
    """Pergunta ao ctest o que existe. Devolve ({nome: labels}, {nome: exe}, propriedades do editor_selftest)."""
    r = subprocess.run(["ctest", "--test-dir", str(RAIZ / "out"), "-C", "Release", "--show-only=json-v1"],
                       capture_output=True, encoding="utf-8", errors="replace")
    try:
        lista = json.loads(r.stdout)["tests"]
    except (ValueError, KeyError):
        lista = []
    if r.returncode or not lista:
        sys.exit("ERRO: ctest nao listou testes em out/ (configure e compile antes).\n" + r.stderr)
    testes, comandos, selftest = {}, {}, None
    for t in lista:
        props = {p["name"]: p["value"] for p in t.get("properties", [])}
        if t["name"] == "editor_selftest":
            selftest = props
            continue
        testes[t["name"]] = set(props.get("LABELS", []))
        if t.get("command"):
            comandos[t["name"]] = pathlib.Path(t["command"][0]).stem
    if selftest is not None:
        testes.update({"selftest:" + p: set() for p in regras["partes_selftest"]})
    return testes, comandos, selftest


def alterados():
    # --no-optional-locks: o status nao pode nem atualizar o indice (git e do usuario).
    try:
        r = subprocess.run(["git", "--no-optional-locks", "status", "--porcelain", "-z", "--untracked-files=all"],
                           cwd=RAIZ, capture_output=True, encoding="utf-8", errors="replace")
    except OSError:
        r = None
    if r is None or r.returncode:
        print("AVISO: git status falhou; rodando tudo.")
        return None
    itens, saida = iter(r.stdout.split("\0")), []
    for item in itens:
        if item:
            saida.append(item[3:])
            if item[0] in "RC":   # renomeado: o nome antigo vem no campo seguinte
                saida.append(next(itens))
    return saida


def rodar_ctest(nomes, paralelo, rotulo):
    if not nomes:
        return {}
    print(f"\n== {rotulo}: {len(nomes)} testes, -j {paralelo}", flush=True)
    LOGS.mkdir(parents=True, exist_ok=True)
    lista, junit = LOGS / f"{rotulo}.txt", LOGS / f"{rotulo}.xml"
    lista.write_text("\n".join(nomes) + "\n", encoding="utf-8")
    junit.unlink(missing_ok=True)   # junit velho nao pode passar por resultado novo
    subprocess.run(["ctest", "--test-dir", str(RAIZ / "out"), "-C", "Release", "--tests-from-file", str(lista),
                    "-j", str(paralelo), "--timeout", "200", "--output-on-failure", "--output-junit", str(junit)])
    lidos = ler_junit(junit)
    return {n: lidos.get(n, ("ilegivel", 0)) for n in nomes}


def rodar_selftest(parte, props):
    """parte None = autoteste inteiro."""
    env = dict(os.environ, **dict(v.split("=", 1) for v in props.get("ENVIRONMENT", [])))   # video/audio dummy: sem janela
    cmd = [str(EDITOR), "--selftest"] + (["--selftest-suite", parte] if parte else [])   # sem --selftest o editor abre de verdade
    log = LOGS / f"selftest_{parte or 'completo'}.log"
    LOGS.mkdir(parents=True, exist_ok=True)
    inicio = time.monotonic()
    try:
        with open(log, "wb") as f:
            rc = subprocess.run(cmd, cwd=EDITOR.parent, env=env, stdout=f, stderr=subprocess.STDOUT,
                                timeout=float(props.get("TIMEOUT", 400))).returncode
        r, motivo = {0: "ok", 77: "pulado"}.get(rc, "falha"), f"codigo {rc}"
    except (OSError, subprocess.TimeoutExpired) as e:
        r, motivo = "falha", str(e)
    segundos = round(time.monotonic() - inicio, 3)
    print(f"selftest {parte or 'completo'}: {r} ({segundos} s)", flush=True)
    if r == "falha":
        linhas = log.read_text(encoding="utf-8", errors="replace").splitlines() if log.exists() else []
        print(f"  {motivo}; log: {log}")
        print("\n".join([x for x in linhas if "FAIL" in x][:30] or linhas[-15:]), flush=True)
    return r, segundos


def executar(nomes, testes, props, completo, historico):
    """CPU (-j 3) junto com o autoteste; depois GPU/janela (-j 1). Grava o historico a cada etapa."""
    partes = [n for n in nomes if n.startswith("selftest:")]
    ctest = [n for n in nomes if not n.startswith("selftest:")]
    gpu = [n for n in ctest if GPU.search(n) or "gpu" in testes[n]]
    resultados = {}

    def guardar(novos):
        resultados.update(novos)
        registrar(historico, novos, datetime.datetime.now().isoformat(timespec="seconds"))
        salvar(HISTORICO, historico)

    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        if completo and partes:
            inteiro = pool.submit(rodar_selftest, None, props)
            futuros = {n: inteiro for n in partes}   # o resultado unico vale para todas as partes
        else:
            futuros = {n: pool.submit(rodar_selftest, n[9:], props) for n in partes}
        guardar(rodar_ctest([n for n in ctest if n not in gpu], 3, "cpu"))
        guardar({n: f.result() for n, f in futuros.items()})
    guardar(rodar_ctest(gpu, 1, "gpu"))
    return resultados


def main():
    ap = argparse.ArgumentParser(description="Roda os testes (docs/referencia/TESTES.md).")
    modo = ap.add_mutually_exclusive_group()
    modo.add_argument("--rapido", action="store_true", help="padrao")
    modo.add_argument("--completo", action="store_true")
    ap.add_argument("--plano", action="store_true", help="so mostra o que rodaria")
    ap.add_argument("--arquivos", nargs="+", help="usa esta lista no lugar do git status")
    ap.add_argument("--selfcheck", action="store_true")
    a = ap.parse_args()
    if a.selfcheck:
        return selfcheck()
    regras = json.loads(REGRAS.read_text(encoding="utf-8"))
    testes, comandos, props = descobrir(regras)
    historico = carregar(HISTORICO)
    if historico is None:
        print(f"AVISO: {HISTORICO} ilegivel; rodando tudo e recomecando o historico.")
    if a.completo:
        rodar, pulados = {n: "completo" for n in testes}, {}
    else:
        arquivos = [os.path.relpath(RAIZ / f, RAIZ).replace("\\", "/") for f in a.arquivos] if a.arquivos else alterados()
        cmakes = {d: (RAIZ / d / "CMakeLists.txt").read_text(encoding="utf-8", errors="replace")
                  for d in ("tests", "apps/editor", "apps/gpu_test")}
        rodar, pulados = escolher(testes, arquivos, regras, historico, fontes_dos_testes(cmakes, comandos))
        print(f"Arquivos alterados: {len(arquivos) if arquivos is not None else '?'}")
    if pulados:
        print(f"\nNAO rodam ({len(pulados)}): estaveis e sem relacao com a mudanca (ultima aprovacao)")
        for n, d in sorted(pulados.items()):
            print(f"  {n}  ({d})")
    print(f"\nRodam ({len(rodar)} de {len(testes)}):")
    for n, motivo in sorted(rodar.items()):
        print(f"  {n}  - {motivo}")
    if a.plano:
        return 0
    historico = historico or {}
    res = executar(list(rodar), testes, props, a.completo, historico)
    if not a.completo and any(r == "ilegivel" for r, _ in res.values()):
        print("\nAVISO: ha resultado que nao deu para ler; rodando tudo.")
        res = executar(list(testes), testes, props, True, historico)
    if a.completo:   # a SpriteUI compila a parte: o build da engine desliga os testes dela
        ok, resumo = spriteui_tests.rodar(RAIZ / "third_party" / "SpriteUi", RAIZ / "out" / "spriteui_testes")
        print(f"SpriteUI: {'ok' if ok else 'falha'} ({resumo})")
        res["SpriteUI"] = ("ok" if ok else "falha", 0)
    grupos = {r: sorted(n for n, (x, _) in res.items() if x == r) for r in ("ok", "falha", "ilegivel", "pulado")}
    print(f"\nResumo: {len(grupos['ok'])} ok, {len(grupos['falha'])} falha, {len(grupos['ilegivel'])} ilegivel, "
          f"{len(grupos['pulado'])} pulados pelo proprio teste, {len(set(testes) - set(res))} nao rodados")
    for r in ("falha", "ilegivel", "pulado"):
        for n in grupos[r]:
            print(f"  {r.upper()}: {n}")
    return 1 if grupos["falha"] or grupos["ilegivel"] else 0


def selfcheck():
    testes = {"a": set(), "b": set(), "gpu_x": {"gpu"}, "selftest:render": set(), "selftest:play": set()}
    regras = {"sempre": "", "regras": [
        {"caminho": r"src/render\.cpp", "testes": "a", "partes": "render"},
        {"caminho": r"src/gpu/.*", "testes": "@gpu"},
        {"caminho": r"docs/.*"}]}
    ok = {n: [{"r": "ok", "d": "2026-01-01T00:00:00", "s": 1}] for n in testes}

    def rodam(arquivos, hist=ok, fontes={}):
        return set(escolher(testes, arquivos, regras, hist, fontes)[0])

    assert rodam(["src/render.cpp"]) == {"a", "selftest:render"}
    assert rodam(["src/gpu/x.hlsl"]) == {"gpu_x"}
    assert rodam(["docs/x.md"]) == set()
    assert rodam(["CMakeLists.txt"]) == set(testes), "arquivo sem regra roda tudo"
    assert rodam([], None) == set(testes), "historico ilegivel roda tudo"
    assert rodam(["tests/x.cpp"], fontes={"tests/x.cpp": {"b"}}) == {"b"}
    assert rodam(["t/x.cpp"], fontes={"t/x.cpp": {"b"}}) == set(testes), "fora de pasta de teste o mapa nao basta"
    regras["tudo"] = r".*CMakeLists\.txt"
    assert rodam(["docs/CMakeLists.txt"]) == set(testes), "lista 'tudo' vence as regras"
    assert rodam([], {k: v for k, v in ok.items() if k != "b"}) == {"b"}, "novo"
    for ruim in ("falha", "pulado", "ilegivel"):
        assert "b" in rodam([], dict(ok, b=[{"r": ruim, "d": "x", "s": 1}] + ok["b"])), ruim
    assert escolher(testes, [], regras, ok, {})[1]["a"] == "2026-01-01T00:00:00"
    regras["sempre"] = "b"
    assert rodam(["docs/x.md"]) == {"b"} and rodam([]) == set()

    h = {}
    for i in range(12):
        registrar(h, {"a": ("ok", i)}, str(i))
    assert [e["s"] for e in h["a"]] == list(range(2, 12)), "so as 10 ultimas"

    xml = ('<testsuite><testcase name="o" time="1.5" status="run"/>'
           '<testcase name="f" status="fail"><failure message="Timeout"/></testcase>'
           '<testcase name="p" status="notrun"><skipped message="SKIP_RETURN_CODE=77"/></testcase>'
           '<testcase name="s" status="notrun"><skipped message="Unable to find executable"/></testcase>'
           '<testcase name="d" status="disabled"/></testsuite>')
    with tempfile.TemporaryDirectory() as d:
        p = pathlib.Path(d, "j.xml")
        p.write_text(xml)
        assert {n: r for n, (r, _) in ler_junit(p).items()} == {"o": "ok", "f": "falha", "p": "pulado", "s": "falha", "d": "pulado"}
        p.write_text("<testsuite><testc")
        assert ler_junit(p) == {}
        hp = pathlib.Path(d, "out", "h.json")
        assert carregar(hp) == {}, "sem historico = tudo novo, sem aviso"
        salvar(hp, h)
        assert carregar(hp) == h and os.listdir(hp.parent) == ["h.json"]
        for lixo in ("{", "[]", '{"testes": {"a": [1]}}'):
            hp.write_text(lixo)
            assert carregar(hp) is None, lixo

    cm = {"tests": 'add_executable(t main.cpp\n test_a.cpp)\ntarget_sources(t PRIVATE test_b.cpp)\n# add_executable(t c.cpp)',
          "apps/e": "add_executable(u ${CMAKE_SOURCE_DIR}/third_party/z.cpp ../e/y.cpp)"}
    assert fontes_dos_testes(cm, {"T1": "t", "T2": "t", "U": "u"}) == {
        "tests/main.cpp": {"T1", "T2"}, "tests/test_a.cpp": {"T1", "T2"}, "tests/test_b.cpp": {"T1", "T2"},
        "third_party/z.cpp": {"U"}, "apps/e/y.cpp": {"U"}}
    print("selfcheck: ok")


if __name__ == "__main__":
    sys.exit(main())
