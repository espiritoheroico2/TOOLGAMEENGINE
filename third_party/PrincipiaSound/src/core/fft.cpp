#include "pss/core/fft.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

namespace pss {
namespace {
inline Complex mul(Complex a, Complex b) noexcept { return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
std::size_t validSize(std::size_t n, std::size_t lo) { return std::bit_ceil(std::clamp<std::size_t>(n, lo, std::size_t(1) << 20)); }
} // namespace

ComplexFft::ComplexFft(std::size_t n) : n_(validSize(n, 1)), tw_(n_ / 2) {
    for (std::size_t k = 0; k < tw_.size(); ++k) {
        const double a = -2.0 * std::numbers::pi * double(k) / double(n_);
        tw_[k] = {float(std::cos(a)), float(std::sin(a))};
    }
    const int bits = std::countr_zero(n_);
    for (std::uint32_t i = 0; i < n_; ++i) { // so os pares que trocam de lugar
        std::uint32_t r = 0;
        for (int b = 0; b < bits; ++b) r |= ((i >> b) & 1u) << (bits - 1 - b);
        if (i < r) {
            swap_.push_back(i);
            swap_.push_back(r);
        }
    }
}

void ComplexFft::forward(Complex* x) const noexcept {
    for (std::size_t i = 0; i < swap_.size(); i += 2) std::swap(x[swap_[i]], x[swap_[i + 1]]);
    for (std::size_t half = 1; half < n_; half *= 2) {
        const std::size_t stride = n_ / (2 * half);
        for (std::size_t base = 0; base < n_; base += 2 * half) {
            Complex *a = x + base, *b = a + half;
            for (std::size_t k = 0; k < half; ++k) {
                const Complex t = mul(b[k], tw_[k * stride]);
                b[k] = {a[k].re - t.re, a[k].im - t.im};
                a[k] = {a[k].re + t.re, a[k].im + t.im};
            }
        }
    }
}

RealFft::RealFft(std::size_t n) : n_(validSize(n, 4)), half_(n_ / 2), tw_(n_ / 4 + 1) {
    for (std::size_t k = 0; k < tw_.size(); ++k) {
        const double a = -2.0 * std::numbers::pi * double(k) / double(n_);
        tw_[k] = {float(std::cos(a)), float(std::sin(a))};
    }
}

void RealFft::forward(const float* in, Complex* X) const noexcept {
    // Pares e impares viram uma FFT complexa de metade do tamanho.
    const std::size_t h = n_ / 2;
    for (std::size_t i = 0; i < h; ++i) X[i] = {in[2 * i], in[2 * i + 1]};
    half_.forward(X);
    const Complex z0 = X[0];
    X[0] = {z0.re + z0.im, 0.0f};
    X[h] = {z0.re - z0.im, 0.0f};
    for (std::size_t k = 1; k <= h / 2; ++k) {
        const Complex a = X[k], b = X[h - k];
        const Complex e{0.5f * (a.re + b.re), 0.5f * (a.im - b.im)}, o{0.5f * (a.im + b.im), 0.5f * (b.re - a.re)};
        const Complex t = mul(o, tw_[k]);
        X[k] = {e.re + t.re, e.im + t.im};
        X[h - k] = {e.re - t.re, t.im - e.im};
    }
}

void RealFft::inverse(Complex* X, float* out) const noexcept {
    const std::size_t h = n_ / 2;
    const Complex z0{0.5f * (X[0].re + X[h].re), 0.5f * (X[0].re - X[h].re)};
    for (std::size_t k = 1; k <= h / 2; ++k) {
        const Complex a = X[k], b = X[h - k];
        const Complex e{0.5f * (a.re + b.re), 0.5f * (a.im - b.im)}, d{0.5f * (a.re - b.re), 0.5f * (a.im + b.im)};
        const Complex o = mul(d, {tw_[k].re, -tw_[k].im});
        X[k] = {e.re - o.im, e.im + o.re};
        X[h - k] = {e.re + o.im, o.re - e.im};
    }
    X[0] = z0;
    // Inversa pela direta: conjuga na entrada e na saida.
    for (std::size_t i = 0; i < h; ++i) X[i].im = -X[i].im;
    half_.forward(X);
    const float s = 1.0f / float(h);
    for (std::size_t i = 0; i < h; ++i) {
        out[2 * i] = X[i].re * s;
        out[2 * i + 1] = -X[i].im * s;
    }
}

} // namespace pss
