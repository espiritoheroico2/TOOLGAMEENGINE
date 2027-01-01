# 029: jogo exportado que roda em qualquer PC, certificado do usuário e Linux

31/12/2026. PLANO, complemento do 028 (processo 127). Nada implementado.

## Pedido do João (por voz)

"um campo para adicionar o certificado do usuário [...] Quando ele for exportar. [...] vai gerar o executável. Pronto, colocou num pendrive, levou, colocou em outro computador, executou, já era. [...] Exportou para Linux, ele vai gerar o app image ou executável que seja e vai rodar lá"

## 1. Windows: o que hoje quebraria o teste do pendrive

Conferido no `ToolEditor.exe` e nas DLLs de `Projeto Final` (tabela de importações):

| Item | Situação |
|---|---|
| Executável | não pede o redistribuível do Visual C++ (`CMakeLists.txt:8`, CRT estático). Bom |
| `spv_dxcompiler.dll` | **pede `MSVCP140.dll`, `VCRUNTIME140.dll` e `VCRUNTIME140_1.dll`.** Num Windows limpo ela não carrega, e o ray tracing por hardware no Vulkan não funciona |
| `dxcompiler.dll`, `dxil.dll` | só DLLs do próprio Windows |
| Caminhos do computador do João | o executável tem **124 textos** com `C:\Users\...` dentro. Vão para quem recebe o jogo |

Mudanças:
1. Trocar `spv_dxcompiler.dll` por uma ligada estaticamente, ou levar as 3 DLLs da Microsoft ao lado do jogo (a licença do redistribuível permite; conferir o texto antes). Escolha na implementação, com teste.
2. Tirar os caminhos: `/d1trimfile` (ou `/pathmap`) e `/PDBALTPATH:%_PDB%` no `tool_player`. Confirmar a opção na documentação antes de usar.
3. O jogo só lê a própria pasta e grava saves e configurações numa pasta do usuário: pendrive protegido contra escrita e `Arquivos de Programas` têm de funcionar.
4. Sem placa compatível com Vulkan ou D3D12: tenta as outras APIs e, se nenhuma abrir, mostra uma mensagem clara.
5. Entrega: pasta e, por opção, um `.zip` dela.

Testes que falham hoje: importações do pacote só com DLLs do Windows ou presentes na pasta; nenhum `C:\Users\` nos binários; jogo copiado para outra pasta, com caminho com espaço e acento, sem o projeto de origem, joga N quadros e sai com 0; pasta só de leitura.
**Prova final:** um PC sem Visual Studio e sem a engine. Neste computador isso não se prova por completo.

## 2. Certificado do usuário

Campo opcional na janela Export game, vazio por padrão. Vazio = exporta sem assinar, com um aviso curto de que o Windows pode mostrar o SmartScreen.

- Escolhas: arquivo `.pfx`, ou certificado instalado no Windows (escolhido pela impressão digital; é o caso de token e de serviço em nuvem).
- A senha é pedida na hora de exportar e fica só na memória: nunca em `project.json`, log, linha de comando ou no pacote. O caminho do `.pfx` fica na configuração local, não no projeto.
- Assina o executável e as DLLs do jogo com carimbo de tempo, **por último**, depois do ícone e da versão. Falha: TOOL-E3xx e exportação marcada como não assinada, nunca "assinada" em silêncio.
- O certificado do João assina a engine e os jogos dele. Ele nunca vai dentro da engine: cada pessoa usa o seu.
- Android usa a mesma tela, com a chave (`.keystore`) do usuário. `build_apk.py` já recebe a senha por variável de ambiente.
- Custo e disponibilidade: o Artifact Signing da Microsoft custa a partir de US$ 9,99 por mês, mas o certificado público só aceita organizações dos EUA, Canadá, União Europeia e Reino Unido e pessoas dos EUA e Canadá (conferido em 31/12/2026). **O Brasil não aparece na lista**; aqui o caminho é um certificado comprado de uma autoridade certificadora.

## 3. Linux

- Formato: **AppImage** (um arquivo, dois cliques) e, por opção, a pasta com o executável. Compilar na distribuição mais antiga que se quer atender; não levar glibc nem os drivers OpenGL e Vulkan.
- O que falta: `platformAvailable()` (`project_settings.hpp`) só libera a plataforma em que o editor foi compilado. É preciso um `GamePlayer` de Linux pronto, guardado junto da engine, e compilar os scripts do jogo para Linux a partir do Windows.
- A engine já rodou em Linux: o CHANGELOG registra um executável Release de 24,2 MB (linha 1078) e a exportação Linux x64 na 0.7.13 (linha 1198). Hoje este PC não tem WSL e a CI só roda verificações em Linux, então **não se sabe se o código atual ainda compila lá**.
- Caminho recomendado: WSL com Ubuntu 22.04 neste PC, para compilar o `GamePlayer`, os scripts e testar o AppImage. Alternativa: compilar na CI do GitHub, mais lenta para corrigir erros.

## 4. Ordem

1. Etapas 1 a 7 do 028 (executável do jogo no Windows).
2. Seção 1 deste plano, junto da etapa 7 do 028.
3. Seção 2.
4. Seção 3, com o `tool_player` já separado: portar só o jogo é bem menor do que portar o editor.
