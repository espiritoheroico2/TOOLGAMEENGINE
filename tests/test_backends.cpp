// So compilado com TOOL_WITH_SDL3 (preset "full"); a saida de som e sempre testada.
#include "test.hpp"

#ifdef TOOL_TEST_SDL3
#include "tool/platform/sdl_window.hpp"
#include <cstdlib>

TEST(sdl3_window_headless_creates_and_pumps) {
#ifdef _WIN32
  _putenv_s("SDL_VIDEODRIVER", "dummy");
#else
  setenv("SDL_VIDEODRIVER", "dummy", 1);
#endif
  tool::SdlWindow w({"teste", 320, 200, true, false});
  CHECK(w.ok());
  tool::RawInput in;
  CHECK(w.pump(in)); // sem evento de fechar
  tool::u32 a = 0, b = 0;
  w.size(a, b);
  CHECK(a == 320 && b == 200);
  CHECK(std::string(w.backendName()) == "sdl3");
}

// 061: criacao/destruicao RAII repetida de SdlWindow (inclusive tamanho minimo) sem vazamento nem crash.
TEST(sdl3_window_raii_repeated_and_min_size) {
#ifdef _WIN32
  _putenv_s("SDL_VIDEODRIVER", "dummy");
#else
  setenv("SDL_VIDEODRIVER", "dummy", 1);
#endif
  for (int i = 0; i < 4; ++i) {
    tool::SdlWindow w({"raii", 64, 64, true, false});
    CHECK(w.ok());
  }
  tool::SdlWindow tiny({"tiny", 1, 1, true, false});
  CHECK(tiny.ok());
  tool::RawInput in;
  CHECK(tiny.pump(in));
}
#endif

#include "tool/audio/audio.hpp"
#include <chrono>
#include <thread>

// Dispositivo de verdade, tocando silencio. Sem placa de som no CI fica Missing; o importante e nao travar nem quebrar.
TEST(audio_device_start_stop_does_not_crash) {
  using Out = tool::AudioSystem::Output;
  { tool::AudioSystem now; now.openDevice(); } // fecha enquanto ainda abre
  tool::AudioSystem a;
  const auto t0 = std::chrono::steady_clock::now();
  a.openDevice();
  a.openDevice(); // repetir nao faz nada
  CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(50)); // abrir nao segura o quadro do Play
  for (int i = 0; i < 1000 && a.output() == Out::Opening; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  CHECK(a.output() == Out::Ready || a.output() == Out::Missing);
  auto clip = std::make_shared<tool::AudioClip>();
  CHECK(pss::Sound::create(48000, 1, std::vector<float>(480, 0.f), clip->sound) == pss::Status::Ok);
  const tool::VoiceId v = a.play(clip);
  for (int i = 0; i < 1000 && a.playing(v); ++i) { a.update(); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
  CHECK(!a.playing(v)); // a thread de saida andou
}
