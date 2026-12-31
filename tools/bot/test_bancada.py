#!/usr/bin/env python3
"""Testes da bancada em pastas temporarias: nada do projeto e tocado."""
import os, tempfile, unittest

from bancada import Bancada, anda


def poe(raiz, nome, texto):
    p = os.path.join(raiz, *nome.split("/"))
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, "wb") as f:
        f.write(texto.encode("utf-8"))


def le(raiz, nome):
    with open(os.path.join(raiz, *nome.split("/")), "rb") as f:
        return f.read().decode("utf-8")


class TesteBancada(unittest.TestCase):
    def setUp(self):
        self.t = tempfile.TemporaryDirectory()
        self.p = os.path.join(self.t.name, "projeto")
        poe(self.p, "src/a.cpp", "um\r\ndois\r\ntres\r\nquatro\r\ncinco\r\n")
        poe(self.p, "src/b.cpp", "b\n")
        self.b = Bancada(self.p, os.path.join(self.t.name, "bancada"), nomes=lambda: sorted(anda(self.p)))
        self.b.criar()

    def tearDown(self):
        self.t.cleanup()

    def test_leva_so_o_que_mudou(self):
        poe(self.b.obra, "src/b.cpp", "b novo\n"); poe(self.b.obra, "src/c.cpp", "c\n")
        self.assertEqual(self.b.aplicar(), (["src/b.cpp", "src/c.cpp"], [], []))
        self.assertEqual(le(self.p, "src/b.cpp"), "b novo\n")
        self.assertEqual(self.b.estado(), (set(), set()))

    def test_junta_os_dois_lados_e_mantem_o_fim_de_linha(self):
        poe(self.p, "src/a.cpp", "UM\r\ndois\r\ntres\r\nquatro\r\ncinco\r\n")
        poe(self.b.obra, "src/a.cpp", "um\ndois\ntres\nquatro\nCINCO\n")
        self.assertEqual(self.b.aplicar()[0], ["src/a.cpp"])
        self.assertEqual(le(self.p, "src/a.cpp"), "UM\r\ndois\r\ntres\r\nquatro\r\nCINCO\r\n")

    def test_conflito_nao_toca_no_projeto(self):
        poe(self.p, "src/b.cpp", "projeto\n"); poe(self.b.obra, "src/b.cpp", "bancada\n")
        self.assertEqual(self.b.aplicar(), ([], ["src/b.cpp"], []))
        self.assertEqual(le(self.p, "src/b.cpp"), "projeto\n")

    def test_apagar_na_bancada_nao_apaga_no_projeto(self):
        os.remove(os.path.join(self.b.obra, "src", "b.cpp"))
        self.assertEqual(self.b.aplicar(), ([], [], ["src/b.cpp"]))
        self.assertEqual(le(self.p, "src/b.cpp"), "b\n")

    def test_atualizar_traz_o_projeto_sem_perder_a_bancada(self):
        poe(self.p, "src/b.cpp", "projeto\n"); poe(self.b.obra, "src/a.cpp", "meu\n")
        self.assertEqual(self.b.atualizar(), (["src/b.cpp"], []))
        self.assertEqual((le(self.b.obra, "src/b.cpp"), le(self.b.obra, "src/a.cpp")), ("projeto\n", "meu\n"))


if __name__ == "__main__":
    unittest.main()
