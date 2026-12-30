# Processo 050 — Plano 28: Fechamento dos 6 Pontos Estruturais sob a Lei 4

- **Autor:** Professor Flow
- **Juiz:** Juiz-1 (`28ffb3ac-909c-4778-838b-8f4af13bd5b0`)
- **Plano:** [docs/planos/28_PLANO_PILARES_LEI4_FECHAMENTO.md](../planos/28_PLANO_PILARES_LEI4_FECHAMENTO.md)
- **Data:** 26/12/2026
- **Situação:** Plano **aprovado** em 26/12. Dos seis pontos, só a CI existe (`.github/workflows/ci.yml`), e ela falha pelo `BUG-408`.

---

## 1. Objeto e Disciplina da Lei 4
Consolidação dos **6 pontos estruturais** sob a **Lei 4** (3 Pilares: *1. Render multi-backend estável*, *2. Editor utilizável*, *3. Escala comprovada*) com portão de conclusão ("features começadas devem ser concluídas antes de abrir novas"):
1. **Sem CI real** (Etapa 1 inédita deste plano: `.github/workflows/ci-cpu.yml`)
2. **Sem golden images por backend** (aponta para Plano 14 H1 / Processo 018)
3. **OpenGL como modo de compatibilidade frágil** (aponta para Plano 03 / Plano 14 C)
4. **glTF sem skinning/animação de verdade** (aponta para Plano 14 H6 / Plano 10)
5. **Animação esquelética incompleta** (aponta para Plano 10 A1–A5, bloqueada pela Lei 5 até fechar H6)
6. **Mobile/toque ainda teórico** (aponta para Planos 23 e 25)

---

## 2. Verificação das Leis
- **Lei 3:** Capa curta + 1 ficha inédita (CI real) <= 2 páginas; os demais 5 pontos apontam para seus planos donos sem duplicar fichas (conforme `MODELO_DE_PLANO.md`).
- **Lei 4:** Toda tarefa vinculada a pelo menos um dos 3 Pilares, com ordem sequencial clara (CI -> Golden images -> OpenGL -> glTF -> Animação -> Mobile/toque).
- **Lei 13 & Lei 34:** Etapa 1 do Plano 28 cria apenas `.github/workflows/ci-cpu.yml` (sem tocar arquivos C++).
- **Lei 47 & Lei 74:** Critérios objetivos de fechamento definidos na tabela da Capa do Plano 28.

---

## 3. Arquivos Liberados (somente após `SENTENÇA: APROVADO`)
- **Etapa 1 (CI real CPU-only):** `.github/workflows/ci-cpu.yml`.
- **Demais 5 pontos:** seguem os processos e arquivos já definidos nos seus respectivos planos donos (`03`, `10`, `14`, `23`, `25`).

---

## 4. NÃO VERIFICADO
- Execução real do workflow `.github/workflows/ci-cpu.yml` no GitHub Actions (será validada na abertura do PR/branch após aprovação).

---

## 5. Sentença do Juiz-1
**SENTENÇA:** `APROVADO (plano)` (26/12/2026).

- Leis 3, 4, 5, 13, 34, 47 e 74 cumpridas.
- Observação para implementação da Etapa 1: usar os caminhos exatos `python tools/leis/check_laws.py`, `python tools/docs/bugcout.py --check`, `python tools/testes/spriteui_tests.py` e o preset `test` de `CMakePresets.json`.
- `NÃO VERIFICADO`: execução real do workflow `.github/workflows/ci-cpu.yml` no GitHub Actions.
