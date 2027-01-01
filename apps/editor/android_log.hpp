#pragma once
// No Android, stdout e stderr vao para o nada. Este desvio leva os dois para o logcat (etiqueta "ToolEngine"), inclusive o que
// bibliotecas de terceiros imprimem. Chamar uma vez, no comeco do main.
#if defined(__ANDROID__)
#include <android/log.h>
#include <unistd.h>

#include <cstdio>
#include <string>
#include <string_view>
#include <thread>

namespace editor {

// Linha com cara de erro sobe de nivel, para `adb logcat *:E` achar.
inline int androidLogPriority(std::string_view line) {
  if (line.find("[ERROR]") != std::string_view::npos || line.find("TOOL-E") != std::string_view::npos) return ANDROID_LOG_ERROR;
  if (line.find("[WARN") != std::string_view::npos || line.find("TOOL-W") != std::string_view::npos) return ANDROID_LOG_WARN;
  return ANDROID_LOG_INFO;
}

inline void sendStdioToLogcat() {
  int ends[2];
  if (pipe(ends) != 0) { __android_log_write(ANDROID_LOG_ERROR, "ToolEngine", "pipe falhou: sem log da engine"); return; }
  setvbuf(stdout, nullptr, _IOLBF, 0);
  setvbuf(stderr, nullptr, _IOLBF, 0);
  dup2(ends[1], STDOUT_FILENO);
  dup2(ends[1], STDERR_FILENO);
  close(ends[1]);
  std::thread([fd = ends[0]] {   // vive ate o processo acabar: a leitura so termina com ele
    std::string line;
    char buf[512];
    for (ssize_t n; (n = read(fd, buf, sizeof buf)) > 0;)
      for (ssize_t i = 0; i < n; ++i) {
        if (buf[i] != '\n' && line.size() < 3500) { line += buf[i]; continue; }   // o logcat corta perto de 4 KB
        if (!line.empty()) __android_log_write(androidLogPriority(line), "ToolEngine", line.c_str());
        line.clear();
        if (buf[i] != '\n') line += buf[i];
      }
  }).detach();
}

}  // namespace editor
#endif
