#pragma once
// FFT real, potencia de dois. Usada pela analise e pela IMDCT do Vorbis.
#include <cstddef>
#include <cstdint>
#include <vector>

namespace pss {

struct Complex {
    float re = 0, im = 0;
};

// FFT complexa no lugar. O construtor aloca; as transformadas, nao.
class ComplexFft {
public:
    explicit ComplexFft(std::size_t n); // potencia de dois, de 1 a 2^20
    std::size_t size() const noexcept { return n_; }
    void forward(Complex* x) const noexcept; // e^{-i}, sem escala

private:
    std::size_t n_;
    std::vector<Complex> tw_;
    std::vector<std::uint32_t> swap_;
};

class RealFft {
public:
    explicit RealFft(std::size_t n); // potencia de dois, de 4 a 2^20
    std::size_t size() const noexcept { return n_; }
    std::size_t bins() const noexcept { return n_ / 2 + 1; }
    void forward(const float* in, Complex* outBins) const noexcept;
    // Desfaz forward(), ja com a escala 1/n. Estraga `bins`.
    void inverse(Complex* bins, float* out) const noexcept;

private:
    std::size_t n_;
    ComplexFft half_;
    std::vector<Complex> tw_;
};

} // namespace pss
