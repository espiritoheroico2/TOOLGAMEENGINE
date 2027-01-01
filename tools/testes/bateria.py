#!/usr/bin/env python3
"""Bateria completa: testes + cenarios no editor + mapa (docs/referencia/TESTES.md).
Uso: python -B tools/testes/bateria.py [--so cenarios|testes|mapa] [--api vulkan|d3d12] [--cenario nome] | --selfcheck
Saida: 0 so se nada falhou; 1 se algo falhou; 2 se o ToolEditor ja estava aberto (nada foi aberto por nos)."""
import argparse, contextlib, datetime, json, operator, os, pathlib, re, shutil, subprocess, sys, tempfile, threading, time

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]   # tools/ traz bench_open_editor (cliente do pipe)
import run_tests as rt
import bench_open_editor as b

MEDIDAS, CENARIOS = rt.RAIZ / "out" / "cenarios_medidas.json", HERE / "cenarios.json"
MAPA = rt.RAIZ / "docs" / "referencia" / "MAPA_DE_TESTES.md"
PROJETO_BASE = rt.RAIZ / "samples" / "Projeto"   # projeto pequeno do repositorio; copia descartavel
OPS, FALTA = {"==": operator.eq, ">=": operator.ge, "<=": operator.le}, object()
AREAS = [(r"(?i)ecsf|physic|fisica", "Física"), (r"(?i)ecs", "ECS"), (r"(?i)wb|world_?builder|cidade", "World Builder"),   # ordem importa
         (r"(?i)render|gpu|shader|light|particle|vulkan|d3d", "Render"), (r"(?i)script|narrative", "Scripts"), (r"(?i)anim|rig", "Animação"),
         (r"(?i)\bai\b|ai\.", "IA"), (r"(?i)editor|selftest|ui_", "Editor"), (r"(?i)laws|includecycles", "Leis"), (r"(?i)core|tool_|spriteui", "Núcleo")]

def area(nome, extra):
    return extra.get(nome) or next((a for p, a in AREAS if re.search(p, nome)), "Outros")

def agora():
    return datetime.datetime.now().isoformat(timespec="seconds")

def campo(dado, caminho):
    for parte in caminho.split("."):
        if not isinstance(dado, dict) or parte not in dado:
            return FALTA
        dado = dado[parte]
    return dado

def checar(cen, respostas):
    """Motivo da contagem errada, ou None."""
    for e in cen.get("espera", []):
        v = campo(respostas[e["comando"]], e["campo"])
        if v is FALTA:
            return f"campo {e['campo']} ausente (comando {e['comando']})"
        try:
            ok = OPS[e["op"]](v, e["valor"])
        except TypeError:
            ok = False
        if not ok:
            return f"{e['campo']} = {v}, esperado {e['op']} {e['valor']}"
    return None

def medir(cen, respostas):
    """Medidas so registram; ausente vira None."""
    return {m["nome"]: (None if campo(respostas[m["comando"]], m["campo"]) is FALTA else campo(respostas[m["comando"]], m["campo"])) for m in cen.get("medidas", []) if m["comando"] < len(respostas)}

class Editor:
    """Um ToolEditor aberto por nos: cliente do pipe + objeto do processo."""
    def __init__(self, proc, arquivo, cli):
        self.proc, self.arquivo, self.cli = proc, arquivo, cli

    def send(self, cmd):
        return self.cli.send(cmd)

    def vivo(self):
        return self.proc.poll() is None

    def matar(self):
        if self.vivo():
            self.proc.kill()

    def fechar(self):   # falha ao fechar nao muda o resultado do cenario
        for f in (self.cli.close, self.matar, lambda: self.proc.wait(timeout=10), lambda: os.remove(self.arquivo)):
            with contextlib.suppress(Exception):
                f()

def abrir_editor(api, projeto, log):
    cmd = [str(rt.EDITOR), "--project", str(projeto), "--scene", "Main", "--api", api, "--ui-gpu", "--console-server"]
    env = dict(os.environ, TOOL_GPU_TIMERS="1", TOOL_SPIKE_LOG="0")
    with open(log, "wb") as f:   # stdout + stderr do editor: onde procuramos TOOL-Exxx
        proc = subprocess.Popen(cmd, cwd=rt.EDITOR.parent, env=env, stdout=f, stderr=subprocess.STDOUT)
    try:
        arquivo, sess = b.wait_for_session(proc.pid, proc, 90)
        return Editor(proc, arquivo, b.PipeClient(sess["pipe"], sess["token"]))
    except Exception:
        proc.kill()
        raise

def aguardar(ed, passo, respostas):
    """Repete passo['aguarda'] a cada 0,5 s ate campo op valor (+ respostas[base], se houver) valer; estoura em ate_s."""
    alvo = passo["valor"] + (campo(respostas[passo["base"]], passo["campo"]) if "base" in passo else 0)
    fim, ultimo = time.monotonic() + passo["ate_s"], FALTA
    while True:
        d = ed.send(passo["aguarda"])
        ultimo = campo(d, passo["campo"])
        try:
            if ultimo is not FALTA and OPS[passo["op"]](ultimo, alvo):
                return d
        except TypeError:
            pass
        if time.monotonic() >= fim:
            raise TimeoutError(f"{passo['campo']} nao chegou a {passo['op']} {alvo} em {passo['ate_s']} s; ultimo valor {'ausente' if ultimo is FALTA else ultimo}")
        time.sleep(0.5)


def rodar_cenario(cen, api, abrir, projeto, pasta_log):
    """Resultado {nome, area, r: ok|falha, motivo, s, medidas}. Nunca levanta excecao."""
    inicio, log = time.monotonic(), pasta_log / f"{cen['nome']}_{api}.log"
    estourou, respostas, medidas, motivo, ed, relogio = threading.Event(), [], {}, None, None, None
    try:
        ed = abrir(api, projeto, log)
        relogio = threading.Timer(cen["limite_s"], lambda: (estourou.set(), ed.matar()))
        relogio.start()
        for cmd in cen["comandos"]:
            respostas.append(aguardar(ed, cmd, respostas) if isinstance(cmd, dict) else ed.send(cmd))
        motivo, medidas = checar(cen, respostas), medir(cen, respostas)
    except Exception as e:   # queda, comando recusado ou pipe fechado viram falha deste cenario
        motivo = f"{type(e).__name__}: {e}"
    finally:
        if relogio is not None:
            relogio.cancel()
    if ed is not None and not estourou.is_set() and ed.vivo():
        try:   # deixa a cena limpa
            ed.send("stop")
            ed.send("wb.clear")
        except Exception as e:
            motivo = motivo or f"limpeza falhou: {e}"
        motivo = motivo or (None if ed.vivo() else "editor nao estava vivo no fim")
    if estourou.is_set():
        motivo = f"tempo esgotado ({cen['limite_s']} s)"
    elif ed is not None and not ed.vivo():
        motivo = f"editor caiu (codigo {ed.proc.poll()})"
    if ed is not None:
        ed.fechar()
    linhas = log.read_text(encoding="utf-8", errors="replace").splitlines() if log.exists() else []
    if motivo and motivo.startswith("editor caiu"):
        motivo += " | fim do log: " + " / ".join(linhas[-3:])
    erros = [x for x in linhas if re.search(r"TOOL-E\d{3}", x)]
    if erros and motivo is None:
        motivo = f"erro no log: {erros[0][:160]}"
    if motivo:
        motivo += f" | log: {log}"
    return {"nome": cen["nome"], "area": cen.get("area", "Outros"), "r": "ok" if motivo is None else "falha",
            "motivo": motivo or "", "s": round(time.monotonic() - inicio, 3), "medidas": medidas}

@contextlib.contextmanager
def preservar_arquivos(pasta, nomes=("editor_settings.json", "spikes.log")):
    """Restaura os arquivos do editor mesmo se a bateria levantar excecao."""
    guardados = {pathlib.Path(pasta, n): (pathlib.Path(pasta, n).read_bytes() if pathlib.Path(pasta, n).is_file() else None) for n in nomes}
    try:
        yield
    finally:
        for p, dados in guardados.items():
            if dados is not None:
                p.write_bytes(dados)
            elif p.is_file():
                p.unlink()

def carregar_json(caminho, padrao):
    try:
        return json.loads(pathlib.Path(caminho).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return padrao

def guardar_medidas(resultados, api, data):
    med = carregar_json(MEDIDAS, {})
    for r in resultados:
        for k, v in r["medidas"].items():
            med.setdefault(f"Cenario.{r['nome']}.{k}", []).append({"d": data, "api": api, "v": v})
            del med[f"Cenario.{r['nome']}.{k}"][:-10]
    MEDIDAS.parent.mkdir(parents=True, exist_ok=True)
    MEDIDAS.write_text(json.dumps(med, ensure_ascii=False, indent=1), encoding="utf-8")

def etapa_cenarios(api, filtro, abrir=abrir_editor):
    lista = [c for c in carregar_json(CENARIOS, {"cenarios": []})["cenarios"] if not filtro or c["nome"] == filtro]
    if not lista:
        print(f"ERRO: nenhum cenario chamado {filtro!r}")
        return None
    historico, data, resultados = rt.carregar(rt.HISTORICO) or {}, agora(), []
    with preservar_arquivos(rt.EDITOR.parent), tempfile.TemporaryDirectory(prefix="bateria_") as tmp:
        projeto, pasta_log = pathlib.Path(tmp, "projeto"), rt.RAIZ / "out" / "cenarios_logs"
        shutil.copytree(PROJETO_BASE, projeto)
        pasta_log.mkdir(parents=True, exist_ok=True)
        for c in lista:
            r = rodar_cenario(c, api, abrir, projeto, pasta_log)
            resultados.append(r)
            print(f"  {r['r'].upper():6} {c['nome']} ({r['s']} s) {r['motivo']}", flush=True)
            chave = f"Cenario.{c['nome']}"
            rt.registrar(historico, {chave: (r["r"], r["s"])}, data)
            historico[chave][-1]["m"] = r["motivo"]
        rt.salvar(rt.HISTORICO, historico)
        guardar_medidas(resultados, api, data)
    return resultados

def gerar_mapa(nomes, historico, medidas, extra, data):
    ultimo = {n: historico[n][-1] for n in nomes if historico.get(n)}
    falhas = sorted(n for n, e in ultimo.items() if e["r"] in ("falha", "ilegivel"))
    nunca = sorted(n for n in nomes if n not in ultimo)
    areas = {}
    for n in nomes:
        a = areas.setdefault(area(n, extra), [0, 0, ""])
        a[0] += 1
        a[1] += n in falhas
        a[2] = max(a[2], ultimo[n]["d"]) if n in ultimo else a[2]
    cont = {r: sum(1 for e in ultimo.values() if e["r"] == r) for r in ("ok", "pulado")}
    L = ["# Mapa de testes", "", f"Gerado em {data} por tools/testes/bateria.py. Nao editar a mao.", "",
         f"Total: {len(nomes)} | aprovados: {cont['ok']} | falhas: {len(falhas)} | pulados: {cont['pulado']} | nunca rodaram: {len(nunca)}",
         "", "## Por area", "", "| Area | Testes | Falhas | Ultima execucao |", "|---|---|---|---|"]
    L += [f"| {k} | {v[0]} | {v[1]} | {v[2] or 'nunca rodou'} |" for k, v in sorted(areas.items())]
    L += ["", "## Falhas", ""] + ([f"- {n}: {ultimo[n].get('m') or 'sem motivo gravado (ver out/testes_logs)'} ({ultimo[n]['d']})" for n in falhas] or ["nenhuma"])
    L += ["", "## Medidas (atual e anterior)", "", "| Medida | Atual | Anterior | Data | API |", "|---|---|---|---|---|"]
    L += [f"| {k} | {v[-1]['v']} | {v[-2]['v'] if len(v) > 1 else 'n/a'} | {v[-1]['d']} | {v[-1]['api']} |" for k, v in sorted(medidas.items()) if v]
    L += ["", "## Nunca rodaram", ""] + ([f"- {n}" for n in nunca] or ["nenhum"])
    return "\n".join(L) + "\n"

def main(argv=None):
    ap = argparse.ArgumentParser(description="Bateria completa (docs/referencia/TESTES.md).")
    ap.add_argument("--so", choices=("cenarios", "testes", "mapa"))
    ap.add_argument("--api", choices=("vulkan", "d3d12"), default="vulkan")
    ap.add_argument("--cenario")
    ap.add_argument("--selfcheck", action="store_true")
    a = ap.parse_args(argv)
    if a.selfcheck:   # testes da logica, com editor falso: bateria_selfcheck.py
        import bateria_selfcheck
        return bateria_selfcheck.executar()
    etapas = [a.so] if a.so else ["testes", "cenarios", "mapa"]
    if "cenarios" in etapas and "ToolEditor.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq ToolEditor.exe", "/NH"], capture_output=True, encoding="utf-8", errors="replace").stdout:
        print("ERRO: ToolEditor.exe ja esta rodando. Feche-o; a bateria nao mata processo que nao abriu.")
        return 2
    rc = 0
    if "testes" in etapas:   # a selecao completa e a do run_tests
        print("== Etapa 1: testes (run_tests --completo)", flush=True)
        antes, sys.argv = sys.argv, [sys.argv[0], "--completo"]
        try:
            rc |= rt.main()
        finally:
            sys.argv = antes
    if "cenarios" in etapas:
        print(f"== Etapa 2: cenarios ({a.api})", flush=True)
        res = etapa_cenarios(a.api, a.cenario)
        rc |= 1 if res is None else int(any(r["r"] != "ok" for r in res))
    if "mapa" in etapas:   # sem ctest configurado o mapa sai so com os cenarios
        print("== Etapa 3: mapa", flush=True)
        try:
            testes = rt.descobrir(json.loads(rt.REGRAS.read_text(encoding="utf-8")))[0]
        except SystemExit as e:
            print(f"AVISO: {e}")
            testes = {}
        extra = {f"Cenario.{c['nome']}": c.get("area", "Outros") for c in carregar_json(CENARIOS, {"cenarios": []})["cenarios"]}
        MAPA.write_text(gerar_mapa(sorted(set(testes) | set(extra)), rt.carregar(rt.HISTORICO) or {}, carregar_json(MEDIDAS, {}), extra, agora()), encoding="utf-8")
        print(f"mapa: {MAPA}")
    return rc

if __name__ == "__main__":
    sys.exit(main())
