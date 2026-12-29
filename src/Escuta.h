// Copia do som para os analisadores: a linha de audio so escreve aqui, a tela le. Sem JUCE, como o resto do motor.
#pragma once
#include <atomic>
#include <vector>

struct Escuta                                        // ultimos 16384 pontos, estereo; um escreve, a tela le
{
    static constexpr int N = 1 << 14; std::vector<std::atomic<float>> l, r; std::atomic<unsigned> pos { 0 };
    Escuta() : l (N), r (N) {}
    void gravar (const float* a, const float* b, int n) { const unsigned p = pos.load (std::memory_order_relaxed); for (int i = 0; i < n; ++i) { const auto k = (size_t) ((p + (unsigned) i) & (N - 1)); l[k].store (a[i], std::memory_order_relaxed); r[k].store (b[i], std::memory_order_relaxed); } pos.store (p + (unsigned) n, std::memory_order_release); }
    unsigned ler (float* a, float* b, int n) const { const unsigned p = pos.load (std::memory_order_acquire); for (int i = 0; i < n; ++i) { const auto k = (size_t) ((p - (unsigned) n + (unsigned) i) & (N - 1)); a[i] = l[k].load (std::memory_order_relaxed); b[i] = r[k].load (std::memory_order_relaxed); } return p; }
};
struct Lupa { std::atomic<int> id { -1 }, onde { 0 }; Escuta antes, depois; };      // onde: 0 = depois do basico, 1 = depois dos plugins
