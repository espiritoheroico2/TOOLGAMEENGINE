# Guia de Absorcao da Trilogia UI/UX para o Painter

Biblioteca base: `docs/LIVROS UI E UX com imagens/`
Total: **3 livros (300 regras)** + **18 pranchas tecnicas ilustradas (1344x756 px, JPEG)**.
Objetivo: consulta rapida e cirurgica para a revisao artistica da UI da ToolEngine/SpriteUI apos a zeragem dos bugs, alinhada as preferencias do Joao (estabilidade, leveza, margens/paddings corretos, legibilidade humana).

---

## 1. Mapa dos 3 Volumes (O que buscar em cada livro)

### Livro 1 — Arquitetura de UI, HUDs e Displays (Regras 001–100)
Arquivo: `docs/LIVROS UI E UX com imagens/Livro 1_ Arquitetura de UI, HUDs e Displays — Guia Definitivo para SpriteUI.md`
- **Parte I (Cap. 1–2):** Visao foveal/parafoveal/periferica, Gestalt, carga cognitiva, Fibonacci/Proporcao Aurea, **Grid Base-8 (8pt) e Sub-grid 4pt**, whitespace e alinhamento optico vs. geometrico.
- **Parte II (Cap. 3–4):** Camadas (`Z-Order`), elevacao, 6 estados de controle, **SDF vs. Nine-Slice**, clipping/portais, anatomia tipografica, **numerais tabulares**, MSDF/TrueType, contraste **WCAG e APCA**.
- **Parte III–IV (Cap. 5–6):** 4 dimensoes de UI, **9 zonas de ancoragem e Safe Zones (90%-93%)**, displays de alta densidade (IDEs/ferramentas), fisica de molas (*springs*), timing budget e `ReducedMotion`.
- **Parte V (Cap. 7):** Pipeline de 7 etapas e **Checklist de Auditoria Visual de 15 Pontos** (usar antes de aprovar qualquer tela).
- **Parte VI (Blocos 1–10):** Regras 001–100.
- **Parte VII (Cap. 8–9):** Mapeamento direto para `SpriteUI` (`ThemeTokens.hpp`, `PanelSdf.hpp`, `TextLayout.hpp`, `MsdfAtlas.hpp`, `Animation/`).

### Livro 2 — UX, Acessibilidade e Usabilidade (Regras 101–200)
Arquivo: `docs/LIVROS UI E UX com imagens/Livro 2_ UX, Acessibilidade e Usabilidade — Guia Definitivo para SpriteUI.md`
- **Parte I (Cap. 1–2):** Modelos mentais, affordances/significantes, Ciclo de Norman (Golfos), **Lei de Fitts, Hick-Hyman, Jakob e Limiar de Doherty (400 ms)**.
- **Parte II (Cap. 3–4):** Hierarquia rasa vs. profunda, divulgacao progressiva, estados vazios construtivos, ergonomia de formularios (`TextField`, `Slider`, `ColorPicker`), validacao inline, Undo/Redo, Drag & Drop/Docking.
- **Parte III (Cap. 5–6):** **WCAG 2.2 (POUR)**, daltonismo + redundancia semantica, alvos motores, `HoldToToggle`, **4 Leis do Foco**, navegacao espacial 2D (`SpatialNavigation.hpp`), entrada multimodal.
- **Parte IV (Cap. 7):** **10 Heuristicas de Nielsen**, regra dos 5 usuarios (85%), etica (sem *dark patterns*).
- **Parte V (Blocos 11–20):** Regras 101–200.
- **Parte VI (Cap. 8–9):** Mapeamento para `InputRouter.hpp`, `Modal.hpp`, `SpatialNavigation.hpp`, `UxPrimitives.hpp`, `UIConfig.hpp`, `ThemePalette.hpp`.

### Livro 3 — Teorias Visuais, Pintura, Desenho Vetorial e Design Systems (Regras 201–300)
Arquivo: `docs/LIVROS UI E UX com imagens/Livro 3_ Teorias Visuais, Pintura, Desenho Vetorial e Sistemas de Design — Guia Definitivo para SpriteUI.md`
- **Parte I (Cap. 1–2):** Armadilha do HSL vs. **OKLCH/Oklab**, relatividade da cor, **rampas tonais 50–950** e *hue shifting*; 7 componentes da luz 2D, leitura de 4 materiais, 6 movimentos esteticos.
- **Parte II (Cap. 3):** Pipeline de pintura de icones em 4 etapas; arte e engenharia de molduras pintadas para `NineSlice.hpp`.
- **Parte III (Cap. 4–5):** Curvas Bezier cubicas, **Squircle (continuidade G2)**, operacoes booleanas, **keylines 24x24 dp**, peso optico e **alinhamento ao pixel grid**.
- **Parte IV (Cap. 6):** **Design Tokens em 3 camadas** (primitivos, semanticos, componente), **Atomic Design** em C++, multi-theming e densidade.
- **Parte V (Blocos 21–30):** Regras 201–300.
- **Parte VI (Cap. 7–8):** Mapeamento para `ColorMix.hpp`, `ThemePalette.hpp`, `ThemeTokens.hpp`, `PanelSdf.hpp`, `SpriteUI.hlsl`, `ShapeDrawBuilder.hpp`, `Icon.hpp`, `NineSlice.hpp`, `UIBuilder.hpp`.

---

## 2. Indice das 18 Pranchas Ilustradas

Pasta base: `docs/LIVROS UI E UX com imagens/pranchas/`
(Indice original em `LEIA-ME_INDICE_DAS_PRANCHAS.txt`).

| Prancha | Arquivo | Tema / Quando consultar |
|---|---|---|
| **L1-01** | `L1/L1_Prancha_01_Zonas_Percepcao_Visual_HUD.jpg` | Visao foveal, parafoveal e periferica em HUDs/paineis |
| **L1-02** | `L1/L1_Prancha_02_Proporcao_Aurea_Fibonacci_e_Grid_8pt.jpg` | Proporcao Aurea, Fibonacci e **Grid Modular Base-8** (paddings/margens) |
| **L1-03** | `L1/L1_Prancha_03_Pilha_Z_Order_e_NineSlice_vs_SDF.jpg` | Pilha Z-Order, elevacao e escolha Nine-Slice vs. SDF |
| **L1-04** | `L1/L1_Prancha_04_Anatomia_Tipografica_Tabulares_e_MSDF.jpg` | Metricas de fonte, numerais tabulares e MSDF |
| **L1-05** | `L1/L1_Prancha_05_4_Dimensoes_UI_Jogos_e_Safe_Zones_HUD.jpg` | 4 dimensoes da UI e ancoragem / Safe Zones 90%-93% |
| **L1-06** | `L1/L1_Prancha_06_Fisica_Animacao_Molas_e_Timing_Budget.jpg` | Curvas de animacao, molas e orcamento de tempo |
| **L2-01** | `L2/L2_Prancha_01_Ciclo_de_Acao_Norman_e_Dois_Golfos.jpg` | Ciclo de Norman, Golfos de Execucao e Avaliacao |
| **L2-02** | `L2/L2_Prancha_02_Leis_Fitts_Hick_Hyman_e_Doherty.jpg` | Tamanho de alvos (Fitts), escolhas (Hick) e latencia (Doherty) |
| **L2-03** | `L2/L2_Prancha_03_Arquitetura_Informacao_e_Formularios_Undo.jpg` | Hierarquia rasa/profunda, ergonomia de formularios e Undo |
| **L2-04** | `L2/L2_Prancha_04_Daltonismo_Redundancia_Semantica_WCAG.jpg` | Daltonismo, redundancia semantica e contraste WCAG 2.2 |
| **L2-05** | `L2/L2_Prancha_05_Navegacao_Espacial_Focus_Trap_Multimodal.jpg` | Navegacao 2D, Focus Trap em modais e entrada multimodal |
| **L2-06** | `L2/L2_Prancha_06_10_Heuristicas_Nielsen_5_Usuarios_SUS.jpg` | 10 Heuristicas de Nielsen e validacao rapida |
| **L3-01** | `L3/L3_Prancha_01_Teoria_Cor_OKLCH_e_Rampa_Tonal_50_950.jpg` | Harmonias, **sRGB vs. OKLCH** e rampa tonal 50-950 |
| **L3-02** | `L3/L3_Prancha_02_Anatomia_da_Luz_2D_e_4_Materiais_UI.jpg` | Luz 2D e leitura de materiais em UI |
| **L3-03** | `L3/L3_Prancha_03_Pipeline_Pintura_Icone_e_Moldura_NineSlice.jpg` | Pintura de icones (4 etapas) e moldura Nine-Slice |
| **L3-04** | `L3/L3_Prancha_04_Curvas_Bezier_Squircle_G2_e_Booleanas.jpg` | Curvas Bezier, **Squircle G2** e operacoes booleanas |
| **L3-05** | `L3/L3_Prancha_05_Engenharia_Icones_Keylines_24dp_e_Pixel_Grid.jpg` | **Keylines 24x24 dp**, coesao de familia e pixel grid |
| **L3-06** | `L3/L3_Prancha_06_Design_Tokens_3_Camadas_e_Atomic_Design.jpg` | **Tokens em 3 camadas** e Atomic Design na SpriteUI |

---

## 3. Ordem Pratica de Uso na Revisao Artistica (Painter)

1. **Antes de abrir qualquer tela (Grid, Espacamento e Hierarquia):**
   - Ler **L1 Cap. 2 (2.3–2.4)** + **L1 Cap. 7.2 (Checklist 15 Pontos)** + **Prancha L1-02**.
   - Conferir `paddings`, margens e ritmo no **Grid Base-8 (4pt/8pt)** (preferencia explicita do Joao).
2. **Cores, Contraste e Temas Oficiais:**
   - Ler **L3 Cap. 1 (1.1–1.3)** + **L2 Cap. 5.2** + **Pranchas L3-01 e L2-04**.
   - Checar contraste WCAG/APCA, redundancia semantica (nao depender so de cor) e rampas 50–950 em `ThemePalette.hpp` / `ColorMix.hpp`.
3. **Icones, Superficies e Tipografia:**
   - Ler **L3 Cap. 5 (5.1–5.2)** + **L1 Cap. 3.4 e 4.2** + **Pranchas L3-05, L1-03 e L1-04**.
   - Alinhamento ao pixel grid, keylines 24dp, numerais tabulares em inspetores/telemetria e escolha SDF vs. Nine-Slice.
4. **Fluxo Humano, Alvos e Foco (Editor):**
   - Ler **L2 Cap. 2, 3.2 e 6.1** + **Pranchas L2-02, L2-03 e L2-05**.
   - Garantir alvos confortaveis (Lei de Fitts), divulgacao progressiva (recolher o que nao esta em uso, como a faixa de pincel/cor no Sprite Editor) e foco/modais previsiveis.
5. **Tokens e Consistencia Global:**
   - Ler **L3 Cap. 6 e Cap. 8** + **L1 Cap. 9** + **Prancha L3-06**.
   - Propor melhorias pequenas, de alto impacto e baixo custo de runtime em `docs/painter/`.
