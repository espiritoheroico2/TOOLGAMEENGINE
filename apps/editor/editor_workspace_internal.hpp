#pragma once

// Usado so entre os .cpp dos paineis de workspace (nao incluir fora deles).

#include "editor_workspace_panels.hpp"

// Lista (caminhos relativos ao projeto) os assets de um tipo, para os menus de escolha do Inspector.
// UMA varredura recursiva serve todos os tipos, e so roda quando a pasta de Assets ou ed_::assetsRevision() muda
// (ProjectWatch em main.cpp sobe a revisao quando um arquivo e criado/apagado/renomeado). Sem relogio: a reconferencia
// "a cada 2 s" varria o disco uma vez por tipo dentro do Inspector e dava um quadro de ~200 ms a cada 2 s.
std::vector<std::string> assetsOfKind(const Editor& ed, ed_::AssetKind kind);

// Lista (sem extensao) os materiais de <projeto>/Materials em cache.
// A varredura do disco so roda quando o projeto, assetsRevision() (vigia de arquivos) ou materials.serial() mudam.
std::vector<std::string> cachedMaterialNames(const Editor& ed);

// Lista (caminhos relativos ao projeto) os grafos Shader Nodes em Assets/ e Materials/.
std::vector<std::string> shaderGraphAssets(const Editor& ed);

// Mantem a selecao de elemento de UI coerente: o canvas precisa estar vivo, ser o objeto selecionado e ter o indice.
// Selecionar outro objeto (em qualquer janela), apagar o canvas ou desfazer limpa a selecao do elemento.
void syncUiElemSelection(Editor& ed);
