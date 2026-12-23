#pragma once
// Troca o operator new do executavel para contar alocacoes da thread que ligar a guarda.
// Incluir em um unico .cpp por executavel.
#include <cstdlib>
#include <new>

inline thread_local bool g_guard = false;
inline thread_local long g_heapOps = 0;

struct AllocGuard {
    long before = g_heapOps;
    AllocGuard() { g_guard = true; }
    ~AllocGuard() { g_guard = false; }
    long ops() const { return g_heapOps - before; }
};

#if defined(_MSC_VER)
#define PSS_ALIGNED_ALLOC(n, a) _aligned_malloc(n, a)
#define PSS_ALIGNED_FREE(p) _aligned_free(p)
#else
#define PSS_ALIGNED_ALLOC(n, a) std::aligned_alloc(a, ((n) + (a) - 1) / (a) * (a))
#define PSS_ALIGNED_FREE(p) std::free(p)
#endif

void* operator new(std::size_t n) {
    if (g_guard) ++g_heapOps;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new(std::size_t n, std::align_val_t a) {
    if (g_guard) ++g_heapOps;
    if (void* p = PSS_ALIGNED_ALLOC(n ? n : 1, std::size_t(a))) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept {
    if (g_guard && p) ++g_heapOps;
    std::free(p);
}
void operator delete(void* p, std::size_t) noexcept { operator delete(p); }
void operator delete(void* p, std::align_val_t) noexcept {
    if (g_guard && p) ++g_heapOps;
    PSS_ALIGNED_FREE(p);
}
void operator delete(void* p, std::size_t, std::align_val_t a) noexcept { operator delete(p, a); }
