# Flow 007 — O fluxo de trabalho do Sprite Editor e do Mesh Editor

Aberto em 24/12/2026. Commit-base `be4d833` mais as mudanças locais, sem commit.

## 1. Pedido do João

"o flow precisa dar uma olhada no sprite editor e no mesh editor, se o fluxo de trabalho está bom."

"quero poder visualizar melhor as divisões de um sprite sheet recortado para uma animação."

## 2. O que analisar

1. **Sprite Editor:** da imagem importada até o personagem animado na cena. Recortar, nomear, criar várias animações na mesma folha, ordenar quadros, ver a prévia, definir pivô e colisão, aplicar ao objeto. Conte passos e armadilhas.
2. **Divisões da folha:** o que se vê hoje (linhas, números, seleção, quais quadros pertencem a qual animação) e o que falta para enxergar bem em folha clara, escura, grande ou com zoom.
3. **Mesh Editor:** da forma simples até o modelo salvo e usado na cena. Seleção, ferramentas, desfazer, salvar, voltar para a cena.
4. **Coerência:** atalhos, nomes, botões de salvar e aplicar, e desfazer são iguais nas duas janelas e no resto do editor?
5. **Ajuda:** as dicas e guias dizem o que o editor faz de verdade?

## 3. Arquivos de partida

`apps/editor/sprite_editor_panel.hpp`, `editor_view_sprite.cpp`, `sprite_anim.hpp`, `sprite_slicing.hpp`, `sprite_paint*.hpp`, `assets_sprite_panel.hpp`; `mesh_editor_panel.hpp`, `mesh_edit.hpp`, `mesh_edit_session.hpp`; `help/`; `docs/planos/05`, `docs/planos/09`, `docs/processos/001` e `002` (não repita o que o Juiz já apontou).

## 4. Fase 1: só leitura

Não edite nem crie arquivo no repositório. Entregue no texto da resposta: tabela "quero × passos hoje × passos propostos × problema"; defeitos com arquivo e linha, separados de gosto; o desenho em texto de como as divisões deveriam aparecer; e as melhorias em ordem de ganho por esforço.

## 5. Aceite

Nenhum `.sprite.json` nem malha salva hoje deixa de abrir.

## Parecer (24/12/2026) e conferência

O Sprite Editor tem as peças, mas perde trabalho e não mostra os recortes. O Mesh Editor tem o fluxo básico completo. Conferido no código por quem coordena; nada foi reproduzido na tela ainda.

| Achado do Flow | Conferência | Destino |
|---|---|---|
| Só ações de clipe e ponto gravam o `.sprite.json` | Confere: `saveSpriteAsset` tem dois chamadores | Plano 21, E5; BUG-322 |
| Arquivo ilegível é ignorado e depois substituído | Confere | Plano 21, E5; BUG-323 |
| Ctrl+Z e Ctrl+S agem na janela e na cena | Confere em `main.cpp`: o atalho global não olha quem tomou a tecla | Plano 21, E5; BUG-324 |
| Mudar a grade apaga nomes, pivôs e colisores; reduzir a imagem não ajusta recortes; Alfa não vira quadro | Grade e Alfa conferem; reduzir, só pelo relato | Plano 21, E5; BUG-325 |
| O "?" das duas janelas não faz nada | Confere: o pedido é criado e ninguém lê | Plano 21, E5; BUG-326 |
| Colisor e pivô por quadro não chegam ao jogo | Confere: não há leitor fora do editor | Plano 21, E6, como opção |
| A grade vem do objeto, não dos recortes | Aceito | Plano 21, E8 |
| "Save" e "Export" querem dizer coisas diferentes em cada janela | Aceito: "Salvar imagem", "Salvar cena", "Exportar OBJ" | Plano 21, E5 |
