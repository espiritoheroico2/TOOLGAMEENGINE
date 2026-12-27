# Area: audio / PrincipiaSound
Ultima visita: 2026-12-27
Status: limpo
Processos do Juiz ligados: 061

## Diagrama (produtor -> consumidor)
- `third_party/PrincipiaSound/include/pss/core/spsc_ring.hpp:25` (`std::make_unique<T[]>`) -> mixer/audio thread
- `third_party/PrincipiaSound/include/pss/core/sound.hpp` -> `src/core/sound.cpp:64` (`std::make_shared<Sound>(Tag{})`)
- `third_party/PrincipiaSound/include/pss/spatial/hrtf.hpp` -> `src/spatial/hrtf.cpp` (`computeShPseudoInverse`, `fitHrirEar`, `create`, maior 44L)
- `third_party/PrincipiaSound/tests/test_mixer.cpp` (30 funcoes, maior 68L)

## Notas historicas
| Data | Nota geral | Veredito | Lote |
|------|------------|----------|------|
| 2026-12-27 | 8.0/10 | APTO COM DIVIDA | 001 |
| 2026-12-27 | 9.5/10 | APTO (IR-061-03 fechada; falta build/ctest) | 004 |

## Irregularidades abertas
Nenhuma.

## Irregularidades fechadas
| ID | Resolucao | Lote | Data |
|---|---|---|---|
| IR-061-03 | `hrtf.cpp` (maior 44L) e `test_mixer.cpp` (maior 68L) via helpers `<= 80L` | 004 | 2026-12-27 |

## Ponto cego
- Demais arquivos de `PrincipiaSound` nao ligados a Lei 36 (DSP, dispositivos, streaming).
- Execucao em runtime de `test_mixer` apos refatoracao.
