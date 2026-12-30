# Plano 28 — Fechamento dos 6 Pontos Estruturais sob a Lei 4

> Criado em 26/12/2026, a pedido do João, sob disciplina de ferro da **Lei 4**.
> **Regra de ouro (Lei 4):** toda tarefa só entra na fila se servir diretamente a um dos **3 Pilares** (*1. Render multi-backend estável*, *2. Editor utilizável*, *3. Escala comprovada*) e **features começadas devem ser concluídas antes de abrir novas**.
> **Sem duplicação:** fichas técnicas detalhadas permanecem nos seus planos donos (`03`, `10`, `14`, `23`, `25`); este documento consolida ordem, dependências, portões e critério objetivo de fechamento dos 6 pontos estruturais.

## Capa

### 1. Objetivo
Fechar as 6 lacunas estruturais que hoje impedem a engine de provar estabilidade, paridade multi-backend e escala real: **CI real CPU-only**, **Golden images por backend**, **OpenGL de compatibilidade confiável**, **glTF com skinning/animação real**, **Animação esquelética completa (pré-requisito da Lei 5)** e **Mobile/toque validado em dispositivo/emulador real**.

### 2. É necessário?
Sim. Sem fechar esses 6 pontos:
- Regressões de render passam despercebidas porque não há golden images comparando D3D12, Vulkan e OpenGL (`14_PLANO_PENDENCIAS_E_ESTABILIDADE.md:16` — "OpenGL de cabeça para baixo e luz do céu em sala fechada passaram por falta de teste visual").
- Não existe CI automático rodando build CPU-only + `ctest` núcleo + `check_laws.py` + `bugcout.py --check`.
- `glTF` sem skinning e animação esquelética incompleta bloqueiam a Lei 5 e o uso real de personagens 3D.
- Suporte a toque/Android permanece teórico sem validação prática em tela tátil.

### 3. Estado real e Donos dos 6 Pontos

| # | Ponto estrutural | Pilar (Lei 4) | Plano dono | Situação atual | Critério objetivo de fechamento |
|---|---|---|---|---|---|
| 1 | **Sem CI real** | Pilar 1 & 2 (Base) | **Este plano (28)** | Existe `.github/workflows/ci.yml`; ainda não ficou verde (`BUG-408`) | Workflow GitHub Actions CPU-only verde: configure + build núcleo + `ctest` núcleo + `check_laws.py` + `bugcout.py --check` em todo push/PR |
| 2 | **Sem golden images por backend** | Pilar 1 (Render) | [Plano 14 (H1)](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md) / Processo 018 | Em parte (captura existe, falta suíte de comparação) | 3+ cenas de referência capturadas e comparadas por tolerância PSNR/RMSE em D3D12, Vulkan e OpenGL sem inversão nem falha de pass |
| 3 | **OpenGL como modo de compatibilidade frágil** | Pilar 1 (Render) | [Plano 03](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) / [Plano 14 (C)](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md) | Em parte (4 avisos; sem suíte de paridade mínima) | Diagnóstico explícito de recursos não suportados (sem crash/tela preta), paridade mínima de PBR/sombras/UI validada pelas golden images |
| 4 | **glTF sem skinning/animação de verdade** | Pilar 2 & 3 (Escala) | [Plano 14 (H6)](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md) / [Plano 10](10_PLANO_ANIMACAO.md) | Não existe (importador ignora ossos/pesos/clipes) | Importar `.glb`/`.gltf` com `SKIN`/`JOINTS_0`/`WEIGHTS_0` e `ANIMATION` preservando hierarquia de ossos e clipes no editor |
| 5 | **Animação esquelética incompleta** | Pilar 2 & 3 (Escala) | [Plano 10](10_PLANO_ANIMACAO.md) (A1–A5) | Bloqueada pela Lei 5 até concluir base | Skinning na GPU/CPU funcionando em Play, timeline/clipes com blend básico e regressão testada em `ctest` |
| 6 | **Mobile/toque ainda teórico** | Pilar 3 (Escala) | [Plano 23](23_PLANO_MOBILE_E_TOUCH.md) / [Plano 25](25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md) | Em parte (roteamento multi-toque no SpriteUI pronto, sem validação real) | Validação em dispositivo/emulador Android ou toque real: botão, joystick virtual e `PanelInputSession` multi-ponteiro respondendo sem perda de foco |

### 4. Fora do escopo
- Reescrever as fichas técnicas já existentes nos planos `03`, `10`, `14`, `23` e `25` (este plano apenas governa ordem, portões da Lei 4 e o item inédito de CI real).
- Abrir novas features experimentais (SDF, cabelos, física na GPU) antes de concluir estes 6 pontos.

### 5. Depende de
- Fim do build/teste em andamento (`task-5853`).
- Aprovação do **Juiz-1** nos autos `050` antes de implementar o workflow de CI ou iniciar qualquer etapa.

### 6. Ordem de Fechamento (Portões da Lei 4)

| Ordem | Item | Tamanho | Por que nesta ordem |
|---|---|---|---|
| **1º** | Ponto 1: **CI real CPU-only** | P | Protege todo commit seguinte com `ctest` + `check_laws.py` + `bugcout.py --check` automáticos |
| **2º** | Ponto 2: **Golden images por backend** (14 H1) | M | Cria a rede de segurança visual antes de mexer em OpenGL ou shaders |
| **3º** | Ponto 3: **OpenGL compatibilidade sólida** (03 / 14 C) | M | Com golden images prontas, corrige paridade mínima e diagnóstico claro sem regressão |
| **4º** | Ponto 4: **glTF skinning/animação** (14 H6) | G | Desbloqueia importação real de personagens para o sistema de animação |
| **5º** | Ponto 5: **Animação esquelética completa** (10 A1–A5) | G | Só entra após H6 pronto; fecha o ciclo de personagem animado |
| **6º** | Ponto 6: **Mobile/toque validado** (23 / 25) | M | Valida em hardware/emulador real o input multi-toque e UI responsiva |

### 7. Decisões do usuário
1. **Rodar CI CPU-only sem exigir GPU dedicada no runner gratuito do GitHub Actions?** Recomendação: **Sim** — compilar núcleo CPU + `ctest` CPU + `spriteui_tests.py` + `check_laws.py` + `bugcout.py --check`, deixando golden images GPU para runner local/self-hosted.
2. **Travar abertura de novas features fora dos 3 Pilares até fechar os 6 pontos?** Recomendação: **Sim** — aplicação estrita da Lei 4.

---

## Ficha — Etapa 1 (Inédita): CI Real CPU-only (GitHub Actions)

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Criar um workflow de CI CPU-only que execute automaticamente em push/PR: configure + build do núcleo CPU, `ctest` do núcleo, `spriteui_tests.py`, `check_laws.py` e `bugcout.py --check`. |
| **Por que agora** | Dos 6 pontos estruturais, é o único sem ficha em outro plano e o que protege imediatamente todos os outros 5 pontos contra regressões silenciosas. |
| **Arquivos** | Novo `.github/workflows/ci-cpu.yml` (sem alterar código C++ da engine). |
| **Passos** | 1. Configurar runner `windows-latest` (ou `ubuntu-latest` conforme presets CMake do projeto) com CMake + Ninja/MSVC + Python 3. 2. Rodar `check_laws.py` e `bugcout.py --check` (falha rápida se violar lei). 3. Compilar alvos CPU-only e rodar `ctest` do núcleo + `python tools/testes/spriteui_tests.py`. 4. Publicar logs de falha como artifact. |
| **Testes** | Execução do workflow em branch de teste: deve falhar se um teste de `ctest` ou `check_laws.py` falhar, e passar quando tudo estiver verde. |
| **Medição** | Tempo total do job de CI (meta: <= 10 minutos para feedback rápido). |
| **Aceite** | - [ ] `ci-cpu.yml` roda build + `ctest` núcleo + `spriteui_tests.py` + `check_laws.py` + `bugcout.py --check`.<br>- [ ] Não depende de GPU física nem de `ToolEditor.exe` em janela. |
| **Riscos** | Divergência de flags CMake entre máquina local e runner. Mitigação: usar exatamente as mesmas flags de `tools/testes/spriteui_tests.py` e do preset CPU do repositório. |
| **Como reverter** | Remover `.github/workflows/ci-cpu.yml`. |
| **Leis** | Lei 4 (concluir base antes de novas features), Lei 13, Lei 34, Lei 47, Lei 74. |
