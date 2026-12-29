// Analisador da propria mesa: escuta o som sem mexer nele e sem somar atraso. A linha de audio so copia; a conta e feita na tela.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <vector>
#include <array>

struct Escuta                                        // ultimos 16384 pontos, estereo; um escreve, a tela le
{
    static constexpr int N = 1 << 14; std::vector<std::atomic<float>> l, r; std::atomic<unsigned> pos { 0 };
    Escuta() : l (N), r (N) {}
    void gravar (const float* a, const float* b, int n) { const unsigned p = pos.load (std::memory_order_relaxed); for (int i = 0; i < n; ++i) { const auto k = (size_t) ((p + (unsigned) i) & (N - 1)); l[k].store (a[i], std::memory_order_relaxed); r[k].store (b[i], std::memory_order_relaxed); } pos.store (p + (unsigned) n, std::memory_order_release); }
    unsigned ler (float* a, float* b, int n) const { const unsigned p = pos.load (std::memory_order_acquire); for (int i = 0; i < n; ++i) { const auto k = (size_t) ((p - (unsigned) n + (unsigned) i) & (N - 1)); a[i] = l[k].load (std::memory_order_relaxed); b[i] = r[k].load (std::memory_order_relaxed); } return p; }
};
struct Lupa { std::atomic<int> id { -1 }, onde { 0 }; Escuta antes, depois; };      // onde: 0 = depois do basico, 1 = depois dos plugins

struct Espectro
{
    static constexpr int B = 180, ordem = 13, T = 1 << ordem; std::array<float, B> db, pico; std::vector<float> a, b, fa, fb, jan, pot; juce::dsp::FFT fft { ordem }; unsigned visto = 0; int parado = 0; double sr = 48000;
    float mfHz = 0, mfDb = 0; int mfBin = -1, mfVezes = 0;
    Espectro() : a (T), b (T), fa (2 * T), fb (2 * T), jan (T), pot (T / 2) { limpar(); for (int i = 0; i < T; ++i) jan[(size_t) i] = .5f - .5f * std::cos (6.2831853f * (float) i / (float) T); }
    void limpar() { db.fill (-120.f); pico.fill (-120.f); mfHz = 0; mfVezes = 0; mfBin = -1; }
    static double hzDe (double x) { return 20 * std::pow (1000.0, x); }      // 0 a 1 -> 20 Hz a 20 kHz
    static float xDe (double hz) { return (float) (std::log (hz / 20) / std::log (1000.0)); }
    // Uma leitura. dt em segundos. Um seno no maximo da escala marca 0 dB; ruido rosa sai reto.
    void passo (const Escuta& e, double taxa, float dt)
    {
        sr = taxa; const unsigned p = e.ler (a.data(), b.data(), T); const bool vivo = p != visto; visto = p; parado = vivo ? 0 : parado + 1; const float cai = 26.f * dt, caiP = 6.f * dt;
        if (parado > 3) { for (int i = 0; i < B; ++i) { db[(size_t) i] = std::max (-120.f, db[(size_t) i] - cai * 3); pico[(size_t) i] = std::max (db[(size_t) i], pico[(size_t) i] - cai); } mfHz = 0; mfVezes = 0; return; } if (! vivo) return;
        for (int i = 0; i < T; ++i) { fa[(size_t) i] = a[(size_t) i] * jan[(size_t) i]; fb[(size_t) i] = b[(size_t) i] * jan[(size_t) i]; } std::fill (fa.begin() + T, fa.end(), 0.f); std::fill (fb.begin() + T, fb.end(), 0.f); fft.performRealOnlyForwardTransform (fa.data(), true); fft.performRealOnlyForwardTransform (fb.data(), true);
        const float k = 16.f / (float) T / (float) T / 1.5f / 2.f; for (int i = 0; i < T / 2; ++i) { auto q = [&] (std::vector<float>& f) { const float x = f[(size_t) (2 * i)], y = f[(size_t) (2 * i + 1)]; return x * x + y * y; }; pot[(size_t) i] = (q (fa) + q (fb)) * k; }
        const double bin = sr / T; for (int i = 0; i < B; ++i)
        {
            const double f0 = hzDe ((double) i / B) / bin, f1 = hzDe ((double) (i + 1) / B) / bin; double s = 0; if (f1 >= T / 2 - 1) s = 0; else if (f1 - f0 < 1.5) { const double c = (f0 + f1) / 2; const int j = (int) c; const double x = c - j; s = (pot[(size_t) j] * (1 - x) + pot[(size_t) j + 1] * x) * 1.5; } else { const int j0 = (int) f0, j1 = (int) f1; for (int j = j0; j <= j1; ++j) s += pot[(size_t) j] * std::max (0.0, std::min (f1, j + 1.0) - std::max (f0, (double) j)); }
            const float v = (float) (10 * std::log10 (std::max (1e-12, s))); auto& d = db[(size_t) i]; d = v > d ? d + (v - d) * std::min (1.f, dt * 28) : std::max (v, d - cai); auto& pk = pico[(size_t) i]; pk = std::max (d, pk - caiP);
        }
        microfonia (bin);
    }
    // Microfonia: um tom so, parado, bem acima do que ha em volta e sem harmonicos. Voz e instrumento tem harmonicos, por isso nao caem aqui.
    void microfonia (double bin)
    {
        const int a0 = (int) (200 / bin), a1 = std::min (T / 2 - 2, (int) (12000 / bin)); int m = a0; for (int i = a0; i < a1; ++i) if (pot[(size_t) i] > pot[(size_t) m]) m = i; auto D = [] (double x) { return 10 * std::log10 (std::max (1e-14, x)); }; auto maior = [&] (double c, int l) { float x = 0; const int k = (int) std::lround (c); for (int i = std::max (2, k - l); i <= std::min (T / 2 - 1, k + l); ++i) x = std::max (x, pot[(size_t) i]); return D (x); };
        const double p = D (pot[(size_t) m]); double viz = 0; int n = 0; for (int i = (int) (m * .7); i < std::min (T / 2, (int) (m * 1.42)); ++i) if (i < m * .92 || i > m * 1.08) { viz += pot[(size_t) i]; ++n; } const double sobra = p - D (n ? viz / n : 0); const int l = 3 + m / 100;
        const bool e = p > -42 && sobra > 26 && maior (m * 2.0, l) < p - 28 && maior (m / 2.0, 3) < p - 22 && maior (m / 3.0, 3) < p - 22 && maior (m * 1.5, l) < p - 22; if (e && std::abs (m - mfBin) <= 1) ++mfVezes; else mfVezes = e ? 1 : std::max (0, mfVezes - 3); if (e) mfBin = m;
        if (mfVezes >= 16) { const double x0 = std::sqrt (pot[(size_t) m - 1]), x1 = std::sqrt (pot[(size_t) m]), x2 = std::sqrt (pot[(size_t) m + 1]), d = (x2 - x0) / std::max (1e-9, 2 * (2 * x1 - x0 - x2)); mfHz = (float) ((m + d) * bin); mfDb = (float) sobra; } else if (mfVezes == 0) mfHz = 0;
    }
};

struct AnalisePA                                     // o som que sai para o P.A.: espectro, nivel, fase e abertura do estereo
{
    static constexpr int A = 49; Espectro e; float picoL = -120, picoR = -120, rmsL = -120, rmsR = -120, fase = 1, topoL = -120, topoR = -120; bool som = false; std::array<float, A> leque {}; double t0 = 0; bool congela = false; std::vector<float> l = std::vector<float> (4096), r = std::vector<float> (4096);
    void zerar() { topoL = topoR = -120; e.pico.fill (-120.f); }
    void passo (const Escuta& x, double sr)
    {
        const double t = juce::Time::getMillisecondCounterHiRes(); const float dt = (float) std::min (.25, (t - t0) / 1000); t0 = t; if (congela) return; e.passo (x, sr, dt); x.ler (l.data(), r.data(), 4096); const bool vivo = e.parado <= 3; double a = 0, b = 0, c = 0; float pa = 0, pb = 0; std::array<float, A> h {};
        if (vivo) for (size_t i = 0; i < 4096; ++i) { const float u = l[i], v = r[i]; a += u * u; b += v * v; c += u * v; pa = std::max (pa, std::abs (u)); pb = std::max (pb, std::abs (v)); const float m = u + v, s = v - u, q = m * m + s * s; if (q > 1e-9f) { float g = std::atan2 (s, m); if (g > 1.5707963f) g -= 3.1415927f; if (g < -1.5707963f) g += 3.1415927f; h[(size_t) std::clamp ((int) ((g / 3.1415927f + .5f) * A), 0, A - 1)] += q; } }
        auto D = [] (double z) { return (float) (20 * std::log10 (std::max (1e-6, z))); }; auto anda = [dt] (float& z, float v, float cai) { z = v > z ? v : std::max (v, z - cai * dt); }; anda (picoL, D (pa), 24); anda (picoR, D (pb), 24); topoL = std::max (topoL, D (pa)); topoR = std::max (topoR, D (pb)); const float k = std::min (1.f, dt * 5); rmsL += (D (std::sqrt (a / 4096)) - rmsL) * k; rmsR += (D (std::sqrt (b / 4096)) - rmsR) * k;
        som = a + b > 4096 * 2e-6; const float alvo = som ? (a < 1e-7 || b < 1e-7 ? 0.f : (float) (c / std::sqrt (a * b))) : 1.f; fase += (alvo - fase) * std::min (1.f, dt * 4); float mx = 1e-9f; for (float z : h) mx = std::max (mx, z); for (size_t i = 0; i < A; ++i) { const float z = som ? std::sqrt (h[i] / mx) : 0.f; leque[i] += (z - leque[i]) * std::min (1.f, dt * 8); }
    }
};
