# PLANO 042 — VXGI como alternativa ao DDGI (iluminação indireta por voxel)

Autor: Flow. Status: **APROVADO pelo Juiz na segunda rodada (processo 120, 31/12/2026)**, com a regra de migração do `probeGi` (seção 5, passo 1). O aval do plano 08 foi dado pelo coordenador (decisão 4 da segunda rodada, 31/12): não é mais condição.
Commit-base: `ba3eedf`. Recurso 23 do processo 120. **Alternativa**: o DDGI fica como padrão.
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (decisão 3: uma escolha só, `giMode`, com `off`, DDGI, VXGI e SSGI; o VXGI da NVIDIA não entra; decisão 6).

## 1. Resumo

VXGI é iluminação indireta por voxel: a cena vira uma grade de voxels com cor e opacidade, e a luz que
quica é calculada por cones nessa grade. O usuário escolhe, em "Iluminação indireta", "VXGI (voxel)" em
vez de "DDGI". O DDGI continua o padrão, e nunca os dois rodam juntos.

## 2. Mapa do dado (de ponta a ponta)

| Etapa | Arquivo e linha (conferidos) | Situação |
|---|---|---|
| Configuração de GI (dona) | `engine/render/include/tool/render/lighting.hpp:68` (`struct LightingSettings`) e `:105` (`bool probeGi = false;`) | `probeGi` existe; `giMode` **não existe** |
| JSON da cena | `apps/editor/project.hpp:807` (grava `probeGiRaysPerProbe`, `probeGiBudget`, ...) | o campo `giMode` entra aqui |
| Tabela do Console | `apps/editor/console_settings.hpp:94` (`TS_BOOL("probeGi", ...)`) e `:95` (`add(...)` de `probeGiPreset`, `Kind::Int`) | `giMode` entra como `Kind::Enum` (o tipo já existe em `console_settings.hpp:17`) |
| Sincronia com a engine | `apps/editor/gi_sync.cpp:51` | envia a configuração ao `GpuRenderer` |
| DDGI | `engine/render/include/tool/render/ddgi_pass.hpp:15` (`class DdgiPass`) | padrão |
| Volume DDGI | `third_party/LightPrism/include/LightPrism/Rt/DdgiVolume.hpp` | não muda |
| Saída de GI no shader | `assets/shaders/hlsl/pbr.hlsl:70` (`GiMap : register(t21)`: rgb = irradiância/π, a = quanto substitui o ambiente) | **VXGI escreve no mesmo `GiMap`**: nenhum registrador novo |
| Nota de limite | `lighting.hpp:147` | objeto de voxel não é ray traced; o VXGI não depende disso |

Conferido: não há código VXGI no repositório (busca anterior). `probeGi` tem **padrão `false`** em
`lighting.hpp:105`; a decisão 3 diz que o DDGI é o padrão. **Não verificado** se a cena nova liga o DDGI
(`createDefaultContent`): a conferir antes do código.

## 3. Bits e registradores

Nenhum bit de material (a GI é global). O VXGI usa compute (shader próprio), com a grade como textura 3D e UAV.
A saída vai para `GiMap` (`t21` de `pbr.hlsl`), o mesmo slot do DDGI, com o mesmo formato. Sem registrador novo.

## 4. Estudo de técnicas

**A. VXGI da NVIDIA (SDK).** **Fora por decisão do coordenador.**

**B. Cone de voxel próprio (Crassin et al., 2011), portátil (escolhida).** Grade com mipmap; cada pixel lança
alguns cones. Custo: injeção de luz a cada N quadros e cones por pixel. Fonte: Crassin, Neyret, Sainz, Green,
Eisemann, Pacific Graphics 2011
(https://research.nvidia.com/publication/2011-09_interactive-indirect-illumination-using-voxel-cone-tracing):
resumo da busca, que cita 25 a 70 FPS em GTX 480 para dois saltos de luz (**não lido na íntegra**).
Slides GTC 2012 (https://developer.download.nvidia.com/GTC/PDF/GTC2012/PresentationPDF/SB134-Voxel-Cone-Tracing-Octree-Real-Time-Illumination.pdf): **não abertos**.

**C. Mistura de sondas e voxel.** Mais complexa, sem ganho claro frente ao DDGI. Fora.

Escolha: **B**. Funciona em GPU com compute (a RX 6500 XT tem; o RHI tem compute onde o aparelho suporta,
processo 120, dúvida 1). Sem compute (GLES): **fallback para DDGI com aviso**.

## 5. Implementação passo a passo

Dono: **`engine/render`** para a escolha `giMode` (`lighting.hpp`, dono é o plano 08: ver seção 12).
Grade e cones: `third_party/LightPrism/include/LightPrism/Rt/VoxelCone.hpp` (arquivo novo, ao lado de `DdgiVolume.hpp`).

1. **Escolha única (decisão 3).** `LightingSettings::giMode` (enum: `off`, `ddgi`, `vxgi`, `ssgi`), no fim
   da struct de `lighting.hpp`. **Migração (corrigida pelo Juiz):** JSON sem `giMode` segue `probeGi`: `probeGi = true` vira
   `ddgi`; `probeGi = false` vira `off`. Assim nenhuma cena antiga liga o DDGI sozinha (`lighting.hpp:105` tem `probeGi = false`
   por padrão). Cena nova segue o que já escolhe hoje (`createDefaultContent` e os presets de `project.hpp:692-704`).
   Os campos `probeGi*` continuam como ajustes do DDGI. **Nenhuma chave `gi.mode` separada.**
2. **Grade.** 128³ voxels, RGBA16F (cor e opacidade), mipmap de 7 níveis. Tamanho: 128³ x 8 B = 16 MiB; com a
   cadeia de mips (x 8/7) = 18,3 MiB. (Número corrigido: a versão anterior dizia 22 MiB, a conta dá 18,3.)
3. **Voxelização.** Passe em compute que escreve cor e opacidade. Roda a cada N quadros (`vxgiUpdateEvery`).
4. **Injeção.** Luz do sol e luzes locais do cluster existente (`engine_cluster_lighting.hlsli`).
5. **Cones.** Cada pixel lança `vxgiCones` cones (4 a 8) com mip pelo diâmetro. Resultado gravado em `GiMap` (`t21`).
6. **Passe.** `giMode == vxgi` roda o VXGI e **não** roda o `DdgiPass`. Um por quadro.
7. **Fallback.** Sem compute: cai para `ddgi`, com aviso `TOOL-xxx`. Nunca fica sem GI.
8. **Espelho OpenGL.** Sem compute no GLES: não suportado nesta versão.

## 6. Configurações (chaves reais)

| Chave | Onde | Faixa | Padrão | Tela e console |
|---|---|---|---|---|
| `giMode` | `LightingSettings` (`lighting.hpp:68`), JSON em `project.hpp:807`, tabela `console_settings.hpp` (`Kind::Enum`) | `off`, `ddgi`, `vxgi`, `ssgi` | derivado de `probeGi` (passo 1) | Iluminação indireta; `settings.set giMode vxgi` |
| `vxgiResolution` | idem (`Kind::Int`) | 64, 128, 256 | 128 | Configurações de GI |
| `vxgiCones` | idem | 4 a 8 | 5 | idem |
| `vxgiUpdateEvery` | idem | 1 a 8 | 2 | idem |

Desligado (`ddgi` como padrão): nada muda. Todos os padrões antigos ficam.

## 7. Inspector e nós de shader

- **Inspector**: campo "Iluminação indireta" com as opções. Texto PT e EN.
- **Nós de shader**: a luz indireta entra pela entrada de iluminação existente (`GiMap`). Nenhum nó novo sem plano de Shader Nodes.

## 8. Guia de uso e ajuda

**Guia (PT):** em "Iluminação indireta", escolha "VXGI (voxel)". O padrão continua DDGI. Use VXGI para cenas
com muitas superfícies pequenas coloridas. Em GPU sem compute, o sistema volta ao DDGI e avisa.

**Ajuda (PT):** "VXGI: iluminação indireta por voxel, alternativa ao DDGI. O DDGI continua sendo o padrão."

**Ajuda (EN):** "VXGI: voxel-based indirect lighting, an alternative to DDGI. DDGI remains the default."

Exemplo (**não compilado**): `cena.luz.giMode = "vxgi";` — a sintaxe depende do plano 019.

## 9. Testes (com valores esperados)

- **Unidade `tests/test_voxel_cone.cpp`** (novo; lista de `tests/CMakeLists.txt`). **Deve falhar antes** (o módulo não existe):
  (a) grade vazia dá luz zero;
  (b) luz de 1,0 num voxel aparece no mip seguinte com média de 0,125 (1/8, cubo 2x2x2);
  (c) cone de diâmetro maior lê mip maior (contador de mip);
  (d) `giMode` `"ddgi"` antigo (`probeGi = true`) abre como `ddgi`; `giMode` inválido cai em `ddgi` com aviso.
- **Selftest:** `settings.set giMode vxgi` alterna sem travar; contador de passes: `DdgiPass` = 0 com VXGI.
- **Teste que abre a engine (não medido).** Roda com `ToolEditor.exe --project <teste> --console-server` e `tools/console_client.py` (mesmo caminho do plano 024). Cena de teste própria; `view.screenshot` com `giMode ddgi` e `vxgi`
  na mesma cena. Critério: a área de luz refletida muda pelo menos 15% no canal médio; `ddgi` igual ao baseline.
- **Tempo de GPU (`console_commands_perf.hpp:104`).** Resolução 64, 128, 256; 4 e 8 cones. **Não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** Grade 128³: 18,3 MiB com mips. A opção 256³ custa 128 MiB sem mip (cerca de 146 MiB com mip):
**fica fora da meta de 32 MiB**; a opção existe, mas a tela deve avisar o custo. Tempo: meta de
até 2 ms por quadro com 128³ e 5 cones, atualizando a cada 2 quadros. **Não medido.**

## 11. Riscos, limites e como reverter

- Vazamento de luz entre paredes finas: limite do método com voxel grosso.
- Custo de GPU alto na RX 6500 XT: a medição decide.
- Grade desatualizada em objeto que se move: atraso visível com atualização a cada N quadros.
- Reverter: `giMode = "ddgi"`. O DDGI nunca sai.

## 12. Devoluções e dependências

- **Plano 08 (`docs/planos/08_PLANO_GI_LIGHTPRISM_V2.md`, dono do GI):** aval dado pelo coordenador (decisão 4 da segunda
  rodada, 31/12). A chave `giMode` está aprovada. Pendência de documento, não de código: o plano 08 registra a chave no seu texto.
- **Devolvido ao planejador de renderização:** `gpu_renderer.hpp` (escolha entre DDGI e VXGI) e `ddgi_pass.hpp`.
- **Devolvido ao planejador de iluminação:** a injeção usa a luz do cluster; mudança em `engine_cluster_lighting.hlsli`
  (ver plano 024, seção 2).
- **Desempenho:** passes pesados; medir antes de codar (lei 74).
- **Plano 040 (exposição):** para o resultado indireto não estourar.

Leis: 3 (um dono do GI: plano 08), 13 (`lighting.hpp` com 1 campo; `VoxelCone.hpp` novo), 34, 47 (teste que falha
antes), 62 (modo de depuração para mostrar a grade), 74 (medir), 136 (aviso `TOOL-xxx` no fallback).

## 13. Não verificado

- Documentação oficial do VXGI da NVIDIA (fora do escopo).
- Padrão de `probeGi` em cena nova (`createDefaultContent`): não conferido.
- Compute no RHI para a voxelização: não aberto em detalhe.
- Custo real: nada medido.
- Slides de GTC 2012: não abertos.
