// Cacar microfonia: acha o apito e faz um corte estreito, sozinho. Sem atraso.
// O corte mora na linha de audio (Cortes); quem procura e outra linha (Farejador), que so escuta uma copia do som.
#pragma once
#include "Basico.h"
#include <complex>
#include <vector>

namespace motor
{
struct Cortes
{
    static constexpr int N = 6; static constexpr float fundo = -15.f;
    struct Um { std::atomic<float> hz { 0 }, db { 0 }; std::atomic<bool> fixo { false }; std::atomic<unsigned> t { 0 }; float f = 0, d = 0; Basico::Filtro fl; };      // hz 0 = vago; t = quando foi mexido por ultimo
    std::array<Um, N> v;
    // memoria do som para quem procura: 8192 pontos, ja depois dos cortes
    static constexpr int M = 1 << 13; std::vector<std::atomic<float>> anel; std::atomic<unsigned> pos { 0 }; std::atomic<bool> ouvir { false };
    Cortes() : anel (M) {}
    static double largura (double hz) { return hz < 250 ? 10 : 18; }
    int quantos() const { int n = 0; for (auto& u : v) n += u.hz.load (std::memory_order_relaxed) > 0; return n; }
    void processar (float* l, float* r, int n, double sr)
    {
        for (auto& u : v)
        {
            const float hz = u.hz.load (std::memory_order_relaxed), db = hz > 0 ? u.db.load (std::memory_order_relaxed) : 0.f; if (db == 0 && u.d == 0) continue;
            for (int ini = 0; ini < n; ini += 32)
            {
                const int k = std::min (32, n - ini); if (u.d == 0) { u.fl.zerar(); u.f = hz; } const float alvo = std::abs (u.f - hz) > .5f ? 0.f : db, passo = (float) (k / sr) * 400.f;      // 400 dB/s: 6 dB em 15 ms, sem estalo
                u.d = u.d > alvo ? std::max (alvo, u.d - passo) : std::min (alvo, u.d + passo * .25f); if (u.f <= 0) break; u.fl.sino (u.f, u.d, largura (u.f), sr); for (int i = ini; i < ini + k; ++i) { l[i] = u.fl.passar (l[i], 0); r[i] = u.fl.passar (r[i], 1); } if (u.d == 0) break;
            }
        }
        if (ouvir.load (std::memory_order_relaxed)) { const unsigned p = pos.load (std::memory_order_relaxed); for (int i = 0; i < n; ++i) anel[(size_t) ((p + (unsigned) i) & (M - 1))].store ((l[i] + r[i]) * .5f, std::memory_order_relaxed); pos.store (p + (unsigned) n, std::memory_order_release); }
    }
};

struct Farejador
{
    static constexpr int T = 4096, MEM = 40; struct Quadro { std::array<float, 4> hz {}, db {}; int n = 0; }; std::array<Quadro, MEM> mem; int qt = 0; unsigned visto = 0; std::vector<float> pot = std::vector<float> (T / 2 + 1); std::vector<double> ac = std::vector<double> (T / 2 + 2); std::vector<std::pair<float, unsigned>> passado;      // passado: onde ja apitou
    void limpar() { qt = 0; visto = 0; }
    static void fft (std::vector<std::complex<float>>& a)      // T/2 pontos
    {
        const size_t n = a.size(); static const std::vector<std::complex<float>> w = [] { std::vector<std::complex<float>> z ((size_t) T / 4); for (size_t i = 0; i < z.size(); ++i) z[i] = std::polar (1.f, -6.2831853f * (float) i / (float) (T / 2)); return z; }();
        for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (a[i], a[j]); }
        auto* x = reinterpret_cast<float*> (a.data()); for (size_t i = 0; i < n * 2; i += 4) { const float r = x[i + 2], m = x[i + 3]; x[i + 2] = x[i] - r; x[i + 3] = x[i + 1] - m; x[i] += r; x[i + 1] += m; }
        for (size_t l = 4; l <= n; l <<= 1) { const size_t h = l / 2, s = n / l; for (size_t i = 0; i < n; i += l) { float *p = x + 2 * i, *q = p + 2 * h; for (size_t k = 0; k < h; ++k) { const float c = w[k * s].real(), d = w[k * s].imag(), r = q[2 * k] * c - q[2 * k + 1] * d, m = q[2 * k] * d + q[2 * k + 1] * c, u = p[2 * k], v = p[2 * k + 1]; p[2 * k] = u + r; p[2 * k + 1] = v + m; q[2 * k] = u - r; q[2 * k + 1] = v - m; } } }
    }
    static float D (float x) { return 10.f * std::log10 (std::max (1e-14f, x)); }
    // Ha um pico de verdade bem em cima deste ponto (em bins)? Devolve o nivel, ou -200.
    float picoEm (double b) const { const int c = (int) std::lround (b); for (int i = std::max (2, c - 1); i <= std::min (T / 2 - 2, c + 1); ++i) { const float x = pot[(size_t) i]; if (x < pot[(size_t) i - 1] || x < pot[(size_t) i + 1]) continue; const float m0 = std::sqrt (pot[(size_t) i - 1]), m1 = std::sqrt (std::max (1e-14f, x)), m2 = std::sqrt (pot[(size_t) i + 1]); const float r = (m2 > m0 ? m2 : m0) / m1, fr = (2 * r - 1) / (1 + r); if (std::abs (i + (m2 > m0 ? fr : -fr) - b) < .5) return D (x); } return -200; }
    // Faz parte de uma nota? Ou tem harmonicos em cima, ou e o harmonico de uma nota de baixo. Apito estourado (domina) cria harmonicos proprios: ai so vale a segunda.
    bool nota (double h, float d, bool domina) const
    {
        if (! domina && (picoEm (h * 2) > d - 26 || picoEm (h * 3) > d - 26)) return true; for (int k = 2; k <= 12; ++k) { if (h / k < 5) break; const int a = picoEm (h / k) > d - 24, b = k > 2 && picoEm (h * (k - 1) / k) > d - 20, c = picoEm (h * (k + 1) / k) > d - 20, e = k > 3 && picoEm (h * (k - 2) / k) > d - 20; if (a + b + c + e >= (k == 2 ? 2 : k < 5 ? 2 : 3)) return true; } return false;
    }
    // Uma olhada. Devolve a frequencia do apito, ou 0. Chamar a cada ~20 ms.
    float olhar (const Cortes& c, double sr)
    {
        const unsigned p = c.pos.load (std::memory_order_acquire); if (p - visto < 900) return 0; if (p - visto > 6000) qt = 0; visto = p; static thread_local std::vector<std::complex<float>> a; a.resize ((size_t) T / 2); static const std::vector<float> jan = [] { std::vector<float> z ((size_t) T); for (int i = 0; i < T; ++i) z[(size_t) i] = .5f - .5f * std::cos (6.2831853f * (float) i / (float) T); return z; }();
        auto le = [&] (int i) { return c.anel[(size_t) ((p - T + (unsigned) i) & (Cortes::M - 1))].load (std::memory_order_relaxed) * jan[(size_t) i]; }; float forte = 0; for (int i = 0; i < T / 2; ++i) { const float x = le (2 * i), y = le (2 * i + 1); a[(size_t) i] = { x, y }; forte = std::max ({ forte, x, -x, y, -y }); } if (forte < .0015f) { mem[(size_t) (qt++ % MEM)] = {}; return 0; }      // calado: nem faz a conta
        fft (a); const float k = 16.f / (float) T / (float) T; static const std::vector<std::complex<float>> gira = [] { std::vector<std::complex<float>> z ((size_t) T / 2 + 1); for (int i = 0; i <= T / 2; ++i) z[(size_t) i] = std::polar (1.f, -6.2831853f * (float) i / (float) T); return z; }();
        for (int i = 0; i <= T / 2; ++i) { const auto u = a[(size_t) (i & (T / 2 - 1))], v = std::conj (a[(size_t) ((T / 2 - i) & (T / 2 - 1))]); const auto e = (u + v) * .5f, o = (u - v) * .5f; const float gr = gira[(size_t) i].real(), gi = gira[(size_t) i].imag(), re = e.real() + (o.imag() * gr + o.real() * gi), im = e.imag() + (o.imag() * gi - o.real() * gr); pot[(size_t) i] = (re * re + im * im) * k; }
        const double bin = sr / T; Quadro q; float soma = 0; for (int i = 3; i <= T / 2; ++i) soma += pot[(size_t) i]; soma /= 1.5f; for (int i = 0; i <= T / 2; ++i) ac[(size_t) i + 1] = ac[(size_t) i] + pot[(size_t) i]; const int a0 = std::max (4, (int) (110 / bin)), a1 = std::min (T / 2 - 4, (int) (14000 / bin)); auto maior = [&] (double centro, double folga) { float m = 1e-14f; const int i0 = std::max (1, (int) (centro - folga)), i1 = std::min (T / 2, (int) std::ceil (centro + folga)); for (int i = i0; i <= i1; ++i) m = std::max (m, pot[(size_t) i]); return D (m); };
        for (int i = a0; i < a1; ++i)
        {
            const float x = pot[(size_t) i]; if (x < 3.2e-6f || x < soma * 1e-4f || x < pot[(size_t) i - 1] || x <= pot[(size_t) i + 1]) continue; const float d = D (x);      // abaixo de -55 dBFS nao incomoda
            const int raio = std::max (10, i / 6), v0 = std::max (1, i - raio), v1 = std::min (T / 2, i + raio), nv = v1 - v0 + 1 - 9; const double viz = ac[(size_t) v1 + 1] - ac[(size_t) v0] - (ac[(size_t) i + 5] - ac[(size_t) i - 4]); if (d - D ((float) std::max (0.0, viz) / (float) std::max (1, nv)) < 18) continue;      // tem de saltar do que esta em volta
            if (maior (i - 5, 1.2) > d - 22 || maior (i + 5, 1.2) > d - 22) continue;      // apito e fino; voz com vibrato ou chiado e largo
            const float m0 = std::sqrt (pot[(size_t) i - 1]), m1 = std::sqrt (x), m2 = std::sqrt (pot[(size_t) i + 1]); const float r = m2 > m0 ? m2 / m1 : m0 / m1, fr = (2 * r - 1) / (1 + r); const double h = i + (m2 > m0 ? fr : -fr); const float hz = (float) (h * bin); const bool domina = d > -14 && x > soma * .5f; if (nota (h, d, domina)) continue; int s = q.n < 4 ? q.n++ : 3; if (q.n == 4 && s == 3 && q.db[3] > d) continue; for (; s > 0 && q.db[(size_t) s - 1] < d; --s) { q.db[(size_t) s] = q.db[(size_t) s - 1]; q.hz[(size_t) s] = q.hz[(size_t) s - 1]; } q.db[(size_t) s] = d; q.hz[(size_t) s] = hz;
        }
        mem[(size_t) (qt++ % MEM)] = q; if (qt < 8) return 0; float melhor = 0, quanto = -200;
        for (int s = 0; s < q.n; ++s)      // o mesmo apito, parado e sem cair, nos ultimos quadros
        {
            const float hz = q.hz[(size_t) s], d = q.db[(size_t) s]; int achou = 1, falta = 0, idade = 1; float lo = hz, hi = hz, ult = d, menor = d; for (int b = 1; b < std::min (qt, (int) MEM); ++b) { auto& o = mem[(size_t) ((qt - 1 - b) % MEM)]; int z = -1; for (int j = 0; j < o.n; ++j) if (std::abs (o.hz[(size_t) j] - hz) < std::max (2.5f, hz * .004f)) z = j; if (z < 0) { if (++falta > 2 + achou / 5) break; continue; } lo = std::min (lo, o.hz[(size_t) z]); hi = std::max (hi, o.hz[(size_t) z]); ult = o.db[(size_t) z]; menor = std::min (menor, ult); ++achou; idade = b + 1; }
            if (hi - lo > std::max (2.f, hz * .003f)) continue; const float sobe = d - ult;      // desde o quadro mais antigo
            const bool crescendo = achou >= 8 && sobe > 4, parado = achou >= 18 && idade <= 30 && sobe > -.8f && d - menor < 4; if ((crescendo || (parado && d > -42)) && d > quanto) { melhor = hz; quanto = d; }
        }
        return melhor;
    }
    // Apito achado: aprofunda o corte que ja existe ali, ou abre um novo. Devolve quantos dB ficou, ou 0 se nao cabia mais.
    float cortar (Cortes& c, float hz, unsigned agora, bool fixo = false)
    {
        qt = 0; bool volta = fixo; for (auto& z : passado) if (std::abs (z.first - hz) < hz * .03f) volta = true; if (! volta) { passado.push_back ({ hz, agora }); if (passado.size() > 40) passado.erase (passado.begin()); }
        for (auto& u : c.v) if (const float f = u.hz; f > 0 && std::abs (f - hz) < f * .025f) { u.t = agora; if (u.db <= Cortes::fundo) return 0; u.db = std::max (Cortes::fundo, u.db - 4.f); if (volta) u.fixo = true; return u.db; }
        Cortes::Um* o = nullptr; for (auto& u : c.v) if (u.hz == 0.f && ! o) o = &u; if (! o) for (auto& u : c.v) if (! u.fixo && (! o || agora - u.t > agora - o->t)) o = &u; if (! o) return 0; o->db = -7.f; o->fixo = volta; o->t = agora; o->hz = hz; return -7.f;
    }
    // Corte de uma vez so solta devagar depois de 2 minutos calmo; se apitar de novo no mesmo lugar, volta e fica.
    static void soltar (Cortes& c, unsigned agora, unsigned espera = 120000) { for (auto& u : c.v) if (u.hz > 0 && ! u.fixo && agora - u.t > espera) { const float d = u.db + 1.f; if (d >= 0) { u.db = 0; u.hz = 0; } else { u.db = d; u.t = agora - espera + 4000; } } }
};
}
