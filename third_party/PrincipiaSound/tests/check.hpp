#pragma once
// O minimo para testar sem dependencia externa: CHECK conta falhas e segue; o main devolve report().
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <numbers>
#include <vector>

namespace t {

inline int failures = 0, checks = 0;

inline bool check(bool ok, const char* expr, const char* file, int line) {
    ++checks;
    if (!ok) {
        ++failures;
        std::printf("FALHOU %s:%d: %s\n", file, line, expr);
    }
    return ok;
}
// Funcao com predicado: cada argumento da macro e avaliado uma vez so.
template <class Pred>
void checkCmp(Pred ok, double a, double b, const char* expr, const char* file, int line) {
    if (!check(ok(a, b), expr, file, line)) std::printf("       valores: %.9g e %.9g\n", a, b);
}
inline int report(const char* name) {
    std::printf("%s: %d verificacoes, %d falhas\n", name, checks, failures);
    return failures ? 1 : 0;
}

// Gerador deterministico: a falha se repete igual.
struct Rng {
    std::uint32_t s;
    std::uint32_t next() {
        s ^= s << 13;
        s ^= s >> 17;
        return s ^= s << 5;
    }
    std::uint32_t below(std::uint32_t n) { return next() % n; }
    float unit() { return float(std::int32_t(next())) / 2147483648.0f; } // [-1, 1)
};

inline std::vector<float> sine(double hz, double rate, std::size_t n, double amp = 0.5) {
    std::vector<float> v(n);
    for (std::size_t i = 0; i < n; ++i) v[i] = float(amp * std::sin(2.0 * std::numbers::pi * hz * double(i) / rate));
    return v;
}

struct Fit {
    double amp = 0, snrDb = 0;
};
// Ajusta seno + cosseno na frequencia dada; o que sobra e erro.
inline Fit fitSine(const float* x, std::size_t n, double hz, double rate) {
    double ss = 0, cc = 0, sc = 0, xs = 0, xc = 0, xx = 0;
    const double w = 2.0 * std::numbers::pi * hz / rate;
    for (std::size_t i = 0; i < n; ++i) {
        const double s = std::sin(w * double(i)), c = std::cos(w * double(i));
        ss += s * s; cc += c * c; sc += s * c;
        xs += x[i] * s; xc += x[i] * c; xx += double(x[i]) * x[i];
    }
    const double det = ss * cc - sc * sc, a = (xs * cc - xc * sc) / det, b = (xc * ss - xs * sc) / det;
    const double good = a * xs + b * xc;
    return {std::sqrt(a * a + b * b), 10.0 * std::log10(std::max(good, 1e-30) / std::max(xx - good, 1e-30))};
}

// Frequencia media pelos cruzamentos de zero para cima, com interpolacao.
inline double crossingHz(const float* x, std::size_t n, double rate) {
    double first = -1, last = -1;
    int count = 0;
    for (std::size_t i = 1; i < n; ++i)
        if (x[i - 1] < 0 && x[i] >= 0) {
            last = double(i - 1) + double(-x[i - 1]) / double(x[i] - x[i - 1]);
            if (first < 0) first = last;
            ++count;
        }
    return count > 1 ? (count - 1) * rate / (last - first) : 0.0;
}

} // namespace t

#define CHECK(c) t::check(bool(c), #c, __FILE__, __LINE__)
#define CHECK_LE(a, b) t::checkCmp([](double x, double y) { return x <= y; }, double(a), double(b), #a " <= " #b, __FILE__, __LINE__)
#define CHECK_GE(a, b) t::checkCmp([](double x, double y) { return x >= y; }, double(a), double(b), #a " >= " #b, __FILE__, __LINE__)
#define CHECK_NEAR(a, b, e) t::checkCmp([&](double x, double y) { return std::fabs(x - y) <= double(e); }, double(a), double(b), #a " ~ " #b, __FILE__, __LINE__)
