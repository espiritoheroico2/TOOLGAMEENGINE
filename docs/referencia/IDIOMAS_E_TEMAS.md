# Editor: idiomas e temas

Conferido no codigo em 22/12/2026. A interface e 100% SpriteUI.

## Onde configurar
Janela **Settings**: a aparencia fica em **Interface** e os idiomas em **Language**.

### Aparencia (Settings > Interface)
- Paletas prontas: Dark blue, Graphite, Light e Night, mais **Custom** (`apps/editor/sui_palette.hpp`).
- Em Custom ha 5 cores-base (fundo, superficie, texto, destaque, borda) e 8 cores avancadas.
- Raio dos botoes e das janelas, tamanho do texto da interface e escala da interface (70% a 200%).
- Arquivos JSON em `assets/themes/` aparecem em "User themes". A escolha atual e gravada em `editor_theme.json`.

### Idioma (Settings > Language)
- Pacotes sao JSON em `assets/lang/` (`pt-BR.json`, `es.json`, `en.json`). Formato:
  `{"code":"pt-BR","name":"Portugues (Brasil)","strings":{"Hierarchy":"Hierarquia", ...}}`
- A chave e o proprio texto em **ingles** (`T("Hierarchy")`); sem traducao, aparece o ingles. O ingles e o idioma padrao.
- "Export template" grava `assets/lang/modelo.json` com as frases que a interface ja usou; traduza, troque `code` e `name` e salve na pasta; "Reload packs" aplica sem reiniciar.
- Fonte: `assets/fonts/Xmind-Regular.ttf`. Nao ha escolha de fonte por pacote.

## Linha de comando
`ToolEditor --lang pt-BR --theme Dark --tab 1 --api vulkan`

`--theme` aceita os nomes internos de `apps/editor/theme.hpp` (Dark, Light, Midnight, Forest, Ember, High contrast) ou o nome de um arquivo de tema. `--api` aceita `vulkan`, `opengl`, `d3d12` e `d3d11`.

## Testes
O teste `ui_editor` (`apps/editor/ui_test.cpp`) e testes de tema e interface em `apps/editor/tests/`.
