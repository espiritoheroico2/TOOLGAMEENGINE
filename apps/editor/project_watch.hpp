// Vigia da pasta do projeto: avisa quando um arquivo ou pasta foi criado, apagado ou renomeado (dentro ou fora do editor).
// Substitui as reconferencias "a cada 2 s" das listas de assets/cenas: elas varriam o disco na thread principal e davam um
// quadro de ~200 ms a cada 2 s (spikes.log: ui:InspPrepare). Agora as listas so se refazem quando assetsRevision() muda.
#pragma once
#include <filesystem>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace editor {

class ProjectWatch {
 public:
  ProjectWatch() = default;
  ProjectWatch(const ProjectWatch&) = delete;
  ProjectWatch& operator=(const ProjectWatch&) = delete;
  ~ProjectWatch() { close(); }

  // Nao bloqueia. true = a pasta mudou desde a ultima chamada (ou o projeto trocou). Chamar uma vez por quadro.
  bool poll(const std::filesystem::path& root) {
    if (root != root_) {
      close();
      root_ = root;
#ifdef _WIN32
      // So nomes (criar/apagar/renomear): conteudo gravado nao muda nenhuma lista, e gravar e frequente (salvar cena).
      std::error_code ec;
      if (!root.empty() && std::filesystem::is_directory(root, ec))
        h_ = FindFirstChangeNotificationW(root.wstring().c_str(), TRUE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME);
#endif
      return true;
    }
#ifdef _WIN32
    if (h_ == INVALID_HANDLE_VALUE || WaitForSingleObject(h_, 0) != WAIT_OBJECT_0) return false;
    FindNextChangeNotification(h_);   // rearma; varias mudancas no mesmo quadro viram um aviso so
    return true;
#else
    return false;   // shortcut: fora do Windows so o foco da janela reconfere (main.cpp); inotify/FSEvents se portar
#endif
  }

 private:
  void close() {
#ifdef _WIN32
    if (h_ != INVALID_HANDLE_VALUE) FindCloseChangeNotification(h_);
    h_ = INVALID_HANDLE_VALUE;
#endif
  }
  std::filesystem::path root_;
#ifdef _WIN32
  HANDLE h_ = INVALID_HANDLE_VALUE;
#endif
};

} // namespace editor
