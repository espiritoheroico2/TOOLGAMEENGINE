# Ativos: LIGHTPRISM (Light Prism, iluminação e recursos visuais)

> Gerado pelo Arch em 2026-12-31 a partir de `docs/processos`, `docs/flow` (pareceres 024 a 044), `docs/arch` e `docs/planos`. Só pendências reais. Os planos do Flow estão no processo 120 (sentença por plano). Ver também o processo 122 (sombras), que fica em DESEMPENHO.
>
> **Verificado no código em 2026-12-31 (`git grep`, somente leitura):** símbolos de 0 arquivos: `motionBlur`, `contactShadow`, `colorGrad`, `autoExposure`, `godRay`, `penumbra`, `dispersion`, `VXGI`, `vertexPaint`, `terrainBlend`, `roughnessMap`, `skyHdri`, `skyAtmos`, `Decal`, `ProbeGrid`. Existem: `octahedral` (12 arquivos), `ribbon` (15), `impostor` (1), `SSGI` (1), `HDRI` (1), `decal` (1). **Ausência de símbolo não prova que o recurso falta**: os nomes podem ser outros. Cada item abaixo diz se isso foi conferido.

## 1. Pendências reais

| # | Pendência | Origem | Arquivos | Critério de pronto |
|---|---|---|---|---|
| L1 | **Recursos de render aprovados ou liberados para código, sem símbolo no código**: penumbra variável (025), dispersão de luz (026), desfoque de movimento (027), correção de cor (032), exposição automática (040), raios de luz em pós-processo (041), mistura de terreno (030), sombras de contato (031), céu HDRI (033), céu e atmosfera (039), SSGI (043), VXGI (042). Liberados para código: rugosidade (024), pintura em render target (034), pintura de vértices (035), decalques (036), sonda de reflexo móvel (037) | 120 (sentença), flow/024 a 044 | `engine/render/`, `third_party/` (a localizar por plano) | Cada um: teste que falha antes, código, medição antes e depois, tela. Um por vez |
| L2 | **Decisão A3 (ProbeGrid)**: o processo 007 ainda mostra "consulta ao João", mas a decisão do João já foi tomada (086-B: `ProbeGrid` legado aposentado; 0 arquivos com o símbolo). Falta a sentença de fechamento do 007 | 007, 086 (finalizado) | — | Sentença registra A3 como fechado; lista do 007 atualizada |
| L3 | **Plano 08 (GI v2)**: o GI antigo da CPU saiu em 23/12, falta ver na tela. Resto na fila (Estágio 3, A5) | planos/08 | `engine/` (GI) | Visto na tela; etapa 3 com teste |
| L4 | **Quadro HDR, partículas e sombra por volume** (processo 123): Parte B travada por 4 perguntas: céu grava `w == 0`? (depende da limpeza do G-buffer); curva de tom antes do FSR 1 (RCAS); formato do alvo do espelho (`mirror.hlsl`); captura da sonda sem curva de tom | 123 (seção "Leitura para destravar a Parte B") | `skybox.hlsl`, `mirror.hlsl`, FSR 1 | Respostas conferidas no código e sentença da Parte B |
| L5 | **Luz volumétrica por distância configurável** (item 5 do processo 119): código compilado, falta ver na tela | 119 | luz volumétrica | Visto na tela; entrada suave ao aproximar |
| L6 | **Luz do tiro e denoise** (itens 6 e 21 do 119): tiro sem volumétrica; denoise do RT até 20 vezes o máximo atual, e o mesmo no GI do LP. Código compilado; falta rodar e ver | 119 | RT e GI | Medido e visto na tela |
| L7 | **Quadro de render graph e recursos do LP** (proposta, 492 linhas) e **nuvens e partículas volumétricas** (proposta, 383 linhas). Sem código | arch/023, arch/024 | — | Sentença do Juiz; plano por etapa |
| L8 | **Ideias de Efx Area e sombra por SDF** para lanternas e luzes pequenas: só anotado | planos/20 | — | Decisão do João antes de qualquer etapa |

## 2. Origens classificadas

| Documento | Classe | Nota |
|---|---|---|
| processos/007 | QUASE | L2 |
| processos/120 | ATIVO | Sentença por plano dos recursos do LP. Base de L1 |
| processos/123 | ATIVO | L4 |
| flow/024 | ATIVO | Liberado para código, sem símbolo (L1) |
| flow/025 a 033 | ATIVO | Aprovados no plano; código não conferido (L1) |
| flow/034 a 037 | ATIVO | Liberados para código; sem símbolo (L1) |
| flow/038, 039, 040, 041 | ATIVO | Aprovados no plano; código não conferido (L1) |
| flow/042, 043 | ATIVO | VXGI e SSGI como alternativas ao DDGI. `SSGI` em 1 arquivo, `VXGI` em 0 (L1) |
| flow/044 | ATIVO | Nós de shader dos recursos do LP (decisões do coordenador) |
| planos/08 | ATIVO | L3 |
| planos/20 | ATIVO (parado) | L8 |
| arch/023 | ATIVO | L7 |
| arch/024 | ATIVO | L7 |
| arch/DIAGRAMAS_UML_ARCHITECH | ATIVO (referência) | Diagramas UML do Arch. Não move |

## 3. Não verificado

- Não foi lido, item a item, o estado de código de cada plano do Flow (024 a 044). A tabela de símbolos acima é só indício.
- O processo 120 diz "planos escritos, em julgamento". Este arquivo não cria sentença.
