// ToolEngine Editor - servidor local do canal externo do Console (pipe nomeado do Windows).
//
// Por que pipe nomeado e nao TCP: o pipe aceita DACL por usuario (so o dono do processo abre) e PIPE_REJECT_REMOTE_CLIENTS
// (nunca atende a rede); TCP em 127.0.0.1 deixaria qualquer processo do PC, de qualquer usuario, bater na porta.
//
// Thread de I/O propria (I/O overlapped com evento de parada: fechar o editor ou desligar o servidor nunca trava).
// Um cliente por vez, pedidos sequenciais (so le o proximo depois de responder o atual), leitura ociosa de 60 s
// desconecta. A thread NUNCA toca no Editor: os pedidos entram em `drain()` e o loop principal os executa; as
// respostas voltam por `respond()`. A auditoria tambem sai por `drain()` (so a thread principal escreve o arquivo).
// O protocolo (JSON, token, limites) fica em console_proto.hpp, que tem teste de unidade.
#pragma once

#include "console_cmd.hpp"
#include "console_proto.hpp"

#include <atomic>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <sddl.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "advapi32.lib")
#endif

namespace editor::console_server {

// Evento da thread de I/O para a thread principal.
struct Event {
  enum Kind { Request, Disconnect, Audit } kind = Audit;
  std::uint64_t conn = 0;
  std::int64_t id = 0;
  std::string cmd;          // Request: comando; Audit: comando (ou descricao) auditado
  std::string tool;         // Request: ferramenta MCP estruturada (alternativa a cmd)
  std::string argsJson;     // Request: objeto JSON bruto de "args"
  std::string code;         // Audit: code da recusa
  bool denied = false;      // Audit: conta no agregador de recusas repetidas
};

// 32 bytes aleatorios do sistema em hex (64 caracteres). Vazio se o sistema falhar.
inline std::string makeToken() {
#if defined(_WIN32)
  unsigned char buf[32];
  if (BCryptGenRandom(nullptr, buf, sizeof buf, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return {};
  static const char kHex[] = "0123456789abcdef";
  std::string out;
  for (unsigned char b : buf) { out.push_back(kHex[b >> 4]); out.push_back(kHex[b & 15]); }
  return out;
#else
  return {};
#endif
}

// %LOCALAPPDATA%\ToolEngine\console (fora do projeto, nunca no Git).
inline std::filesystem::path defaultSessionDir() {
  const char* base = std::getenv("LOCALAPPDATA");
  std::filesystem::path p = (base && *base) ? std::filesystem::path(base) : std::filesystem::temp_directory_path();
  return p / "ToolEngine" / "console";
}

#if defined(_WIN32)

class ConsoleServer {
 public:
  ~ConsoleServer() { stop(); }

  bool running() const { return running_.load(); }
  const std::string& pipeName() const { return pipeUtf8_; }
  const std::string& token() const { return token_; }
  const std::filesystem::path& sessionFile() const { return sessionFile_; }

  // Cria o pipe, grava a sessao e liga a thread. err recebe o motivo em caso de falha.
  bool start(const std::filesystem::path& sessionDir, const std::string& project, std::string& err) {
    if (running_.load()) return true;
    token_ = makeToken();
    if (token_.empty()) { err = "BCryptGenRandom falhou"; return false; }
    const unsigned long pid = GetCurrentProcessId();
    pipeUtf8_ = "\\\\.\\pipe\\toolengine-" + std::to_string(pid);
    pipeW_ = std::wstring(L"\\\\.\\pipe\\toolengine-") + std::to_wstring(pid);
    if (!buildSecurity(err)) return false;
    stopEv_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    respEv_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    readyEv_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    stopFlag_.store(false);
    ready_ = false;
    // Primeira instancia criada ja aqui (FIRST_PIPE_INSTANCE): se outro processo tem o nome, falha antes de gravar a sessao.
    firstPipe_ = createInstance(true);
    if (firstPipe_ == INVALID_HANDLE_VALUE) {
      err = "CreateNamedPipe falhou (erro " + std::to_string(GetLastError()) + ")";
      closeHandles();
      return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(sessionDir, ec);
    sessionFile_ = sessionDir / ("session-" + std::to_string(pid) + ".json");
    {
      std::ofstream f(sessionFile_, std::ios::binary | std::ios::trunc);
      f << "{\"pid\":" << pid << ",\"pipe\":\"" << console_cmd::jsonEscape(pipeUtf8_) << "\",\"token\":\"" << token_
        << "\",\"project\":\"" << console_cmd::jsonEscape(project) << "\"}\n";
      if (!f) { err = "nao consegui gravar " + sessionFile_.string(); CloseHandle(firstPipe_); firstPipe_ = INVALID_HANDLE_VALUE; closeHandles(); return false; }
    }
    running_.store(true);
    thread_ = std::thread([this] { loop(); });
    return true;
  }

  void stop() {
    if (!running_.exchange(false)) return;
    stopFlag_.store(true);
    SetEvent(stopEv_);
    if (thread_.joinable()) thread_.join();
    {
      std::lock_guard<std::mutex> lk(mu_);
      inbox_.clear();
      outbox_.clear();
    }
    std::error_code ec;
    std::filesystem::remove(sessionFile_, ec);
    closeHandles();
  }

  // Thread principal: eventos acumulados desde a ultima chamada.
  std::vector<Event> drain() {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<Event> out(std::make_move_iterator(inbox_.begin()), std::make_move_iterator(inbox_.end()));
    inbox_.clear();
    return out;
  }

  // Thread principal: resposta (sem '\n') para a conexao `conn`. Se ela ja foi embora, a thread de I/O descarta.
  void respond(std::uint64_t conn, std::string line) {
    if (!running_.load()) return;   // servidor parado: evita enfileirar resposta velha ou sinalizar evento fechado
    {
      std::lock_guard<std::mutex> lk(mu_);
      outbox_.emplace_back(conn, std::move(line));
    }
    if (respEv_) SetEvent(respEv_);
  }

 private:
  void push(Event e) {
    std::lock_guard<std::mutex> lk(mu_);
    inbox_.push_back(std::move(e));
  }

  void closeHandles() {
    for (HANDLE* h : {&stopEv_, &respEv_, &readyEv_}) {
      if (*h) { CloseHandle(*h); *h = nullptr; }
    }
    if (sd_) { LocalFree(sd_); sd_ = nullptr; }
  }

  // DACL: so o usuario dono deste processo (SID do token) tem acesso ao pipe.
  bool buildSecurity(std::string& err) {
    HANDLE tok = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) { err = "OpenProcessToken falhou"; return false; }
    DWORD need = 0;
    GetTokenInformation(tok, TokenUser, nullptr, 0, &need);
    std::vector<unsigned char> buf(need ? need : 1);
    wchar_t* sidStr = nullptr;
    const bool ok = GetTokenInformation(tok, TokenUser, buf.data(), need, &need) &&
                    ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buf.data())->User.Sid, &sidStr);
    CloseHandle(tok);
    if (!ok) { err = "nao consegui o SID do usuario"; return false; }
    const std::wstring sddl = std::wstring(L"D:(A;;GA;;;") + sidStr + L")";
    LocalFree(sidStr);
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &sd_, nullptr)) {
      err = "SDDL falhou";
      return false;
    }
    sa_.nLength = sizeof sa_;
    sa_.lpSecurityDescriptor = sd_;
    sa_.bInheritHandle = FALSE;
    return true;
  }

  HANDLE createInstance(bool first) {
    DWORD open = PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED;
    if (first) open |= FILE_FLAG_FIRST_PIPE_INSTANCE;
    return CreateNamedPipeW(pipeW_.c_str(), open, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                            1, 65536, 65536, 0, &sa_);
  }

  void loop() {
    HANDLE connEv = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE pipe = firstPipe_;
    firstPipe_ = INVALID_HANDLE_VALUE;
    while (!stopFlag_.load()) {
      if (pipe == INVALID_HANDLE_VALUE) {
        pipe = createInstance(false);
        if (pipe == INVALID_HANDLE_VALUE) {
          if (WaitForSingleObject(stopEv_, 200) == WAIT_OBJECT_0) break;
          continue;
        }
      }
      OVERLAPPED ov{};
      ov.hEvent = connEv;
      ResetEvent(connEv);
      bool connected = false;
      if (ConnectNamedPipe(pipe, &ov)) connected = true;
      else {
        const DWORD e = GetLastError();
        if (e == ERROR_PIPE_CONNECTED) connected = true;
        else if (e == ERROR_IO_PENDING) {
          HANDLE hs[2] = {stopEv_, connEv};
          const DWORD w = WaitForMultipleObjects(2, hs, FALSE, INFINITE);
          if (w == WAIT_OBJECT_0) { CancelIoEx(pipe, &ov); DWORD n; GetOverlappedResult(pipe, &ov, &n, TRUE); break; }
          connected = true;
        }
      }
      if (connected && !stopFlag_.load()) serve(pipe);
      DisconnectNamedPipe(pipe);
      CloseHandle(pipe);
      pipe = INVALID_HANDLE_VALUE;
    }
    if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe);
    CloseHandle(connEv);
  }

  // Escreve uma linha (+ '\n') esperando o fim ou a parada. false se o cliente caiu.
  bool writeLine(HANDLE pipe, const std::string& line) {
    std::string data = line;
    data.push_back('\n');
    HANDLE wev = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    OVERLAPPED ov{};
    ov.hEvent = wev;
    bool ok = true;
    DWORD n = 0;
    if (!WriteFile(pipe, data.data(), static_cast<DWORD>(data.size()), nullptr, &ov)) {
      if (GetLastError() != ERROR_IO_PENDING) ok = false;
      else {
        HANDLE hs[2] = {stopEv_, wev};
        const DWORD w = WaitForMultipleObjects(2, hs, FALSE, 5000);
        if (w != WAIT_OBJECT_0 + 1) { CancelIoEx(pipe, &ov); GetOverlappedResult(pipe, &ov, &n, TRUE); ok = false; }
        else ok = GetOverlappedResult(pipe, &ov, &n, FALSE) != 0;
      }
    }
    CloseHandle(wev);
    return ok;
  }

  void serve(HANDLE pipe) {
    const std::uint64_t conn = ++nextConn_;
    console_proto::Session sess(token_);
    std::string buf;
    bool awaiting = false;
    bool readPending = false;
    bool alive = true;
    bool authed = false;
    DWORD idleStart = GetTickCount();
    char rbuf[4096];
    HANDLE readEv = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    OVERLAPPED rov{};
    rov.hEvent = readEv;

    // Processa linhas completas do buffer enquanto nao houver pedido em andamento.
    auto processBuffer = [&]() {
      while (alive && !awaiting) {
        std::size_t nl = buf.find('\n');
        std::string line;
        if (nl == std::string::npos) {
          // A ponte MCP envia o token na propria linha do pedido; antes de autenticar aceitamos ate kMaxFrameBytes
          // e Session::onLine derruba a conexao caso o token seja invalido acima de kMaxCmdBytes.
          const std::size_t limit = authed ? console_proto::kMaxFrameBytes : console_proto::kMaxFrameBytes;
          if (buf.size() <= limit) return;
          line = std::move(buf);   // sem '\n' e ja acima do limite: linha longa
          buf.clear();
        } else {
          line = buf.substr(0, nl);
          buf.erase(0, nl + 1);
          if (!line.empty() && line.back() == '\r') line.pop_back();
        }
        if (line.empty()) continue;
        const console_proto::Decision d = sess.onLine(line);
        if (d.kind != console_proto::Decision::Enqueue) {
          Event a;
          a.kind = Event::Audit;
          a.conn = conn;
          a.cmd = line.size() > 200 ? line.substr(0, 200) + "..." : line;
          a.code = d.auditCode;
          a.denied = d.countAsDenied;
          push(std::move(a));
          if (!writeLine(pipe, d.reply)) { alive = false; return; }
          if (d.kind == console_proto::Decision::ReplyAndClose) { alive = false; return; }
          continue;
        }
        authed = true;
        Event r;
        r.kind = Event::Request;
        r.conn = conn;
        r.id = d.id.value_or(0);
        r.cmd = d.cmd;
        r.tool = d.tool;
        r.argsJson = d.argsJson;
        push(std::move(r));
        awaiting = true;
      }
    };

    while (alive && !stopFlag_.load()) {
      if (!readPending) {
        ResetEvent(readEv);
        DWORD n = 0;
        if (ReadFile(pipe, rbuf, sizeof rbuf, &n, &rov)) {
          buf.append(rbuf, n);
          idleStart = GetTickCount();
          processBuffer();
          continue;
        }
        if (GetLastError() != ERROR_IO_PENDING) break;   // cliente saiu
        readPending = true;
      }
      DWORD timeout = INFINITE;
      if (!awaiting) {
        const DWORD idle = GetTickCount() - idleStart;
        if (idle >= 60000) break;   // leitura ociosa de 60 s: desconecta
        timeout = 60000 - idle;
      }
      HANDLE hs[3] = {stopEv_, readEv, respEv_};
      const DWORD w = WaitForMultipleObjects(3, hs, FALSE, timeout);
      if (w == WAIT_OBJECT_0) break;
      if (w == WAIT_TIMEOUT) break;
      if (w == WAIT_OBJECT_0 + 1) {
        DWORD n = 0;
        if (!GetOverlappedResult(pipe, &rov, &n, FALSE)) { readPending = false; break; }
        readPending = false;
        buf.append(rbuf, n);
        idleStart = GetTickCount();
        processBuffer();
      } else if (w == WAIT_OBJECT_0 + 2) {
        std::vector<std::string> mine;
        {
          std::lock_guard<std::mutex> lk(mu_);
          for (auto it = outbox_.begin(); it != outbox_.end();) {
            if (it->first == conn) { mine.push_back(std::move(it->second)); it = outbox_.erase(it); }
            else if (it->first < conn) it = outbox_.erase(it);   // resposta de conexao antiga: descartada, nunca entregue a outro
            else ++it;
          }
          if (outbox_.empty()) ResetEvent(respEv_);
        }
        for (const std::string& line : mine) {
          if (!writeLine(pipe, line)) { alive = false; break; }
          awaiting = false;
          idleStart = GetTickCount();
        }
        if (alive) processBuffer();
      }
    }
    if (readPending) { CancelIoEx(pipe, &rov); DWORD n; GetOverlappedResult(pipe, &rov, &n, TRUE); }
    CloseHandle(readEv);
    Event dc;
    dc.kind = Event::Disconnect;
    dc.conn = conn;
    push(std::move(dc));
  }

  std::atomic<bool> running_{false};
  std::atomic<bool> stopFlag_{false};
  bool ready_ = false;
  std::thread thread_;
  std::mutex mu_;
  std::deque<Event> inbox_;
  std::deque<std::pair<std::uint64_t, std::string>> outbox_;
  std::uint64_t nextConn_ = 0;
  std::string token_;
  std::string pipeUtf8_;
  std::wstring pipeW_;
  std::filesystem::path sessionFile_;
  HANDLE stopEv_ = nullptr, respEv_ = nullptr, readyEv_ = nullptr;
  HANDLE firstPipe_ = INVALID_HANDLE_VALUE;
  PSECURITY_DESCRIPTOR sd_ = nullptr;
  SECURITY_ATTRIBUTES sa_{};
};

#else

class ConsoleServer {
 public:
  bool running() const { return false; }
  bool start(const std::filesystem::path&, const std::string&, std::string& err) { err = "canal externo so existe no Windows"; return false; }
  void stop() {}
  std::vector<Event> drain() { return {}; }
  void respond(std::uint64_t, std::string) {}
  const std::string& pipeName() const { return empty_; }
  const std::string& token() const { return empty_; }
 private:
  std::string empty_;
};

#endif

}  // namespace editor::console_server
