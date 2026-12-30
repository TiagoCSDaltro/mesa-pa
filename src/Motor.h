// Motor de audio da mesa. Nao depende de tela nem de JUCE, para poder ser testado sozinho.
// Regra: a thread de audio nunca aloca memoria, nunca espera trava e nunca apaga objetos.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#if defined (__APPLE__)
 #include <dispatch/dispatch.h>
#else
 #include <semaphore.h>
#endif
#if defined (__x86_64__)
 #include <immintrin.h>
#endif
#include "Basico.h"
#include <functional>
#include "Escuta.h"
#include "Cacador.h"
#include "Volume.h"
#include <pthread.h>

namespace motor
{
constexpr int kBlocoMax = 2048;
constexpr int kAnel = 32768;                       // potencia de 2
constexpr int kAtrasoMax = kAnel - kBlocoMax - 1;
constexpr int kAjudantes = 7;                      // nucleos alem do principal

inline void pausa()
{
   #if defined (__aarch64__)
    __asm__ __volatile__ ("yield");
   #elif defined (__x86_64__)
    _mm_pause();
   #endif
}
struct Sinal                                        // acorda um ajudante sem travar a thread de audio
{
   #if defined (__APPLE__)
    dispatch_semaphore_t s = dispatch_semaphore_create (0); ~Sinal() { dispatch_release (s); }
    void avisar() { dispatch_semaphore_signal (s); } void esperar() { dispatch_semaphore_wait (s, DISPATCH_TIME_FOREVER); } bool tentar() { return dispatch_semaphore_wait (s, DISPATCH_TIME_NOW) == 0; }
   #else
    sem_t s; Sinal() { sem_init (&s, 0, 0); } ~Sinal() { sem_destroy (&s); }
    void avisar() { sem_post (&s); } void esperar() { while (sem_wait (&s) != 0) {} } bool tentar() { return sem_trywait (&s) == 0; }
   #endif
};
// Qual plugin cada nucleo esta rodando agora. O vigia le isto (memoria em arquivo) para saber quem derrubou ou travou a mesa.
constexpr int kMarcas = kAjudantes + 3;            // a penultima e a saida a parte
                                                    // a ultima e a linha da tela preparando um plugin
inline std::atomic<int> marcasAqui[kMarcas] {}; inline std::atomic<int>* marcas = marcasAqui; inline std::atomic<pthread_t> donos[kMarcas] {};      // donos: em que linha de execucao cada marca esta, para saber quem caiu

struct Processador                                  // um plugin (ou um teste)
{
    virtual ~Processador() = default;
    virtual void preparar (double sr, int blocoMax) = 0;
    virtual void processar (float* l, float* r, int n) = 0;
    virtual int  latencia() const = 0;
    virtual void comChave (float* l, float* r, int n, const float*, const float*) { processar (l, r, n); }      // side chain: som que comanda o plugin
};

class Atraso                                        // atraso estereo; troca de tempo sem estalo
{
public:
    Atraso() : l (kAnel), r (kAnel) {}
    void limpar() { std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); }
    void gravar (const float* a, const float* b, int n)
    {
        for (int i = 0; i < n; ++i) { l[(size_t) ((pos + i) & m)] = a[i]; r[(size_t) ((pos + i) & m)] = b[i]; }
    }
    void ler (float* a, float* b, int n, int d, int& atual) const
    {
        d = std::clamp (d, 0, kAtrasoMax);
        const int v = atual < 0 ? d : atual;
        for (int i = 0; i < n; ++i)
        {
            const auto p = (size_t) ((pos + i - d) & m);
            a[i] = l[p]; b[i] = r[p];
            if (v != d)
            {
                const auto q = (size_t) ((pos + i - v) & m);
                const float t = (float) (i + 1) / (float) n;
                a[i] = l[q] + (a[i] - l[q]) * t;  b[i] = r[q] + (b[i] - r[q]) * t;
            }
        }
        atual = d;
    }
    void avancar (int n) { pos = (pos + n) & m; }
private:
    static constexpr int m = kAnel - 1;
    std::vector<float> l, r;
    int pos = 0;
};

struct Medidor
{
    std::atomic<float> pico { 0.f };
    void anotar (float v) { float a = pico.load (std::memory_order_relaxed);
                            while (v > a && ! pico.compare_exchange_weak (a, v, std::memory_order_relaxed)) {} }
    float pegar() { return pico.exchange (0.f, std::memory_order_relaxed); }
};

struct Chave { Atraso a; int atual = -1; std::vector<float> l = std::vector<float> (kBlocoMax), r = std::vector<float> (kBlocoMax); };
struct Insert
{
    Medidor antes, depois;                          // pico na entrada e na saida do plugin
    std::unique_ptr<Processador> proc;
    std::atomic<bool> ligado { true }, falhou { false };
    std::atomic<float> uso { 0.f };                 // parte do tempo de cada bloco gasta neste plugin (0 a 1)
    // so a tela; mudou, chame publicar():
    bool ativo = true;                              // falso = fora do caminho: nao gasta CPU nem latencia
    std::atomic<int> uid { 0 };                     // identidade fixa, para os atalhos
    int chave = -1; std::shared_ptr<Chave> som;     // side chain: de qual faixa vem (-1 = nenhum)
    bool protegido = false;                         // cenas nao mexem neste plugin
    int elo = 0;                                    // plugins com o mesmo numero andam juntos (0 = sozinho)
    bool compensar = true;                          // falso = as outras faixas nao esperam por este plugin
    // so a thread de audio:
    Atraso seco; int atual = -1;
    float mistura = 1.f;
    std::vector<float> sl = std::vector<float> (kBlocoMax), sr = std::vector<float> (kBlocoMax);

    float processar (float* l, float* r, int n, int lat, double sr, int th, const float* kl, const float* kr)      // devolve a parte do bloco que gastou
    {
        antes.anotar (maior (l, r, n)); const auto t0 = std::chrono::steady_clock::now(); donos[th].store (pthread_self(), std::memory_order_relaxed); marcas[th].store (uid.load (std::memory_order_relaxed), std::memory_order_relaxed); rodar (l, r, n, lat, kl, kr); marcas[th].store (0, std::memory_order_relaxed);
        const float u = (float) (std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * sr / n), a = uso.load (std::memory_order_relaxed); uso.store (a + (u - a) * .02f, std::memory_order_relaxed); depois.anotar (maior (l, r, n)); return u;
    }
private:
    static float maior (const float* l, const float* r, int n) { float m = 0; for (int i = 0; i < n; ++i) m = std::max ({ m, std::abs (l[i]), std::abs (r[i]) }); return m; }
    void rodar (float* l, float* r, int n, int lat, const float* kl, const float* kr)
    {
        seco.gravar (l, r, n);
        seco.ler (sl.data(), sr.data(), n, lat, atual);
        seco.avancar (n);
        if (falhou.load (std::memory_order_relaxed)) { copiarSeco (l, r, n); mistura = 0.f; return; }

        bool ok = true;
        try { if (kl) proc->comChave (l, r, n, kl, kr); else proc->processar (l, r, n); } catch (...) { ok = false; }
        if (ok)
        {
            // valor invalido ou absurdo (> +40 dBFS) = plugin quebrado
            for (int i = 0; i < n; ++i)
                if (! (std::abs (l[i]) < 100.f && std::abs (r[i]) < 100.f)) { ok = false; break; }
        }
        if (! ok) { falhou = true; copiarSeco (l, r, n); mistura = 0.f; return; }

        const float alvo = ligado.load (std::memory_order_relaxed) ? 1.f : 0.f;
        if (mistura == 1.f && alvo == 1.f) return;
        const float ini = mistura;
        const float fim = alvo > ini ? std::min (alvo, ini + (float) n / 480.f) : std::max (alvo, ini - (float) n / 480.f);
        for (int i = 0; i < n; ++i)
        {
            const float g = ini + (fim - ini) * (float) (i + 1) / (float) n;
            l[i] = sl[(size_t) i] + (l[i] - sl[(size_t) i]) * g;
            r[i] = sr[(size_t) i] + (r[i] - sr[(size_t) i]) * g;
        }
        mistura = fim;
    }
    void copiarSeco (float* l, float* r, int n) { std::copy_n (sl.data(), n, l); std::copy_n (sr.data(), n, r); }
};

enum class Tipo { canal, bus, master, fx, matriz, dca };

struct Envio                                        // ligacao de uma faixa para outra
{
    int destino = 0;                                // so a tela
    std::atomic<float> nivel { 0.f }; std::atomic<bool> pre { false }, corta { false };      // corta: calado pelo solo de outra faixa
    float gL = 0.f, gR = 0.f; int atual = -1;       // so o audio
};

constexpr int kDcas = 10;
struct Faixa
{
    int id = 0; Tipo tipo = Tipo::canal;
    // so a thread da tela:
    std::string nome; int saida = 0;                // destino principal; 0 = P.A.; -1 = nenhum
    std::vector<std::shared_ptr<Insert>> inserts;
    std::vector<std::shared_ptr<Envio>> envios;
    std::shared_ptr<Envio> principal = std::make_shared<Envio>();
    Cortes cortes; std::atomic<bool> caca { false };      // cacar microfonia: cortes estreitos desta faixa, e se procura sozinho
    bool safe = false;                              // cenas nao mexem nesta faixa
    bool oculta = false;                            // DCA excluido da mesa
    std::atomic<bool> aguarda { false };             // efeito esperando o plugin abrir: calado, para nao dobrar o som seco
    float vis[4] {}, seg = 0; unsigned tSeg = 0;    // niveis ja lidos para desenhar
    // tela escreve, audio le:
    std::atomic<float> trim { 1.f }, fader { 1.f }, pan { 0.f };
    std::atomic<bool> mudo { false }, solo { false }, noFone { false }, fase { false }, usarAuto { true };
    std::atomic<unsigned> dcas { 0 };
    std::atomic<int> leva { 0 }; std::atomic<float> levaS { 0.f }, vendo { -1.f };      // troca suave. leva: 1 = segura o som onde esta, 2 = vai ate o valor novo em levaS segundos. vendo: onde o fader esta agora no caminho (-1 = parado)
    std::atomic<int> saidaFis { -1 };               // primeiro canal fisico do par (P.A., matrizes e, se quiser, grupos, FX e canais)
    std::atomic<bool> limLig { false }; std::atomic<float> limDb { -1.f }, limGr { 1.f };      // limiter final desta saida; limGr = menor ganho desde a ultima leitura
    std::atomic<float> atrasoMs { 0.f };            // canal: na entrada; saida fisica: na saida
    bool alinhar = false;                           // saida fisica espera o P.A.
    std::shared_ptr<Atraso> atraso; bool mono = false; Basico basico;
    std::atomic<float> alvoDb { -12.f };            // AutoTrim: pico desejado depois do trim
    std::atomic<int> entradaL { -1 }, entradaR { -1 };
    Medidor bruto, entrada[2], saidaM[2];
    // so a thread de audio:
    std::vector<float> l = std::vector<float> (kBlocoMax), r = std::vector<float> (kBlocoMax);
    std::vector<float> kl = std::vector<float> (kBlocoMax), kr = std::vector<float> (kBlocoMax);      // som que comanda outros plugins
    bool nova = true; float meu = 0.f, lA = 0.f, lAlvo = 0.f, lT = 1.f, lD = 0.f;      // ganho so desta faixa (fader e mute), com a troca suave
    float g = 0.f, pL = 1.f, pR = 1.f; bool calado = false; float gL0 = 0.f, gR0 = 0.f, limG = 1.f; int limSeg = 0, atrAtual = -1;
    Atraso anel; float gTrim = 1.f, gL = 0.f, gR = 0.f, gFone = 0.f; int foneAtual = -1; long long visto = -10;
};
using FaixaPtr = std::shared_ptr<Faixa>;

class Motor
{
public:
    Motor()
    {
        master = nova (0, Tipo::master, "P.A."); master->saidaFis = 0;
        for (int i = 0; i < kDcas; ++i) dca[(size_t) i] = nova (401 + i, Tipo::dca, "DCA " + std::to_string (i + 1));
        publicar();
    }
    ~Motor() { delete pendente.exchange (nullptr); delete aposentado.exchange (nullptr); delete corrente; }

    // ---------- thread da tela ----------
    FaixaPtr adicionar (Tipo t, std::string nome, int id = 0)
    {
        if (id <= 0) id = proximo;
        proximo = std::max (proximo, id + 1);
        auto f = nova (id, t, std::move (nome)); faixas.push_back (f); publicar(); return f;
    }
    void niveis (int modo, float s = 0.f)            // 1 = segura todos os volumes como estao; 2 = leva ate os valores novos em s segundos
    {
        auto um = [&] (Faixa& f) { f.levaS = s; f.leva.store (modo, std::memory_order_release); }; um (*master); for (auto& d : dca) um (*d); for (auto& f : faixas) um (*f);
    }
    void remover (int id)
    {
        auto f = achar (id); if (! f || f == master || f->tipo == Tipo::dca) return;
        for (auto& x : faixas) if (x->saida == id) x->saida = f->saida;   // quem entrava nele segue adiante
        faixas.erase (std::remove (faixas.begin(), faixas.end(), f), faixas.end());
        auto tira = [id] (Faixa& x) { x.envios.erase (std::remove_if (x.envios.begin(), x.envios.end(), [id] (auto& e) { return e->destino == id; }), x.envios.end()); };
        for (auto& x : faixas) tira (*x);
        tira (*master); for (auto& x : faixas) for (auto& i : x->inserts) if (i->chave == id) i->chave = -1; for (auto& i : master->inserts) if (i->chave == id) i->chave = -1; publicar();
    }
    void limpar()
    {
        faixas.clear(); foneFis = -1; proximo = 1; master->inserts.clear(); master->envios.clear(); master->fader = 1.f; master->trim = 1.f; master->pan = 0.f; master->mudo = false; master->saidaFis = 0; master->basico.zerar(); master->atrasoMs = 0.f;
        for (int i = 0; i < kDcas; ++i) { auto& d = *dca[(size_t) i]; d.fader = 1.f; d.mudo = false; d.solo = false; d.nome = "DCA " + std::to_string (i + 1); }
        publicar();
    }
    FaixaPtr achar (int id) const
    {
        if (id == 0) return master;
        for (auto& d : dca) if (d->id == id) return d;
        for (auto& f : faixas) if (f->id == id) return f;
        return {};
    }
    bool alcanca (int de, int para) const            // existe caminho de -> para?
    {
        std::vector<int> pilha { de }, vistos;
        while (! pilha.empty())
        {
            const int x = pilha.back(); pilha.pop_back(); if (x == para) return true;
            if (std::find (vistos.begin(), vistos.end(), x) != vistos.end()) continue;
            vistos.push_back (x); auto f = achar (x); if (! f) continue;
            if (f != master && f->tipo != Tipo::matriz && f->saida >= 0) pilha.push_back (f->saida);
            for (auto& e : f->envios) pilha.push_back (e->destino);
            if (f->tipo != Tipo::canal) { auto ve = [&] (const FaixaPtr& o) { for (auto& i : o->inserts) if (i->chave == x) pilha.push_back (o->id); }; for (auto& o : faixas) ve (o); ve (master); }
        }
        return false;
    }
    // Side chain. Canal entrega o som logo depois do trim, sem atraso; grupo e FX, antes dos plugins deles.
    bool podeChave (int faixa, int fonte) const { auto f = achar (faixa), o = achar (fonte); return f && o && o->tipo != Tipo::dca && o->tipo != Tipo::master && o->tipo != Tipo::matriz && (o->tipo == Tipo::canal || ! alcanca (faixa, fonte)); }
    bool definirChave (Faixa& f, const std::shared_ptr<Insert>& i, int fonte)
    {
        if (fonte >= 0 && ! podeChave (f.id, fonte)) return false; if (fonte >= 0 && ! i->som) i->som = std::make_shared<Chave>(); i->chave = fonte; publicar(); return true;
    }
    void definirAtraso (Faixa& f, float ms) { f.atrasoMs = std::clamp (ms, 0.f, 600.f); if (ms > 0 && ! f.atraso) { f.atraso = std::make_shared<Atraso>(); publicar(); } }
    void definirAlinhar (Faixa& f, bool s) { f.alinhar = s; if (s && ! f.atraso) f.atraso = std::make_shared<Atraso>(); publicar(); }
    bool podeSair (int de, int para) const
    {
        auto o = achar (de), d = achar (para);
        return o && d && (o->tipo == Tipo::canal || o->tipo == Tipo::bus || o->tipo == Tipo::fx) && (d->tipo == Tipo::bus || d == master) && ! alcanca (para, de);
    }
    bool podeEnviar (int de, int para) const
    {
        auto o = achar (de), d = achar (para);
        if (! o || ! d || o->tipo == Tipo::matriz || o->tipo == Tipo::dca) return false;
        if (o == master ? d->tipo != Tipo::matriz : (d->tipo != Tipo::bus && d->tipo != Tipo::fx && d->tipo != Tipo::matriz)) return false;
        return ! alcanca (para, de);
    }
    bool definirSaida (int de, int para)             // para = -1: so pelos envios
    {
        if (para != -1 && ! podeSair (de, para)) return false;
        auto f = achar (de); if (! f || f == master) return false;
        f->saida = para; publicar(); return true;
    }
    // Solo. Sem saida de fone: cala no P.A. o que nao leva nem traz som das faixas em solo. Com saida de fone: o P.A. nao muda.
    std::atomic<int> foneFis { -1 };
    bool soloNoFone() const { const int f = foneFis; return f >= 0 && f != master->saidaFis; }
    bool temSolo() const { for (auto& f : faixas) if (f->solo) return true; for (auto& d : dca) if (d->solo && ! d->oculta) return true; return false; }
    void limparSolo() { for (auto& f : faixas) f->solo = false; for (auto& d : dca) d->solo = false; refazerSolo(); }
    void refazerSolo()
    {
        unsigned ds = 0; for (int i = 0; i < kDcas; ++i) if (dca[(size_t) i]->solo && ! dca[(size_t) i]->oculta) ds |= 1u << i;
        std::set<int> frente, tras; const bool fone = soloNoFone(); bool tem = false; for (auto& f : faixas) { const bool s = f->solo || (f->dcas & ds); f->noFone = s && fone; if (s) { tem = true; frente.insert (f->id); tras.insert (f->id); } }
        tem |= ds != 0; const bool lugar = tem && ! fone; auto liga = [] (const FaixaPtr& f, auto fn) { if (f->tipo != Tipo::master && f->tipo != Tipo::matriz && f->saida >= 0) fn (f->saida, *f->principal); for (auto& e : f->envios) fn (e->destino, *e); };
        auto todas = faixas; todas.push_back (master);
        if (lugar) for (bool mais = true; mais;) { mais = false; for (auto& f : todas) liga (f, [&] (int d, Envio&) { if (frente.count (f->id)) mais |= frente.insert (d).second; if (tras.count (d)) mais |= tras.insert (f->id).second; }); }
        for (auto& f : todas) liga (f, [&] (int d, Envio& e) { e.corta = lugar && f != master && ! frente.count (f->id) && ! tras.count (d); });
    }
    void definirEntrada (Faixa& f, int l, int r = -1) { f.entradaL = l; f.entradaR = r; publicar(); }
    std::shared_ptr<Envio> envio (int de, int para, bool criar)
    {
        auto f = achar (de); if (! f) return {};
        for (auto& e : f->envios) if (e->destino == para) return e;
        if (! criar || ! podeEnviar (de, para)) return {};
        auto e = std::make_shared<Envio>(); e->destino = para; f->envios.push_back (e); publicar(); return e;
    }
    void tirarEnvio (int de, int para)
    {
        auto f = achar (de); if (! f) return;
        f->envios.erase (std::remove_if (f->envios.begin(), f->envios.end(), [para] (auto& e) { return e->destino == para; }), f->envios.end()); publicar();
    }
    std::shared_ptr<Insert> inserir (Faixa& f, std::unique_ptr<Processador> p)
    {
        auto i = std::make_shared<Insert>(); p->preparar (sr, bloco); i->proc = std::move (p);
        f.inserts.push_back (i); publicar(); return i;
    }
    void tirarInsert (Faixa& f, const std::shared_ptr<Insert>& i)
    {
        f.inserts.erase (std::remove (f.inserts.begin(), f.inserts.end(), i), f.inserts.end()); publicar();
    }
    void segurar (bool s) { segurando = s; if (! s) publicar(); }   // muitas mudancas de uma vez (abrir sessao)

    // refaz a ordem e a compensacao de atraso; troca sem parar o som
    void publicar()
    {
        if (segurando) return;
        recolher(); refazerSolo();
        std::vector<FaixaPtr> todas; for (auto& f : faixas) if (f->tipo != Tipo::dca) todas.push_back (f);
        todas.push_back (master);
        const int q = (int) todas.size(); std::map<int, int> ix; for (int i = 0; i < q; ++i) ix[todas[(size_t) i]->id] = i;
        struct Lig { int d; std::shared_ptr<Envio> e; };
        std::vector<std::vector<Lig>> lig ((size_t) q); std::vector<std::vector<int>> chv ((size_t) q); std::vector<int> grau ((size_t) q); std::vector<char> fonte ((size_t) q);
        for (int i = 0; i < q; ++i)
        {
            auto& f = todas[(size_t) i];
            if (f != master && f->tipo != Tipo::matriz && f->saida >= 0 && ix.count (f->saida)) lig[(size_t) i].push_back ({ ix[f->saida], f->principal });
            for (auto& e : f->envios) if (ix.count (e->destino)) lig[(size_t) i].push_back ({ ix[e->destino], e });
            for (auto& x : lig[(size_t) i]) grau[(size_t) x.d]++;
            for (auto& s : f->inserts) if (s->ativo && s->som && ix.count (s->chave)) { const int o = ix[s->chave]; fonte[(size_t) o] = 1; if (todas[(size_t) o]->tipo != Tipo::canal) { chv[(size_t) o].push_back (i); grau[(size_t) i]++; } }
        }
        std::vector<int> ordem; for (int i = 0; i < q; ++i) if (! grau[(size_t) i]) ordem.push_back (i);
        for (size_t i = 0; i < ordem.size(); ++i) { const auto o = (size_t) ordem[i]; for (auto& x : lig[o]) if (--grau[(size_t) x.d] == 0) ordem.push_back (x.d); for (int x : chv[o]) if (--grau[(size_t) x] == 0) ordem.push_back (x); }

        // canal sem entrada e grupo que ninguem alimenta nao gastam processador nem somam atraso
        std::vector<char> ativo ((size_t) q); std::vector<int> chega ((size_t) q), sai ((size_t) q), pos ((size_t) q, -1), extra ((size_t) q), real ((size_t) q), veio ((size_t) q, -1);
        for (int i = 0; i < q; ++i) ativo[(size_t) i] = todas[(size_t) i] == master || (todas[(size_t) i]->tipo == Tipo::canal && todas[(size_t) i]->entradaL >= 0);
        auto g = std::make_unique<Grafo>(); int nl = 0;
        for (int i : ordem)
        {
            if (! ativo[(size_t) i]) continue;
            auto& f = todas[(size_t) i]; No no; no.f = f; no.fonte = fonte[(size_t) i] != 0; no.antes = no.fonte && f->tipo == Tipo::canal; no.atr = f->atraso; int t = chega[(size_t) i], fora = 0;
            for (auto& s : f->inserts) if (s->ativo)
            {
                const int x = std::clamp (s->proc->latencia(), 0, kAtrasoMax); no.ins.push_back (s); no.lat.push_back (x); NoChave c;
                if (s->som && ix.count (s->chave)) { const auto o = (size_t) ix[s->chave]; if (ativo[o] && (pos[o] >= 0 || todas[o]->tipo == Tipo::canal)) c = { s->som, todas[o], std::clamp (t + fora - chega[o], 0, kAtrasoMax) }; }
                no.chave.push_back (c); if (s->compensar || f == master || f->tipo == Tipo::matriz) t += x; else fora += x;
            }
            sai[(size_t) i] = t; extra[(size_t) i] = fora; pos[(size_t) i] = (int) g->nos.size(); ++nl;
            for (auto& x : lig[(size_t) i]) { ativo[(size_t) x.d] = 1; if (f->tipo != Tipo::fx) chega[(size_t) x.d] = std::max (chega[(size_t) x.d], t); }   // efeito nao segura a mesa
            g->nos.push_back (std::move (no));
        }
        for (int i : ordem)
            if (pos[(size_t) i] >= 0)
            {
                auto& no = g->nos[(size_t) pos[(size_t) i]]; std::set<int> seg;
                for (auto& x : lig[(size_t) i]) { const int d = pos[(size_t) x.d]; no.lig.push_back (x.e); g->nos[(size_t) d].vem.push_back ({ todas[(size_t) i], x.e, std::clamp (chega[(size_t) x.d] - sai[(size_t) i], 0, kAtrasoMax), x.e == todas[(size_t) i]->principal }); seg.insert (d); }
                for (int x : chv[(size_t) i]) if (pos[(size_t) x] >= 0) seg.insert (pos[(size_t) x]);
                no.segue.assign (seg.begin(), seg.end()); for (int d : seg) g->nos[(size_t) d].deps++;
            }
        { const auto z = g->nos.size(); g->falta = std::make_unique<std::atomic<int>[]> (z); g->fila = std::make_unique<std::atomic<int>[]> (z); int c = 0; for (auto& no : g->nos) c += ! no.ins.empty(); g->comPlugin = c; }
        // tempo de verdade, contando tambem os plugins sem compensacao, e qual caminho e o mais lento
        latFaixa.clear(); critico.clear();
        for (int i : ordem)
        {
            if (pos[(size_t) i] < 0) continue; const auto k = (size_t) i; real[k] += sai[k] - chega[k] + extra[k]; latFaixa[todas[k]->id] = real[k]; if (todas[k]->tipo == Tipo::fx) continue;
            for (auto& x : lig[k]) { const int v = real[k] + std::clamp (chega[(size_t) x.d] - sai[k], 0, kAtrasoMax); if (veio[(size_t) x.d] < 0 || v > real[(size_t) x.d]) { real[(size_t) x.d] = v; veio[(size_t) x.d] = i; } }
        }
        for (int i = q - 1; i >= 0; i = veio[(size_t) i]) critico.insert (todas[(size_t) i]->id);
        for (int i = 0; i < q; ++i) if (pos[(size_t) i] >= 0) { auto& no = g->nos[(size_t) pos[(size_t) i]]; no.fim = std::clamp (sai[(size_t) (q - 1)] - sai[(size_t) i], 0, kAtrasoMax); no.espera = todas[(size_t) i]->alinhar ? no.fim : 0; }
        latenciaTotal = sai[(size_t) (q - 1)]; latenciaPior = real[(size_t) (q - 1)]; ativos = nl;
        delete pendente.exchange (g.release(), std::memory_order_acq_rel);
    }
    void recolher() { delete aposentado.exchange (nullptr, std::memory_order_acq_rel); }
    int latenciaPlugins() const { return latenciaTotal; }                  // o que a mesa toda espera
    int latenciaMaisLento() const { return latenciaPior; }                 // caminho mais atrasado de verdade
    int latenciaDe (int id) const { auto i = latFaixa.find (id); return i == latFaixa.end() ? 0 : i->second; }   // da entrada ate a saida desta faixa
    bool noCaminhoMaisLento (int id) const { return critico.count (id) > 0; }
    bool processando (int id) const { return latFaixa.count (id) > 0; }
    int faixasAtivas() const { return ativos; }

    // chamar so com o audio parado
    void preparar (double taxa, int blocoMax)
    {
        sr = taxa; bloco = std::clamp (blocoMax, 1, kBlocoMax); abre = 0.f;
        auto um = [this] (Faixa& f) { f.visto = -10; f.gL = f.gR = 0.f; f.basico.preparar (sr); f.limG = 1.f; if (f.atraso) f.atraso->limpar(); for (auto& i : f.inserts) { donos[kMarcas - 1] = pthread_self(); marcas[kMarcas - 1] = i->uid.load(); i->proc->preparar (sr, bloco); marcas[kMarcas - 1] = 0; i->seco.limpar(); if (i->som) i->som->a.limpar(); } };
        for (auto& f : faixas) um (*f);
        um (*master); publicar();
    }
    double taxa() const { return sr; } int blocoAtual() const { return bloco; }

    VolumeRT volume; Gerador sinal; std::vector<float> sL = std::vector<float> (kBlocoMax), sR = std::vector<float> (kBlocoMax);
    Escuta olho; std::array<Lupa, 4> lupas; std::function<void (const float*, const float*, const float*, const float*, int)> aLado;      // o que os analisadores escutam: o P.A. pronto e ate 4 faixas. aLado: copia para a saida a parte (antes e depois do fader)
    std::atomic<float> teto { 1.f };                 // enquanto os plugins voltam depois de uma queda, o P.A. fica mais baixo
    std::vector<FaixaPtr> faixas; FaixaPtr master; std::array<FaixaPtr, kDcas> dca;   // dca nunca troca de objeto

    // ---------- thread de audio ----------
    void processar (const float* const* in, int nIn, float* const* out, int nOut, int total)
    {
        if (aposentado.load (std::memory_order_acquire) == nullptr)
            if (auto* novo = pendente.exchange (nullptr, std::memory_order_acq_rel))
            { aposentado.store (corrente, std::memory_order_release); corrente = novo; }
        for (int c = 0; c < nOut; ++c) if (out[c]) std::fill_n (out[c], total, 0.f);
        if (corrente) for (int ini = 0; ini < total; ini += bloco) parte (in, nIn, out, nOut, ini, std::min (bloco, total - ini));
    }

    // ---------- varios nucleos ----------
    // Cada faixa e um servico; fica pronta quando tudo que entra nela ja terminou. O som e identico com 1 ou com 8 nucleos.
    std::array<Sinal, kAjudantes> sinais; std::atomic<int> ajudantes { 0 }; std::atomic<bool> sempre { false };      // sempre: divide mesmo com pouca carga (testes)
    void ajudar (int k)                              // chamado pelo ajudante depois de acordar
    {
        while (sinais[(size_t) k].tentar()) {}
        dentro.fetch_add (1); if (aberto.load()) trabalhar (k + 1); dentro.fetch_sub (1);
    }
    bool dividindo() const { return divide.load (std::memory_order_relaxed); }
    // o que mais pesou no ultimo bloco (lido pela propria thread de audio)
    int maiorUid = 0; float maiorUso = 0.f;

private:
    struct NoChave { std::shared_ptr<Chave> c; FaixaPtr de; int espera = 0; };
    struct Vem { FaixaPtr de; std::shared_ptr<Envio> e; int espera; bool principal; };
    struct No { FaixaPtr f; std::vector<std::shared_ptr<Insert>> ins; std::vector<int> lat; std::vector<NoChave> chave; std::vector<Vem> vem; std::vector<std::shared_ptr<Envio>> lig; std::vector<int> segue; std::shared_ptr<Atraso> atr; int deps = 0, fim = 0, espera = 0; bool fonte = false, antes = false; };      // fim: quanto falta desta faixa ate o P.A.
    struct Grafo { std::vector<No> nos; std::unique_ptr<std::atomic<int>[]> falta, fila; int comPlugin = 0; };

    static FaixaPtr nova (int id, Tipo t, std::string n)
    { auto f = std::make_shared<Faixa>(); f->id = id; f->tipo = t; f->nome = std::move (n); return f; }

    struct alignas (128) Local { float tl[kBlocoMax] {}, tr[kBlocoMax] {}; int uid = 0; float uso = 0.f; };      // rascunho de cada nucleo
    static constexpr auto rx = std::memory_order_relaxed;

    void por (int k) { corrente->fila[(size_t) cauda.fetch_add (1, std::memory_order_acq_rel)].store (k, std::memory_order_release); }
    void trabalhar (int th)
    {
        auto& g = *corrente; const int q = (int) g.nos.size();
        for (;;)
        {
            int h = cabeca.load (std::memory_order_acquire); if (h >= q) return;
            if (h >= cauda.load (std::memory_order_acquire)) { pausa(); continue; }
            if (! cabeca.compare_exchange_weak (h, h + 1, std::memory_order_acq_rel)) continue;
            int k; while ((k = g.fila[(size_t) h].load (std::memory_order_acquire)) < 0) pausa();
            executar (g.nos[(size_t) k], th);
            for (int d : g.nos[(size_t) k].segue) if (g.falta[(size_t) d].fetch_sub (1, std::memory_order_acq_rel) == 1) por (d);
            feitos.fetch_add (1, std::memory_order_acq_rel);
        }
    }

    void parte (const float* const* in, int nIn, float* const* out, int nOut, int ini, int n)
    {
        auto& nos = corrente->nos; ++conta; pIn = in; pNIn = nIn; pIni = ini; pN = n;
        pK = 1.f - std::exp (-(float) n / (float) (sr * 0.008));   // suaviza fader em ~8 ms
        const float abre0 = abre; abre = std::min (teto.load (rx), abre + (float) (n / (sr * 1.5)));   // o som entra em 1,5 s ao abrir
        for (auto& o : local) { o.uid = 0; o.uso = 0.f; } for (auto& d : dca) levar (*d, n);

        for (auto& no : nos)
        {
            if (no.f->visto != conta - 1) { no.f->anel.limpar(); no.f->gFone = 0.f; no.f->foneAtual = -1; no.f->gL = no.f->gR = 0.f; for (auto& e : no.lig) e->gL = e->gR = 0.f; }
            no.f->visto = conta; if (no.antes) entrar (no);
        }
        const int aj = ajudantes.load (rx); bool div = aj > 0 && corrente->comPlugin > 1;
        if (div && ! sempre.load (rx)) { if (conta % 64 == 0) { float s = 0; for (auto& no : nos) for (auto& i : no.ins) s += i->uso.load (rx); vale = s > (vale ? .12f : .18f); } div = vale; }      // pouca carga: um nucleo so, sem gastar os outros
        divide.store (div, rx);
        if (! div) for (auto& no : nos) executar (no, 0);
        else
        {
            const int q = (int) nos.size(); cabeca.store (0, rx); cauda.store (0, rx); feitos.store (0, rx);
            for (int i = 0; i < q; ++i) { corrente->falta[(size_t) i].store (nos[(size_t) i].deps, rx); corrente->fila[(size_t) i].store (-1, rx); }
            for (int p = 0; p < 2; ++p) for (int i = 0; i < q; ++i) if (! nos[(size_t) i].deps && nos[(size_t) i].ins.empty() == (p == 1)) por (i);      // os que tem plugin primeiro
            aberto.store (true); for (int i = 0; i < std::min (aj, corrente->comPlugin - 1); ++i) sinais[(size_t) i].avisar();
            trabalhar (0); while (feitos.load (std::memory_order_acquire) < q) pausa();
            aberto.store (false); while (dentro.load() > 0) pausa();
        }
        maiorUid = 0; maiorUso = 0.f; for (auto& o : local) if (o.uso > maiorUso) { maiorUso = o.uso; maiorUid = o.uid; }

        // saidas da placa: sempre num nucleo so, na mesma ordem
        float *tl = local[0].tl, *tr = local[0].tr;
        for (auto& no : nos)
        {
            auto& f = *no.f; const int c = f.saidaFis.load (rx);
            if (const bool pa = &f == master.get(); c >= 0 || pa)
            {
                const float *l = f.l.data(), *r = f.r.data(); if (pa && sinal.ativo()) { std::copy_n (l, n, sL.data()); std::copy_n (r, n, sR.data()); sinal.por (sL.data(), sR.data(), n, sr); l = sL.data(); r = sR.data(); }
                for (int i = 0; i < n; ++i) { const float x = (float) (i + 1) / (float) n, ab = abre0 + (abre - abre0) * x; tl[i] = l[i] * (f.gL0 + (f.gL - f.gL0) * x) * ab; tr[i] = r[i] * (f.gR0 + (f.gR - f.gR0) * x) * ab; }
                if (no.atr && f.tipo != Tipo::canal) { no.atr->gravar (tl, tr, n); no.atr->ler (tl, tr, n, no.espera + (int) std::lround (f.atrasoMs.load (rx) * sr / 1000), f.atrAtual); no.atr->avancar (n); }
                if (f.limLig.load (rx)) limitar (f, tl, tr, n); else f.limG = 1.f;
                if (pa) { olho.gravar (tl, tr, n); volume.gravar (tl, tr, n, sr); if (aLado) aLado (l, r, tl, tr, n); } if (c >= 0)
                for (int i = 0; i < n; ++i) { if (c < nOut && out[c]) out[c][ini + i] += tl[i]; if (c + 1 < nOut && out[c + 1]) out[c + 1][ini + i] += tr[i]; }
            }
            const float fo = passo (f.gFone, f.noFone.load (rx) ? 1.f : 0.f, pK);
            if (fo > 0.f || f.gFone > 0.f)              // solo no fone: antes do fader e do mute, junto com o tempo do P.A.
            {
                const int d = foneFis.load (rx); f.anel.ler (tl, tr, n, no.fim, f.foneAtual);
                for (int i = 0; d >= 0 && i < n; ++i) { const float y = f.gFone + (fo - f.gFone) * (float) (i + 1) / (float) n; if (d < nOut && out[d]) out[d][ini + i] += tl[i] * y; if (d + 1 < nOut && out[d + 1]) out[d + 1][ini + i] += tr[i] * y; }
                f.gFone = fo;
            }
            else f.foneAtual = -1;
            f.anel.avancar (n);
        }
    }
    // Limiter final: sem atraso. O teto nunca e passado; segura 5 ms e solta em ~120 ms.
    void limitar (Faixa& f, float* l, float* r, int n)
    {
        const float teto = std::pow (10.f, f.limDb.load (rx) / 20.f), solta = 1.f - std::exp (-1.f / (float) (sr * .12)); const int seg = (int) (sr * .005); float g = f.limG, menor = 1.f;
        for (int i = 0; i < n; ++i)
        {
            const float p = std::max (std::abs (l[i]), std::abs (r[i])), quer = p > teto ? teto / p : 1.f;
            if (quer < g) { g = quer; f.limSeg = seg; } else if (f.limSeg > 0) --f.limSeg; else if (g < 1.f) { g += (1.f - g) * solta; if (g > .9995f) g = 1.f; g = std::min (g, quer); }
            menor = std::min (menor, g); l[i] = std::clamp (l[i] * g, -teto, teto); r[i] = std::clamp (r[i] * g, -teto, teto);
        }
        f.limG = g; float a = f.limGr.load (rx); while (menor < a && ! f.limGr.compare_exchange_weak (a, menor, rx)) {}
    }
    void entrar (No& no)                             // entrada do canal: placa, delay e trim
    {
        auto& f = *no.f; const int n = pN; float *l = f.l.data(), *r = f.r.data();
        const int a = f.entradaL.load (rx), b = f.entradaR.load (rx);
        auto pega = [&] (int c, float* d) { if (c >= 0 && c < pNIn && pIn[c]) std::copy_n (pIn[c] + pIni, n, d); else std::fill_n (d, n, 0.f); };
        pega (a, l); if (b >= 0) pega (b, r); else std::copy_n (l, n, r);
        float p = 0; for (int i = 0; i < n; ++i) { if (! std::isfinite (l[i])) l[i] = 0.f; if (! std::isfinite (r[i])) r[i] = 0.f; p = std::max ({ p, std::abs (l[i]), std::abs (r[i]) }); }
        f.bruto.anotar (p);
        if (no.atr) { no.atr->gravar (l, r, n); no.atr->ler (l, r, n, (int) std::lround (f.atrasoMs.load (rx) * sr / 1000), f.atrAtual); no.atr->avancar (n); }
        trimar (no);
    }
    void trimar (No& no)
    {
        auto& f = *no.f; const int n = pN; float *l = f.l.data(), *r = f.r.data();
        const float t = f.trim.load (rx) * (f.fase.load (rx) ? -1.f : 1.f), t1 = passo (f.gTrim, t, pK);
        for (int i = 0; i < n; ++i) { const float g = f.gTrim + (t1 - f.gTrim) * (float) (i + 1) / (float) n; l[i] *= g; r[i] *= g; }
        f.gTrim = t1; float a = 0, b = 0; picos (l, r, n, a, b); f.entrada[0].anotar (a); f.entrada[1].anotar (b);
        if (no.fonte) { std::copy_n (l, n, f.kl.data()); std::copy_n (r, n, f.kr.data()); }
    }
    void executar (No& no, int th)
    {
        auto& f = *no.f; auto& w = local[(size_t) th]; const int n = pN; const float k = pK; float *l = f.l.data(), *r = f.r.data();
        if (f.tipo == Tipo::canal) { if (! no.antes) entrar (no); }
        else
        {
            std::fill_n (l, n, 0.f); std::fill_n (r, n, 0.f);
            for (auto& x : no.vem)
            {
                auto& e = *x.e; auto& o = *x.de; const bool pre = ! x.principal && e.pre.load (rx); const float nv = o.calado || e.corta.load (rx) ? 0.f : (x.principal ? 1.f : e.nivel.load (rx)) * (pre ? 1.f : o.g);
                const float aL = nv * (pre ? 1.f : o.pL), aR = nv * (pre ? 1.f : o.pR);
                if (aL == 0.f && aR == 0.f && e.gL == 0.f && e.gR == 0.f) { e.atual = x.espera; continue; }
                o.anel.ler (w.tl, w.tr, n, x.espera, e.atual); const float bL = passo (e.gL, aL, k), bR = passo (e.gR, aR, k);
                for (int i = 0; i < n; ++i) { const float y = (float) (i + 1) / (float) n; l[i] += w.tl[i] * (e.gL + (bL - e.gL) * y); r[i] += w.tr[i] * (e.gR + (bR - e.gR) * y); }
                e.gL = bL; e.gR = bR;
            }
            trimar (no);
        }
        for (auto& z : lupas) if (z.id.load (rx) == f.id) z.antes.gravar (l, r, n);
        f.basico.processar (l, r, n, sr);
        f.cortes.processar (l, r, n, sr);
        for (auto& z : lupas) if (z.id.load (rx) == f.id && ! z.onde.load (rx)) z.depois.gravar (l, r, n);

        for (size_t i = 0; i < no.ins.size(); ++i)
        {
            const float *kl = nullptr, *kr = nullptr; if (auto& c = no.chave[i]; c.c) { auto& z = *c.c; z.a.gravar (c.de->kl.data(), c.de->kr.data(), n); z.a.ler (z.l.data(), z.r.data(), n, c.espera, z.atual); z.a.avancar (n); kl = z.l.data(); kr = z.r.data(); }
            const float u = no.ins[i]->processar (l, r, n, no.lat[i], sr, th, kl, kr); if (u > w.uso) { w.uso = u; w.uid = no.ins[i]->uid.load (rx); }
        }

        for (auto& z : lupas) if (z.id.load (rx) == f.id && z.onde.load (rx)) z.depois.gravar (l, r, n);
        float g = levar (f, n); bool mudo = g <= 0.f && f.mudo.load (rx);
        for (unsigned m = f.dcas.load (rx), i = 0; i < kDcas; ++i) if (m >> i & 1u) { g *= dca[i]->meu; mudo |= dca[i]->mudo.load (rx); }
        if (mudo || f.aguarda.load (rx)) g = 0.f;
        const float p = std::clamp (f.pan.load (rx), -1.f, 1.f); f.pL = std::min (1.f, 1.f - p); f.pR = std::min (1.f, 1.f + p); f.g = g; f.calado = mudo;
        f.gL0 = f.gL; f.gR0 = f.gR; f.gL = passo (f.gL, g * f.pL, k); f.gR = passo (f.gR, g * f.pR, k);
        float a = 0, b = 0; picos (l, r, n, a, b); f.saidaM[0].anotar (a * std::max (f.gL0, f.gL)); f.saidaM[1].anotar (b * std::max (f.gR0, f.gR));
        f.anel.gravar (l, r, n);                    // guarda antes do fader: serve para envio PRE e POS
    }
    // Troca suave: o fader ja vale o numero novo; so o som caminha ate ele. Quem estava fechado abre em 0,15 s, para nao comer a primeira palavra.
    // Mao no fader no meio do caminho: o som vai para a mao. Mute apertado no meio: cala na hora.
    float levar (Faixa& f, int n)
    {
        const bool eDca = f.tipo == Tipo::dca; int p = f.leva.load (std::memory_order_acquire); if (p == 1 && ! f.nova) return f.meu; const float alvo = ! eDca && f.mudo.load (rx) ? 0.f : f.fader.load (rx); if (f.nova) { f.nova = false; f.meu = alvo; f.lT = 1.f; f.leva.compare_exchange_strong (p, 0); return alvo; }      // primeira vez com som: nao ha de onde deslizar
        if (p == 2) { if (! f.leva.compare_exchange_strong (p, 0)) return f.meu; f.lA = f.meu; f.lAlvo = alvo; f.lD = ! eDca && f.meu < .001f ? .15f : f.levaS.load (rx); f.lT = alvo == f.meu || f.lD <= 0.f ? 1.f : 0.f; }
        if (f.lT < 1.f && alvo != f.lAlvo) { if (alvo <= 0.f) f.lT = 1.f; else { f.lA = f.meu; f.lAlvo = alvo; f.lD = .1f; f.lT = 0.f; } }
        if (f.lT < 1.f) { f.lT = std::min (1.f, f.lT + (float) (n / (sr * f.lD))); const float a = std::cbrt (f.lA), x = a + (std::cbrt (alvo) - a) * f.lT; f.meu = f.lT >= 1.f ? alvo : x * x * x; } else f.meu = alvo;
        f.vendo.store (f.lT < 1.f && alvo > 0.f && f.lA > .001f ? f.meu : -1.f, rx); return f.meu;
    }
    static float passo (float g0, float alvo, float k) { const float g = g0 + (alvo - g0) * k; return std::abs (g - alvo) < 1e-5f ? alvo : g; }
    static void picos (const float* l, const float* r, int n, float& a, float& b) { a = b = 0; for (int i = 0; i < n; ++i) { a = std::max (a, std::abs (l[i])); b = std::max (b, std::abs (r[i])); } }

    double sr = 48000; int bloco = 512, proximo = 1, latenciaTotal = 0, latenciaPior = 0, ativos = 0; std::map<int, int> latFaixa; std::set<int> critico; bool segurando = false;
    std::atomic<Grafo*> pendente { nullptr }, aposentado { nullptr };
    Grafo* corrente = nullptr; long long conta = 0; float abre = 0.f;
    std::array<Local, kAjudantes + 1> local; const float* const* pIn = nullptr; int pNIn = 0, pIni = 0, pN = 0; float pK = 0.f; bool vale = false; std::atomic<bool> divide { false };
    alignas (128) std::atomic<int> cabeca { 0 }; alignas (128) std::atomic<int> cauda { 0 }; alignas (128) std::atomic<int> feitos { 0 }; alignas (128) std::atomic<bool> aberto { false }; alignas (128) std::atomic<int> dentro { 0 };
};
}
