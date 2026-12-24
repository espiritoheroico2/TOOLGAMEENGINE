# Flow 005 — A pasta Assets e a criação de assets e objetos

Aberto em 24/12/2026. Commit-base `39955c9` mais as mudanças locais, sem commit.

## 1. Pedido do João

"mande o flow analisar a pasta assets, criação de assets e objetos"

"Pasta assets" é entendida dos dois jeitos: a pasta `Assets` do projeto do usuário, com a janela dela, e a pasta `assets/` que vem com a engine (amostras, idiomas, shaders).

## 2. O que analisar

1. **Criar asset.** Importar, nova pasta, novo texto, novo material, duplicar, renomear, apagar. Para cada um: quantos passos, onde o arquivo nasce, o que o usuário vê e o que acontece quando dá errado.
2. **Usar asset.** Levar modelo, imagem, som e material para um objeto: arrastar, duplo clique, botão Assign, Inspector. Os caminhos dão o mesmo resultado?
3. **Criar objeto.** Botão Create e menu da Hierarchy, soltar na Scene, colar, duplicar, pelo script (`spawnCopy`) e pelo console (`obj.create`). Os nomes e os padrões são os mesmos em todos? O que falta?
4. **Onde cada coisa mora.** `Assets`, `Materials`, `Scripts`, `Scenes`, `Effects`, `Configs`. Dá para entender sem ler a ajuda?
5. **A pasta `assets/` da engine.** O que é amostra para o usuário, o que é interno, e se as amostras são fáceis de achar pelo editor.
6. **Ajuda.** Dicas da janela (`assets_tips.hpp`), guias da Help e exemplos: combinam com o que o editor faz?

## 3. Arquivos de partida

`apps/editor/assets_*.hpp/.cpp`, `assets_panel.hpp`, `editor_workspace_assets.cpp`, `project.hpp`, `material_asset.hpp`, `material_cache.hpp`, `editor_hier.cpp`, `hierarchy_panel*.cpp`, `editor_create_registry.hpp`, `drag_ref.hpp`, `viewport_tools.hpp`, `editor_workspace_inspector.cpp`, `help/*.hpp` e a pasta `assets/`.

## 4. Cenários

Use cenários comuns: trazer um boneco com textura e pôr na cena; fazer um chão de grama com um material e usar em dez objetos; trocar o material de dez inimigos de uma vez; dar um som à porta; criar uma moeda, transformá-la em modelo e espalhar vinte; renomear uma textura usada em três cenas; apagar por engano um arquivo em uso.

## 5. O que já se sabe

- O botão **New material** passa o caminho do arquivo onde a função espera a pasta do projeto: nasce uma pasta com nome de arquivo, e nenhum objeto consegue usar o material. Por leitura; a correção está em andamento com quem coordena.
- Só materiais em `<projeto>/Materials` funcionam em objetos.
- Apagar pela janela Assets é definitivo; pelo MCP, vai para a lixeira.
- `mat.*` e `asset.*` no console e no MCP estão sendo criados agora por quem coordena. Não repita, mas opine sobre os nomes.

## 6. Fase 1: só leitura

**Não edite nada e não crie arquivo no repositório.** Entregue o parecer no texto da resposta, no formato do seu cargo, com:

- tabela "o que quero fazer × caminhos × passos × problema";
- defeitos com arquivo, linha e a entrada que provoca, separados de gosto;
- os cenários, hoje e proposto;
- fase 2 em etapas pequenas: arquivos, teste que falha antes e o que o usuário ganha;
- o que exige plano próprio (prefabs já estão no plano 05).

## 7. Aceite

- Projeto que abre hoje continua abrindo, com os mesmos materiais e modelos.
- Nenhuma mudança apaga ou move arquivo do usuário sem perguntar.
- Um nome por ideia, igual na janela, no Inspector, no console e na ajuda.

## 8. Parecer (fase 1, 24/12/2026)

Importar e criar objeto simples funciona. O risco está em copiar e renomear.

| Quero | Como é hoje | Problema |
|---|---|---|
| Importar | Import, ou soltar na janela | Vai para a pasta atual. A textura do modelo precisa vir junto |
| Modelo na cena | Duplo clique, ou Add | Soltar na Scene não faz nada |
| Imagem ou som num objeto | Lista do Inspector | Arrastar para o campo não funciona, e a ajuda diz que sim |
| Material | Arrastar, lista, ou criar a partir do objeto | Só vale em `Materials`, sem subpasta |
| Copiar e colar objeto | Só o botão Duplicar | Não foi achado Ctrl+C, Ctrl+V ou Ctrl+D |
| Mover arquivo de pasta | Não há | — |
| Abrir script | Não há na janela Assets | Duplo clique em `.cpp` não faz nada |
| Amostras da engine (`assets/samples`) | Só os autotestes usam | O usuário não as encontra |

| Defeito | Conferência | Destino |
|---|---|---|
| D1. Editar a cópia de um material grava no original | Confirmado | BUG-292, **corrigido** |
| D2. Renomear arquivo perde ligações | Confirmado | BUG-300 |
| D3. Renomear material solta os objetos | Confirmado | BUG-301 |
| D4. "Assign" não atribui ao objeto | Confirmado | BUG-302 |
| D5. Duplicar estraga extensão dupla | Confirmado | BUG-303 |
| D6. `obj.create` ignora a posição padrão de câmera e luz | Confirmado | BUG-304 |
| D7. Ajuda promete arrastar para os campos | Confirmado | BUG-305 |
| D8. Material em subpasta de `Materials` não serve | Não conferido por quem coordena | Fase 2, etapa 3 |

Durante os comandos do MCP apareceu mais um: BUG-291 ("Novo material"), corrigido.

**Suspeitas:** apagar pela janela o material aberto no Inspector e clicar nele recria o arquivo; `.gltf` sem o `.bin` cria objeto invisível; importar nome repetido vira `x (2)` e quebra a referência interna do modelo.

## 9. Fase 2 proposta (uma etapa por vez, à espera do João)

| Etapa | O que muda | Teste que falha antes |
|---:|---|---|
| 1 | Renomear corrige todas as ligações, com uma lista única de campos de caminho, e o nome do material nos objetos | Um por campo de BUG-300 e BUG-301 |
| 2 | Duplicar mantém `.tool.cpp`, `.scene.json` e outras extensões duplas | `Hero.tool.cpp` vira `Hero_copy.tool.cpp` |
| 3 | Apagar pela janela avisa quem usa e manda para a lixeira do projeto, como no MCP | Arquivo apagado volta |
| 4 | Arrastar para os campos do Inspector; "Assign" faz o que a dica diz | Soltar imagem em Texture grava o caminho |
| 5 | Câmera e luz do `obj.create` nascem como no menu | Câmera sem posição em (0, 2,5, 7) |
| 6 | Duplo clique abre script no Coding | Abre o arquivo |

Precisam de plano próprio: prefabs (plano 05), seleção múltipla, mover arquivos, soltar na Scene e acesso às amostras.
