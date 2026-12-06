// ToolEngine Editor - carrega imagens do projeto (PNG, JPG, BMP, TGA) como textura RGBA8 (ver texture.hpp).
// Implementado em image_io.cpp (stb_image, dominio publico): so esse arquivo define a implementacao.
// Entrada nao confiavel: limita o tamanho do arquivo e as dimensoes.
#pragma once
#include "tool/render/texture.hpp"

#include <string>

namespace editor {
bool loadImageFile(const std::string& path, tool::Texture& out, std::string* err);

// Carrega a textura de um material: prefere o "<imagem>.ntbc" irmao quando ele existe e e mais novo que a imagem
// (ver ntbc_import.hpp); se o irmao nao decodificar, cai na imagem original. Mesmos limites e erros de loadImageFile.
bool loadTextureFile(const std::string& path, tool::Texture& out, std::string* err);

// Grava um PNG RGBA de 8 bits, todo transparente (alfa 0), com w x h pixels (1 a 8192 por lado). Sem dependencias: o
// deflate usa blocos armazenados (sem compressao), o que e simples e basta para uma imagem vazia.
bool writeTransparentPng(const std::string& path, int w, int h, std::string* err);
}
