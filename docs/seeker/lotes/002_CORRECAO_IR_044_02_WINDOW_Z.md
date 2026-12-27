# Lote 002 — Correcao pos-Juiz: IR-044-02 (Ordem Z de filhos em Window)

## Cabecalho

| Campo | Valor |
|-------|-------|
| Numero | 002 |
| Data do pedido | 2026-12-27 |
| Quem coordena | Coordenador (`b7c83120-d7aa-437d-88c1-ad3d0cc5a1ff`) |
| Runtime | Gemini/Hydrogen (Medium) |
| Modo | auditoria + correcao (arquivos liberados pelo Processo 044 APROVADO) |

## Processos do Juiz

| Processo | Sentenca | Arquivos liberados |
|---|---|---|
| 044 | APROVADO | `apps/editor/view_overlays.hpp`, `apps/editor/tests/test_canvas_widgets.cpp` |

## O que foi pedido e feito

- Corrigido `IR-044-02` em `apps/editor/view_overlays.hpp:271-308`: extraidos `appendCanvasNodeOrder` e `canvasDrawOrder`, e `drawCanvas` agora agrupa filhos de cada `Window` logo apos a `Window` pai (ordenados por `z` dentro do grupo), garantindo que filhos com `z < window.z` nao desenhem atras da `Window`.
- Adicionado teste de regressao `testWindowChildZOrder()` em `apps/editor/tests/test_canvas_widgets.cpp:27-59`, chamado em `main()`.

## Criterios de aceite

- [x] `drawCanvas` / helpers novos `<= 80L` sem tocar `buildParticles`, `buildSceneIcons`, `buildPhysics`
- [x] Teste de regressao `testWindowChildZOrder` adicionado
- [x] `check_laws.py` com `pioras: 0`
- [ ] Compilacao e execucao de `Editor.CanvasWidgets` (nao rodado neste lote: proibido rodar builds)
