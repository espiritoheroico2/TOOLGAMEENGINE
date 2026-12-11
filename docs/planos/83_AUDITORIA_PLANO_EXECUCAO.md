# 83 - Auditoria Tecnica: plano de execucao mapeado ao repo

Fonte: `TOOLGAMEENGINE_Auditoria_Tecnica_Plano_Melhorias` (GitHub espiritoheroico2/TOOLGAMEENGINE,
commit d4e3249, 11/12/2026). E o mesmo projeto deste repo (espelho no GitHub). A auditoria e
**estatica**: nao compilou nem mediu; os numeros sao os dos logs consultados.

## Regra central e conflito com "sem builds ate tudo pronto"

A propria auditoria (secao 16) manda: **medir, isolar, mudar uma variavel por vez, validar, repetir.**
As etapas profundas (TLAS estatico/dinamico, decomposicao de fisica, memoria entre backends) sao
**medir-primeiro**: nao da para "implementar" o conserto sem antes medir, e medir exige build. Portanto a
lista inteira **nao** e implementavel as cegas num unico lote.

Divisao adotada (ponytail: menor mudanca completa, sem trabalho especulativo):

- **A. Instrumentar agora (aditivo, sem mudar comportamento)** - contadores e motivos. Pode entrar no lote
  atual sem medicao previa, porque so acrescenta observabilidade.
- **B. Baixo risco agora** - flags por objeto, versao do CMake, saneamento de log, politica de validacao.
- **C. Medir-primeiro (precisa de build)** - qualquer mudanca de algoritmo em RT, fisica, sombras, memoria.
  So depois de um build que rode o roteiro de perf e confirme a causa.

Recomendacao: fechar o lote A+B (mais o que ja esta escrito: R19, blocos variados, Fase 2a World Builder),
fazer **um** build de verificacao, rodar o roteiro de perf, e so entao atacar C, uma etapa por vez.

## Mapa auditoria -> repo -> classe -> tarefa

| Auditoria | Local no repo | Classe | Tarefa |
|---|---|---|---|
| P0 RT: motivo de cada rebuild de TLAS | `editor_state.hpp` (2 sitios de build de dois niveis) | A | **feito** (ver abaixo) |
| P0 RT: separar estatico/dinamico, reusar refit | `editor_state.hpp`, `gpu_renderer.hpp`, LightPrism `TwoLevel.hpp` | C | Q-243 |
| P0 Fisica: decompor custo (sim/solver/prep/sync) | `Update` no tick, Newtoon | A (zonas) + C (otimizar) | Q-244 |
| P1 Job System: separar trabalho util de espera | zona `Update (audio, pool)` | A (zonas) | Q-244 |
| P1 Memoria: RAM Vulkan >> D3D12 | allocators do RHI, ciclo load/unload | C | Q-245 |
| P1 Sombras: cascades sem reuso; cast shadows por objeto | `components.hpp`, passe de sombra | B (flag) + C | Q-246 |
| P1 Logs: contadores sem mensagem; delta por benchmark | `log.hpp`, `console_commands.hpp` (benchJson) | A | Q-247 |
| P1 QA: validacao grafica desligada | `diligent_device.cpp` (debug layer) | B (politica por config) | Q-248 |
| P2 Build: CMake min x presets | `CMakeLists.txt` raiz | B | **feito** |
| P2 Privacidade: caminhos pessoais no log | exports em `docs/diag` + `log.hpp` | B | Q-249 |
| Escala milhoes | pipeline de culling/LOD/instancing | C (longo prazo) | Q-250 |

## Feito neste lote (A+B, aditivo, aguardando build)

1. **Motivo do rebuild de TLAS** (`editor_state.hpp`): contadores `tlasBuildSah` (Refit degradou SAH > 1,35x,
   cena dinamica) e `tlasBuildStruct` (coleta completa: o conjunto de instancias mudou). Expostos no JSON de
   `perf.snapshot`/bench (`console_commands.hpp`) como `tlasBuildSah` / `tlasBuildStruct`.
   Assim o proximo roteiro de perf mostra **por que** os 300 builds acontecem no cenario ECS, em vez de so a
   contagem. Observacao: o cenario ECS da auditoria pode usar o caminho plano/DXR (`buildTlas` no device), nao
   o de dois niveis; confirmar no build qual caminho domina antes de otimizar (Q-243).
2. **CMake minimo 3.20 -> 3.25** (`CMakeLists.txt`): alinha com os presets (schema 6) e com o README.

## Proximas tarefas (ordem recomendada), ainda nao feitas

- **Q-247 (A, logs):** delta de warnings/errors por benchmark (captura inicial/final), com codigo, subsistema e
  timestamp. Aceitacao: um export mostra so os eventos do intervalo; nenhum contador de erro sem origem.
- **Q-244 (A, zonas):** quebrar `Update (audio, pool)` em `Update.Audio`, `Update.JobDispatch`,
  `Update.JobWait`, `Update.ComponentUpdate`, `Update.TransformPropagation`, `Update.SceneMaintenance`,
  `Update.Other`. Aceitacao: as zonas localizam o gargalo. (Zonas aproveitam `Zone::LoopGap` ja adicionado.)
- **Q-246 (B, sombras):** componente `CastShadows` por objeto + filtro no passe de sombra. Aceitacao: objeto
  sem a flag nao entra no passe; sem regressao visual nos que a tem.
- **Q-248 (B, validacao):** ligar debug layer / validation layers em Debug e QA, desligado em Release/bench, via
  config. Aceitacao: build de QA roda com validacao; bench sem.
- **C (medir-primeiro), apos o build de verificacao:** Q-243 (TLAS estatico/dinamico), Q-245 (memoria),
  Q-250 (escala). Cada um com os experimentos 0/1/10/100% de dinamicos (RT) e ciclos load/unload (memoria).

## Nao entra nas cegas

Nada de C. Alterar algoritmo de RT, fisica, sombra ou memoria sem antes medir contraria a propria auditoria e
some o ganho no ruido de um build gigante.
