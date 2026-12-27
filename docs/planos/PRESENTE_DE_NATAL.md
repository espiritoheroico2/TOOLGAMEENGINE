# Presente de Natal — Backlog de Evolução da MGE (Malus Game Engine)

> **Data:** 27/12/2026  
> **Status:** Para triagem e priorização do João antes de entrar em produção.  
> **Regra:** Itens ordenados por **dificuldade técnica** (Fácil → Média → Alta → Épica), cruzados com os processos atuais da [`LISTA_DO_JUIZ.md`](../processos/LISTA_DO_JUIZ.md).

---

## 1. Situação atual da fila de processos (27/12/2026)

Antes de puxar itens do Presente de Natal, este é o retrato exato da fila ativa na [`LISTA_DO_JUIZ.md`](../processos/LISTA_DO_JUIZ.md):

### Processos já entregues e validados no build de 27/12 (aguardando arquivamento/fechamento)
- **Monólitos eliminados da Lei 13 (8 de 10):** `013` (`main.cpp` 189L), `019` (`diligent_device.cpp` 257L / `soft_renderer.hpp` 1.119L), `053` (`console_commands.hpp` 1.100L / `coding_panel.hpp` 1.070L), `055` (`sprite_editor_panel.hpp` 756L / `shader_graph_panel.hpp` 975L), `scenes_spriteui.hpp` (1.159L).
- **Entregas funcionais e bugs:** `031`, `033`, `034`, `036`–`044`, `046`, `048` (SpriteUI Tempo A+B 100% — Plano `26` arquivado), `056`–`062` (Lei 36 zerada), `065` (Testes de Som — Plano `31` arquivado), `067`–`069` (Pontos 1–4: Touch Android, Export/Settings Android condicionais, Debug Visual de Som + PrincipiaSound).
- **Build Release 27/12:** `ToolEditor.exe` compilado `EXIT 0`, **199/199** `ctest` passando (`editor_selftest` 1.647/1.647; **35 processos arquivados** em `docs/finalizados/`).

### Processos abertos / em espera de decisão ou base
| Processo | Tema | Estado atual |
|---|---|---|
| `017` / `018` (`051`) | Fechar os 2 últimos monólitos (`editor_state.hpp` 1.995L e `gpu_renderer.hpp` 2.001L ≤ 1.200L) | Aguardando Passo 1 (imagens de referência) para quebrar `renderScene()` e `end()` |
| `035` | Dois sistemas de partículas | Em **CONSULTA AO JOÃO** |
| `045` | Plano 24 — Partículas com Imagem, Shader e Meshes | Plano aprovado; aguarda decisões do João (coincide com item **PN-12** abaixo) |
| `047` / `063` | Plano 25 — `InputButton`, `Joystick` virtual e UX do Inspector Touch | Planos aprovados; aguarda decisões D1/D2 + 2 decisões UX do João |
| `049` | Plano 27 — Teste de Peso de Recursos Gráficos | Plano aprovado |
| `050` | Plano 28 — Fechamento dos 6 Pontos da Lei 4 | Plano aprovado |
| `064` | Plano 30 v2 — Exportação Multiplataforma / Android + Play Store | Plano aprovado; produção pausada até fechar bugs (coincide com **PN-21** abaixo) |
| `002`, `003`/`005`, `004`/`006`, `010`–`016`, `020`–`026`, `029`–`030` | Auditorias de partes nunca julgadas (core, ECS, RHI, Newtoon, Plataforma2D, scripts, console/MCP) | Em varredura pelo Seeker (`SK-01`..`SK-25`) |

---

## 2. Lista do Presente de Natal — Ordenada por Dificuldade

### Nível 1 — Fácil (escopo localizado, baixo risco, entrega rápida)

- **[x] Concluído em 27/12 — PN-01 · Incremento automático de nomes na Hierarchy**
  - Ao criar objetos com o mesmo nome na Hierarchy, numerar automaticamente: `cube`, `cube(1)`, `cube(2)`...
- **[x] Concluído em 27/12 — PN-02 · Alinhamento visual da barra de janela e botão `?` (Help)**
  - Revisar encaixes visuais quebrados da interface do editor e corrigir o alinhamento do botão `?` (Help) na barra superior das janelas.
- **[x] Parcial (Concluído em 27/12: pasta obrigatória) — PN-03 · Caminho de destino obrigatório na Exportação + nome e ícone do executável**
  - Pasta de destino obrigatória entregue em 27/12. **Falta:** gerar executável com nome personalizado (ou nome do jogo) e permitir trocar o ícone do projeto na janela de exportação.
- **PN-04 · Margem do Canvas afastada das bordas da tela + slider configurável**
  - Evitar que o Canvas nasça esticado colado às bordas da tela; criar margem configurável com slider no Inspector/Canvas para ajustar a distância das bordas.
- **[x] Concluído em 27/12 — PN-05 · Triagem de `docs/estudos/Inovações e Recursos para MGE.docx`**
  - Concluída pelo Juiz em [`docs/estudos/TRIAGEM_INOVACOES_MGE.md`](../estudos/TRIAGEM_INOVACOES_MGE.md).
- **[x] Concluído em 27/12 — PN-06 · Documento de exemplos C++20 atuais + ≥ 30 sugestões de API intuitiva**
  - Entregue pelo Seeker-2 para revisão e anotações do João antes do plano de refatoração.

---

### Nível 2 — Média (integração entre 2–3 subsistemas, requer testes dedicados)

- **PN-07 · Splash Screen oficial da MGE (Fade in/out) + Ícone oficial do software**
  - Usar as 2 imagens da pasta `docs/imagens/` para exibir sempre o logotipo da **MALUS GAME ENGINE** com Fade in e Fade out ao abrir a engine ou qualquer jogo exportado; converter o logo para `.ico` oficial do executável/software.
- **PN-08 · Ordem das cenas na janela `Scenes` com drag-and-drop**
  - Permitir reordenar cenas por arrastar-e-soltar na janela `Scenes` *(reaproveitar padrão aprovado no processo `046` da Hierarchy)*, definindo a cena inicial e a ordem padrão de carregamento do jogo.
- **PN-09 · Scrollbar em elementos do Canvas (Lista) e no componente Janela (`Window`)**
  - Adicionar barra de rolagem automática quando itens de `List` ou filhos internos de `Window` excederem a área visível do componente.
- **PN-10 · Pontos de âncora automáticos no Canvas (9 âncoras + debug visual)**
  - Criar automaticamente os 9 pontos de âncora no Canvas (`left/center/right` × `up/mid/down`), invisíveis por padrão e visíveis via toggle de debug de âncoras; elementos escolhem sua âncora e mantêm posição proporcional ao redimensionar a tela sem esticar nem deformar a HUD.
- **PN-11 · Triggers de ativar/desativar Canvas via C++ e Narrative Code**
  - Expor comando/API direta em C++20 e bloco no Narrative Code para ligar/desligar qualquer Canvas da cena em tempo real.
- **PN-12 · Partículas com Mesh e Sprite/Imagem (→ vinculado ao [Plano 24](24_PLANO_PARTICULAS_IMAGEM_SHADER_MESH.md) / Processo `045`)**
  - **Não duplicar plano:** execução pertence ao Plano 24 (`045`), aguardando decisões do João (inclui consulta `035` sobre os dois sistemas de partículas).
- **PN-13 · Caixa de Efeitos (Effect Box) e recursos pendentes anteriores**
  - Resgatar e implementar a Caixa de Efeitos (volume espacial de efeitos/pós-processamento/áudio/partículas) e conferir demais itens pedidos anteriormente que ficaram sem entrega.

---

### Nível 3 — Alta (mudança arquitetural relevante em editor, runtime ou formato de dados)

- **PN-14 · Exportação limpa sem o Editor (runtime standalone)**
  - Garantir que o pacote exportado contenha **somente o jogo** (runtime enxuto sem código/UI do editor), integrado com nome personalizado e ícone do **PN-03**.
- **PN-15 · Entity Manager evoluído + Separação de Settings em 2 arquivos (Projeto vs. Perfis Gráficos/Som)**
  - Tornar o `Entity Manager` obrigatório e não-excluível em toda cena, com campo para selecionar um arquivo de perfil gráfico/sonoro por cena (fallback para as configurações da janela Settings).
  - Dividir o salvamento da janela `Settings` em **2 arquivos**: (1) configuração do projeto/exportação/metadados e (2) perfis de gráficos, som, sombras, RT, etc. — permitindo criar múltiplos perfis reutilizáveis por cena.
- **PN-16 · Configuration Canvas automático em toda cena**
  - Criar automaticamente em toda cena um Canvas de Configurações (visível na Hierarchy para customização, desativado por padrão), com janela em abas por categoria (Gráficos, Som, Acessibilidade, Efeitos, etc.) e rodapé com **Salvar**, **Resetar** e **Fechar**, aplicando mudanças em tempo real.
- **PN-17 · Animações nativas extensíveis no SpriteUI**
  - Implementar sistema nativo de animações no núcleo do SpriteUI (fade, escala/aumentar-diminuir, tremer, girar, etc.) funcionando em elementos de UI e sprites, com arquitetura de extensão para adicionar novas animações facilmente no futuro.
- **PN-18 · Componente `Projectile` com Object Pooling/Cache + caminho GPU-driven**
  - Criar componente `Projectile` que reaproveita projéteis em cache compartilhado (sem destruir/recriar ao atingir alvo, com limite configurável de cache e disparo simplificado estilo `pow(...)`), avaliando renderização direta na GPU enviando apenas posição/colisão para a lógica do jogo.

---

### Nível 4 — Épica (grande reestruturação de pipeline ou ponta a ponta multiplataforma)

- **PN-19 · Shader Nodes reais na GPU + Preview de qualidade + destravar parâmetros do material**
  - Fazer os grafos do Shader Nodes compilarem e rodarem **nativamente na GPU** (incluindo efeitos e animações por tempo em objetos da cena), elevar a qualidade visual do preview e corrigir o bloqueio indevido de parâmetros do material ao vincular um shader criado no Shader Nodes.
- **PN-20 · Grande refatoração do Narrative Controller (`Narrative Manager` + 4 blocos + variáveis globais)**
  - Ativação exclusiva via objeto `Narrative Manager` na Hierarchy (sem Transform, sem ícone na cena; no Inspector seleciona/cria arquivo e exibe variáveis/parâmetros).
  - Acesso completo a todos os objetos da cena e suas funções/parâmetros dentro dos nós.
  - Todo Narrative Code nasce automaticamente com 4 blocos: `Create`, `Start`, `Update`, `Save`.
  - Variáveis globais geradas em C++ da engine e persistidas entre todas as cenas.
- **PN-21 · Exportação Android ponta a ponta (→ vinculado ao [Plano 30 v2](30_PLANO_EXPORTACAO_ANDROID.md) / Processo `064`)**
  - **Não duplicar plano:** execução pertence ao Plano 30 v2 (`064`) usando o ambiente já instalado em `C:\ANDROID` (JDK 21, SDK 36, NDK 30, `apksigner`, `zipalign`). Pontos 1–3 (`067`/`068`) já entregues; falta compilar/empacotar/assinar e validar 1 APK de teste real.

---

## 3. Como usar este documento

Marque com `[x]` ou indique os códigos (`PN-01`..`PN-21`) que deseja promover para a fila de execução após revisarmos os resultados da varredura `SK-01`..`SK-25` do Seeker.
