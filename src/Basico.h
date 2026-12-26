// Processamento proprio da mesa, sem plugin e sem atraso: corte de graves, gate, equalizador de 4 bandas e compressor.
// Continua funcionando no modo seguro. Tudo nasce desligado: o som passa intacto.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace motor
{
struct Basico
{
    enum P { hpf, hpfF, gate, gateT, gateR, gateS, eq, f1, g1, q1, f2, g2, q2, f3, g3, q3, f4, g4, q4, comp, compT, compR, compA, compS, compG, total };
    struct Info { const char *nome, *chave, *un; float min, max, padrao; bool log; };
    static const std::array<Info, total>& info()
    {
        static const std::array<Info, total> v { { { "Corte de graves", "hpf", "", 0, 1, 0, false }, { "Frequência", "hpfF", "Hz", 20, 500, 80, true },
            { "Gate", "gate", "", 0, 1, 0, false }, { "Abre em", "gateT", "dB", -80, 0, -45, false }, { "Abaixa", "gateR", "dB", 0, 60, 20, false }, { "Fecha em", "gateS", "ms", 20, 2000, 200, true },
            { "Equalizador", "eq", "", 0, 1, 0, false }, { "Graves", "f1", "Hz", 20, 1000, 100, true }, { "Ganho", "g1", "dB", -15, 15, 0, false }, { "Largura", "q1", "Q", .3f, 8, .7f, true },
            { "Médio 1", "f2", "Hz", 60, 8000, 400, true }, { "Ganho", "g2", "dB", -15, 15, 0, false }, { "Largura", "q2", "Q", .3f, 8, 1, true }, { "Médio 2", "f3", "Hz", 200, 16000, 2500, true }, { "Ganho", "g3", "dB", -15, 15, 0, false }, { "Largura", "q3", "Q", .3f, 8, 1, true },
            { "Agudos", "f4", "Hz", 1000, 20000, 8000, true }, { "Ganho", "g4", "dB", -15, 15, 0, false }, { "Largura", "q4", "Q", .3f, 8, .7f, true },
            { "Compressor", "comp", "", 0, 1, 0, false }, { "Começa em", "compT", "dB", -60, 0, -20, false }, { "Taxa", "compR", ":1", 1, 20, 3, true }, { "Ataque", "compA", "ms", .5f, 200, 15, true }, { "Solta", "compS", "ms", 20, 2000, 150, true }, { "Ganho", "compG", "dB", 0, 24, 0, false } } };
        return v;
    }
    std::array<std::atomic<float>, total> p; std::atomic<float> grGate { 0.f }, grComp { 0.f };      // quanto cada um esta abaixando, em dB (para a tela)
    Basico() { zerar(); }
    void zerar() { for (size_t i = 0; i < total; ++i) p[i] = info()[i].padrao; }
    void por (int i, float v) { if (i >= 0 && i < total && std::isfinite (v)) p[(size_t) i] = std::clamp (v, info()[(size_t) i].min, info()[(size_t) i].max); }
    bool ligado (int i) const { return p[(size_t) i].load (std::memory_order_relaxed) > .5f; }
    bool algum() const { return ligado (hpf) || ligado (gate) || ligado (eq) || ligado (comp); }
    void copiar (const Basico& o) { for (size_t i = 0; i < total; ++i) p[i] = o.p[i].load(); }

    // Filtro de variavel de estado: aguenta mudar o ajuste com som passando, sem estalo.
    struct Filtro
    {
        double c1[2] {}, c2[2] {}, a1 = 0, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0;
        void zerar() { c1[0] = c1[1] = c2[0] = c2[1] = 0; }
        void coef (double g, double k) { a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
        static double tg (double f, double sr) { return std::tan (3.141592653589793 * std::min (f, sr * .49) / sr); }
        void corte (double f, double q, double sr) { const double k = 1 / q; coef (tg (f, sr), k); m0 = 1; m1 = -k; m2 = -1; }
        void sino (double f, double db, double q, double sr) { const double A = std::pow (10, db / 40), k = 1 / (q * A); coef (tg (f, sr), k); m0 = 1; m1 = k * (A * A - 1); m2 = 0; }
        void baixa (double f, double db, double q, double sr) { const double A = std::pow (10, db / 40), k = 1 / q; coef (tg (f, sr) / std::sqrt (A), k); m0 = 1; m1 = k * (A - 1); m2 = A * A - 1; }
        void alta (double f, double db, double q, double sr) { const double A = std::pow (10, db / 40), k = 1 / q; coef (tg (f, sr) * std::sqrt (A), k); m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A; }
        float passar (float x, int c) { const double v0 = x, v3 = v0 - c2[c], v1 = a1 * c1[c] + a2 * v3, v2 = c2[c] + a2 * c1[c] + a3 * v3; c1[c] = 2 * v1 - c1[c]; c2[c] = 2 * v2 - c2[c]; return (float) (m0 * v0 + m1 * v1 + m2 * v2); }
        double resposta (double f, double sr) const      // modulo em dB, para desenhar a curva
        { const double g = a2 / a1, k = (1 / a1 - 1) / g - g, w = std::tan (3.141592653589793 * f / sr) / g; const double re = 1 - w * w, im = k * w, d = re * re + im * im; const double nr = m0 * re + m2, ni = m0 * im + m1 * w; return 10 * std::log10 (std::max (1e-12, (nr * nr + ni * ni) / d)); }
    };
    static void montar (std::array<Filtro, 4>& e, const float* v, double sr) { e[0].baixa (v[f1], v[g1], v[q1], sr); e[1].sino (v[f2], v[g2], v[q2], sr); e[2].sino (v[f3], v[g3], v[q3], sr); e[3].alta (v[f4], v[g4], v[q4], sr); }

    // -------- thread de audio --------
    void preparar (double) { for (auto& f : hp) f.zerar(); for (auto& f : es) f.zerar(); mixH = mixE = 0; envG = 0; envC = 0; primeiro = true; }
    void processar (float* l, float* r, int n, double sr)
    {
        const bool lh = ligado (hpf), lg = ligado (gate), le = ligado (eq), lc = ligado (comp);
        if (! lh && ! lg && ! le && ! lc && mixH == 0 && mixE == 0 && envG > -.01f && envC > -.01f && ultG == 0 && ganhoC == 0) { if (! primeiro) { primeiro = true; grGate = 0.f; grComp = 0.f; } return; }
        if (primeiro) { for (size_t i = 0; i < total; ++i) s[i] = p[i].load (std::memory_order_relaxed); for (auto& f : hp) f.zerar(); for (auto& f : es) f.zerar(); envG = envC = 0; segura = 0; primeiro = false; }
        for (int ini = 0; ini < n; ini += 32) { const int k = std::min (32, n - ini); pedaco (l + ini, r + ini, k, sr, lh, lg, le, lc); }
        grGate.store (std::min (0.f, envG), std::memory_order_relaxed); grComp.store (std::min (0.f, envC), std::memory_order_relaxed);
    }
private:
    static float db (float x) { return 20.f * std::log10 (std::max (x, 1e-9f)); }
    static float anda (float a, float b, float k) { const float v = a + (b - a) * k; return std::abs (v - b) < 1e-4f * std::max (1.f, std::abs (b)) ? b : v; }
    void pedaco (float* l, float* r, int n, double sr, bool lh, bool lg, bool le, bool lc)
    {
        const float k = 1.f - std::exp (-(float) n / (float) (sr * .015)); for (size_t i = 0; i < total; ++i) { const float a = p[i].load (std::memory_order_relaxed); s[i] = info()[i].log && s[i] > 0 ? std::exp (anda (std::log (s[i]), std::log (a), k)) : anda (s[i], a, k); }
        const float passo = (float) (1. / (sr * .010));
        if (lh || mixH > 0)
        {
            if (mixH == 0) for (auto& f : hp) f.zerar(); hp[0].corte (s[hpfF], .5412, sr); hp[1].corte (s[hpfF], 1.3066, sr);
            for (int i = 0; i < n; ++i) { mixH = std::clamp (mixH + (lh ? passo : -passo), 0.f, 1.f); const float a = hp[1].passar (hp[0].passar (l[i], 0), 0), b = hp[1].passar (hp[0].passar (r[i], 1), 1); l[i] += (a - l[i]) * mixH; r[i] += (b - r[i]) * mixH; }
        }
        float pico = 0; for (int i = 0; i < n; ++i) pico = std::max ({ pico, std::abs (l[i]), std::abs (r[i]) });
        {   // gate: abre em ~1 ms, segura 40 ms, fecha no tempo escolhido
            if (! lg) segura = 1; else if (db (pico) >= s[gateT]) segura = (int) (sr * .040); else if (db (pico) < s[gateT] - 3) segura = std::max (0, segura - n);
            const float quer = segura > 0 ? 0.f : -s[gateR]; const float g0 = ultG; envG = quer > envG ? std::min (quer, envG + (float) n / (float) (sr * .001) * 20.f) : std::max (quer, envG - (float) n / (float) (sr * s[gateS] / 1000) * std::max (1.f, s[gateR]));
            if (g0 != 0 || envG != 0) for (int i = 0; i < n; ++i) { const float g = std::pow (10.f, (g0 + (envG - g0) * (float) (i + 1) / (float) n) / 20.f); l[i] *= g; r[i] *= g; } ultG = envG;
        }
        if (le || mixE > 0)
        {
            if (mixE == 0) for (auto& f : es) f.zerar(); montar (es, s, sr);
            for (int i = 0; i < n; ++i) { mixE = std::clamp (mixE + (le ? passo : -passo), 0.f, 1.f); float a = l[i], b = r[i]; for (auto& f : es) { a = f.passar (a, 0); b = f.passar (b, 1); } l[i] += (a - l[i]) * mixE; r[i] += (b - r[i]) * mixE; }
        }
        if (lc || envC < 0 || ganhoC != 0)
        {
            const float at = 1.f - std::exp (-1.f / (float) (sr * s[compA] / 1000)), so = 1.f - std::exp (-1.f / (float) (sr * s[compS] / 1000)), decl = 1.f - 1.f / std::max (1.f, s[compR]); const float gm = lc ? s[compG] : 0.f, gm0 = ganhoC; ganhoC = anda (ganhoC, gm, k);
            for (int i = 0; i < n; ++i)
            {
                const float x = db (std::max (std::abs (l[i]), std::abs (r[i]))) - s[compT], ac = x <= -3 ? 0.f : x >= 3 ? x : (x + 3) * (x + 3) / 12.f, quer = lc ? -ac * decl : 0.f;      // joelho suave de 6 dB
                envC += (quer - envC) * (quer < envC ? at : so); if (quer == 0 && envC > -.005f) envC = 0; const float g = std::pow (10.f, (envC + gm0 + (ganhoC - gm0) * (float) (i + 1) / (float) n) / 20.f); l[i] *= g; r[i] *= g;
            }
        }
    }
    float s[total] {}; std::array<Filtro, 2> hp; std::array<Filtro, 4> es; float mixH = 0, mixE = 0, envG = 0, ultG = 0, envC = 0, ganhoC = 0; int segura = 0; bool primeiro = true;
};
}
