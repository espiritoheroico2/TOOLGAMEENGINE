#!/usr/bin/env python3
"""Selfcheck da bateria (python -B tools/testes/bateria.py --selfcheck). Editor falso; nao abre nada."""
import contextlib, pathlib, tempfile, threading, types
import bateria as B


class FakeEd:
    """Editor falso: respostas roteirizadas, queda ou pipe travado. Conta os envios em `chamadas`."""
    def __init__(self, resp=(), cai=False, trava=False):
        self.resp, self.cai, self.trava, self.ev, self.chamadas = list(resp), cai, trava, threading.Event(), 0
        self.proc = types.SimpleNamespace(poll=lambda: 3)   # so o que a bateria le do processo

    def send(self, cmd):
        self.chamadas += 1
        if self.trava:
            self.ev.wait(5)
        if self.trava or self.cai:
            raise RuntimeError("pipe fechado")
        return self.resp.pop(0) if self.resp else {}

    def vivo(self):
        return not (self.cai or self.ev.is_set())

    def matar(self):
        self.ev.set()

    def fechar(self):
        pass


def executar():
    cen = {"nome": "t", "limite_s": 5, "comandos": ["ecs.spawn count=10000 physics=0", "perf.snapshot", "stop"],
           "espera": [{"comando": 0, "campo": "count", "op": "==", "valor": 10000}, {"comando": 0, "campo": "physics", "op": "==", "valor": False}],
           "medidas": [{"nome": "fps", "comando": 1, "campo": "fps"}]}
    boa = [{"count": 10000, "physics": False}, {"fps": 60.5}]
    with tempfile.TemporaryDirectory() as tmp:
        pasta = pathlib.Path(tmp)

        def rodar(ed, c=cen, log_txt=""):
            def abrir(api, projeto, log):
                log.write_text(log_txt, encoding="utf-8")
                return ed
            return B.rodar_cenario(c, "vulkan", abrir, pasta, pasta)
        r = rodar(FakeEd(boa))   # cenario que passa
        assert r["r"] == "ok" and r["medidas"] == {"fps": 60.5}, r
        r = rodar(FakeEd([{"count": 9999, "physics": False}, {}]))   # contagem errada
        assert r["r"] == "falha" and "count = 9999" in r["motivo"], r
        assert str(pasta / "t_vulkan.log") in r["motivo"], r["motivo"]   # falha cita o caminho do log
        r = rodar(FakeEd(boa), log_txt="TOOL-E240 arquivo invalido\n")   # erro TOOL-Exxx no log
        assert r["r"] == "falha" and "erro no log" in r["motivo"], r
        r = rodar(FakeEd(cai=True))   # editor que cai
        assert r["r"] == "falha" and "editor caiu (codigo 3)" in r["motivo"], r
        r = rodar(FakeEd(trava=True), c=dict(cen, limite_s=0.2))   # tempo esgotado
        assert r["r"] == "falha" and "tempo esgotado" in r["motivo"], r
        arq, spikes = pasta / "editor_settings.json", pasta / "spikes.log"
        arq.write_text("A", encoding="utf-8")
        spikes.write_text("B", encoding="utf-8")
        with contextlib.suppress(RuntimeError):   # restauracao mesmo com excecao
            with B.preservar_arquivos(pasta):
                arq.write_text("X", encoding="utf-8")
                spikes.unlink()
                raise RuntimeError("falha no meio da bateria")
        assert arq.read_text(encoding="utf-8") == "A" and spikes.read_text(encoding="utf-8") == "B", "restauracao"
        texto = B.gerar_mapa(["A.teste", "Nunca.rodou"], {"A.teste": [{"r": "ok", "d": "2026-01-01T00:00:00", "s": 1}]}, {}, {}, "2026-12-31")
        assert texto.split("## Nunca rodaram")[1].count("- Nunca.rodou") == 1, texto   # teste nunca rodado
        assert "| Outros | 2 | 0 | 2026-01-01T00:00:00 |" in texto, texto
        assert "## Falhas\n\nnenhuma" in B.gerar_mapa(["A.teste"], {"A.teste": [{"r": "ok", "d": "x", "s": 1}]}, {}, {}, "d"), "sem falha deve escrever nenhuma"
        # aguarda: a condicao vale na terceira leitura
        ed = FakeEd([{"n": 1}, {"n": 2}, {"n": 3}])
        assert B.aguardar(ed, {"aguarda": "x", "campo": "n", "op": ">=", "valor": 3, "ate_s": 5}, []) == {"n": 3} and ed.chamadas == 3, ed.chamadas
        # aguarda com base: alvo = respostas[base] + valor = 5 + 3 = 8
        assert B.aguardar(FakeEd([{"n": 7}, {"n": 8}]), {"aguarda": "x", "campo": "n", "op": ">=", "valor": 3, "base": 0, "ate_s": 5}, [{"n": 5}]) == {"n": 8}
        # aguarda estoura o tempo e diz o ultimo valor visto
        try:
            B.aguardar(FakeEd([{"n": 1}] * 50), {"aguarda": "x", "campo": "n", "op": ">=", "valor": 3, "ate_s": 0.2}, [])
            raise AssertionError("aguarda devia estourar o tempo")
        except TimeoutError as e:
            assert "ultimo valor 1" in str(e), e
    assert B.area("ecsf_2k", {}) == "Física" and B.area("ecs_1m", {}) == "ECS" and B.area("xyz", {}) == "Outros"
    print("selfcheck: ok")
    return 0
