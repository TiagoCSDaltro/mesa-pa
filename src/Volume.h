// Volume do P.A. em LUFS (ITU-R BS.1770 / EBU R128) e gerador de sinal de teste.
#pragma once
#include "Basico.h"
#include <vector>

namespace motor
{
struct VolumeRT                                      // linha de audio: filtra e junta a energia de cada 100 ms numa fila
{
    static constexpr int N = 1024; std::array<std::atomic<float>, N> fila {}; std::atomic<unsigned> w { 0 };
    struct Bi { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {}; double passar (double x, int c) { const double y = b0 * x + z1[c]; z1[c] = b1 * x - a1 * y + z2[c]; z2[c] = b2 * x - a2 * y; return y; } } p, q; double taxa = 0, soma = 0; int conta = 0;
    void ajustar (double sr)
    {
        taxa = sr; soma = 0; conta = 0; p = {}; q = {}; { const double K = std::tan (3.141592653589793 * 1681.974450955533 / sr), Q = .7071752369554196, V = std::pow (10, 3.999843853973347 / 20), B = std::pow (V, .4996667741545416), a = 1 + K / Q + K * K; p.b0 = (V + B * K / Q + K * K) / a; p.b1 = 2 * (K * K - V) / a; p.b2 = (V - B * K / Q + K * K) / a; p.a1 = 2 * (K * K - 1) / a; p.a2 = (1 - K / Q + K * K) / a; }
        { const double K = std::tan (3.141592653589793 * 38.13547087602444 / sr), Q = .5003270373238773, a = 1 + K / Q + K * K; q.b0 = 1; q.b1 = -2; q.b2 = 1; q.a1 = 2 * (K * K - 1) / a; q.a2 = (1 - K / Q + K * K) / a; }
    }
    void gravar (const float* l, const float* r, int n, double sr) { if (sr != taxa) ajustar (sr); const int bloco = (int) (sr / 10); for (int i = 0; i < n; ++i) { const double a = q.passar (p.passar (l[i], 0), 0), b = q.passar (p.passar (r[i], 1), 1); soma += a * a + b * b; if (++conta >= bloco) { const unsigned k = w.load (std::memory_order_relaxed); fila[k % N].store ((float) (soma / conta), std::memory_order_relaxed); w.store (k + 1, std::memory_order_release); soma = 0; conta = 0; } } }
};
struct Volume                                        // linha da tela: momentaneo (0,4 s), curto (3 s) e do dia, com o corte de silencio da norma
{
    static float lu (double e) { return e > 1e-12 ? (float) (-.691 + 10 * std::log10 (e)) : -120.f; }
    static constexpr int H = 800; std::array<unsigned, H> hist {}; std::array<double, 30> ult {}; unsigned r = 0, n = 0; float m = -120, s = -120, dia = -120, maior = -120; struct Minuto { int min; float lu; }; std::vector<Minuto> curva; double somaMin = 0; int nMin = 0, minAgora = -1; bool mudou = false;      // hist: de -70 a +10, de 0,1 em 0,1
    void zerar() { hist.fill (0); dia = maior = -120; curva.clear(); somaMin = 0; nMin = 0; minAgora = -1; mudou = true; }
    void ler (const VolumeRT& f, int minuto, bool vale)
    {
        const unsigned w = f.w.load (std::memory_order_acquire); if (w - r > VolumeRT::N / 2) r = w - std::min<unsigned> (w, 30); bool novo = false; for (; r != w; ++r)
        {
            const double e = f.fila[r % VolumeRT::N].load (std::memory_order_relaxed); ult[n++ % 30] = e; auto media = [&] (unsigned q) { double x = 0; const unsigned k = std::min (q, n); for (unsigned i = 1; i <= k; ++i) x += ult[(n - i) % 30]; return x / q; }; const double e4 = media (4); m = lu (e4); s = lu (media (30)); if (! vale || n < 4) continue;
            if (m > -70) { ++hist[(size_t) std::clamp ((int) ((m + 70) * 10), 0, H - 1)]; novo = true; } if (n >= 30) maior = std::max (maior, s); if (minuto != minAgora) { fechar(); minAgora = minuto; } if (m > -70) { somaMin += e; ++nMin; } mudou = true;
        }
        if (novo) contar();
    }
    void fechar() { if (nMin > 50 && minAgora >= 0) { curva.push_back ({ minAgora, lu (somaMin / nMin) }); if (curva.size() > 1500) curva.erase (curva.begin()); } somaMin = 0; nMin = 0; }
    void contar() { auto soma = [&] (int de) { double x = 0, q = 0; for (int i = std::max (0, de); i < H; ++i) if (hist[(size_t) i]) { x += hist[(size_t) i] * std::pow (10, ((i + .5) / 10 - 70 + .691) / 10); q += hist[(size_t) i]; } return q > 0 ? x / q : 0.0; }; const double a = soma (0); if (a <= 0) { dia = -120; return; } dia = lu (soma ((int) std::floor ((lu (a) - 10 + 70) * 10))); }
};
struct Gerador                                       // teste do P.A.: entra no lugar da mixagem, antes do fader do MASTER e do limiter
{
    enum { nada, branco, rosa, seno, varre }; std::atomic<int> tipo { 0 }, lado { 0 }; std::atomic<float> hz { 1000 }, db { -40 };      // lado: 0 os dois, 1 so E, 2 so D. db = nivel medio (RMS)
    unsigned semente = 1; double fase = 0; float g = 0, mix = 0, z[7] {}, hv = 20; int velho = 0;
    float acaso() { semente = semente * 1664525u + 1013904223u; return (float) (int) semente * 4.656613e-10f; }
    bool ativo() const { return tipo.load (std::memory_order_relaxed) > 0 || mix > 0; }
    void por (float* l, float* r, int n, double sr)
    {
        const int t = tipo.load (std::memory_order_relaxed); if (t > 0) { if (velho != t && t == varre) hv = 20; velho = t; } const float alvo = std::pow (10.f, std::clamp (db.load (std::memory_order_relaxed), -80.f, -6.f) / 20.f), k = 1 - std::exp (-1.f / (float) (sr * .02)), pm = (float) (1 / (sr * .03)); const int la = lado.load (std::memory_order_relaxed); const float f = std::clamp (hz.load (std::memory_order_relaxed), 20.f, 20000.f), sobe = (float) std::exp (std::log (1000.0) / (sr * 20));
        for (int i = 0; i < n; ++i)
        {
            mix = std::clamp (mix + (t ? pm : -pm), 0.f, 1.f); if (mix <= 0) { velho = 0; g = 0; break; } g += (alvo - g) * k; float x = 0; if (velho == branco) x = acaso() * 1.7320508f;
            else if (velho == rosa) { const float a = acaso(); z[0] = .99886f * z[0] + a * .0555179f; z[1] = .99332f * z[1] + a * .0750759f; z[2] = .969f * z[2] + a * .153852f; z[3] = .8665f * z[3] + a * .3104856f; z[4] = .55f * z[4] + a * .5329522f; z[5] = -.7616f * z[5] - a * .016898f; x = (z[0] + z[1] + z[2] + z[3] + z[4] + z[5] + z[6] + a * .5362f) * .565f; z[6] = a * .115926f; }
            else { const float h = velho == varre ? hv : f; if (velho == varre && (hv *= sobe) > 20000) hv = 20; fase += h / sr; if (fase >= 1) fase -= 1; x = (float) std::sin (6.283185307179586 * fase) * 1.41421356f; }
            x *= g; l[i] += ((la == 2 ? 0 : x) - l[i]) * mix; r[i] += ((la == 1 ? 0 : x) - r[i]) * mix;
        }
    }
};
}
