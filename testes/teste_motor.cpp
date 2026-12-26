#include "../src/Motor.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <thread>
using namespace motor;
static thread_local bool noAudio = false; static std::atomic<int> alocou { 0 };
void* operator new (size_t n) { if (noAudio) alocou++; if (auto* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { if (noAudio) alocou++; std::free (p); }
void operator delete (void* p, size_t) noexcept { if (noAudio) alocou++; std::free (p); }
static int falhas = 0;
#define DE(t, c, e) t.m.definirEntrada (*c, e)
#define OK(c, t) do { bool v_ = (c); printf ("%s  %s\n", v_ ? "ok   " : "FALHA", t); if (! v_) falhas++; } while (0)

struct Lat : Processador { int d, at = -1; Atraso a; std::atomic<float> visto { 0 }; Lat (int x) : d (x) {}
  void preparar (double, int) override { a.limpar(); }
  void processar (float* l, float* r, int n) override { float m = 0; for (int i = 0; i < n; ++i) m = std::max (m, std::abs (l[i])); visto = m; a.gravar (l, r, n); a.ler (l, r, n, d, at); a.avancar (n); }
  int latencia() const override { return d; } };
struct Ruim : Processador { int modo; Ruim (int m) : modo (m) {} void preparar (double, int) override {}
  void processar (float* l, float*, int) override { if (modo == 0) l[0] = NAN; else if (modo == 1) l[0] = 1e9f; else throw 1; } int latencia() const override { return 0; } };

struct Rig { Motor m; std::vector<std::vector<float>> in; std::vector<float> L, R; int n = 64;
  Rig (int c) : in ((size_t) c, std::vector<float> (64)), L (64), R (64) { m.preparar (48000, 64); }
  void bloco() { const float* i[64]; for (size_t c = 0; c < in.size(); ++c) i[c] = in[c].data(); float* o[2] { L.data(), R.data() };
    noAudio = true; m.processar (i, (int) in.size(), o, 2, n); noAudio = false; }
  void dc (float v) { for (auto& x : in) std::fill (x.begin(), x.end(), v); }
  float estavel (int b = 1500) { while (b--) bloco(); return L[63]; } };
static bool perto (float a, float b) { return std::abs (a - b) < 1e-3f; }

int main()
{
  { Rig t (3); auto c1 = t.m.adicionar (Tipo::canal, "Caixa"), c2 = t.m.adicionar (Tipo::canal, "Esteira"), c3 = t.m.adicionar (Tipo::canal, "Over");
    DE (t, c1, 0); DE (t, c2, 1); DE (t, c3, 2);
    auto bat = t.m.adicionar (Tipo::bus, "Bateria"), cx = t.m.adicionar (Tipo::bus, "Caixa");   // ordem de criacao invertida de proposito
    t.m.definirSaida (c1->id, cx->id); t.m.definirSaida (c2->id, cx->id); t.m.definirSaida (cx->id, bat->id); t.m.definirSaida (c3->id, bat->id);
    t.dc (0.1f); OK (perto (t.estavel(), 0.3f), "caixa+esteira > bus caixa > bus bateria > P.A., sem dobrar");
    cx->fader = 0.5f; OK (perto (t.estavel(), 0.2f), "fader do bus caixa so mexe na caixa");
    bat->fader = 0.f; OK (perto (t.estavel(), 0.f), "fader da bateria baixa tudo"); bat->fader = 1.f; cx->fader = 1.f;
    bat->mudo = true; OK (perto (t.estavel(), 0.f), "mute do bus"); bat->mudo = false;
    OK (! t.m.definirSaida (bat->id, cx->id) && ! t.m.definirSaida (cx->id, cx->id) && ! t.m.definirSaida (c1->id, c2->id), "rota em circulo e rota invalida bloqueadas");
    auto p = std::make_unique<Lat> (300); auto* q = p.get(); t.m.inserir (*cx, std::move (p));
    t.dc (0); t.estavel(); t.m.inserir (*c1, std::make_unique<Lat> (77)); t.estavel();
    // impulso igual nas 3 entradas: tem que sair tudo na mesma amostra
    for (auto& x : t.in) x[0] = 0.1f; std::vector<float> s; for (int b = 0; b < 12; ++b) { t.bloco(); s.insert (s.end(), t.L.begin(), t.L.end()); t.dc (0); }
    int pos = -1, qtd = 0; for (int i = 0; i < (int) s.size(); ++i) if (std::abs (s[(size_t) i]) > 1e-6f) { pos = i; qtd++; }
    OK (qtd == 1 && pos == 377 && perto (s[377], 0.3f) && t.m.latenciaPlugins() == 377, "compensacao de atraso: tudo alinhado na amostra 377");
    t.dc (0.1f); t.estavel(); float v0 = q->visto; cx->fader = 0.1f; t.estavel(); OK (perto (v0, q->visto) && perto (v0, 0.2f), "fader nao muda o que entra no plugin");
    cx->fader = 1; for (auto& i : cx->inserts) i->ligado = false; OK (perto (t.estavel(), 0.3f) && t.m.latenciaPlugins() == 377, "desligar plugin nao muda o tempo");
    t.m.remover (cx->id); OK (perto (t.estavel(), 0.3f) && c1->saida == bat->id, "apagar o bus: canais seguem para a bateria"); }
  { // solo
    Rig t (3); auto bu = t.m.adicionar (Tipo::canal, "bumbo"), cx = t.m.adicionar (Tipo::canal, "caixa"), vz = t.m.adicionar (Tipo::canal, "voz"), bat = t.m.adicionar (Tipo::bus, "bat"), par = t.m.adicionar (Tipo::bus, "par"), rev = t.m.adicionar (Tipo::fx, "rev");
    DE (t, bu, 0); DE (t, cx, 1); DE (t, vz, 2); t.m.definirSaida (bu->id, bat->id); t.m.definirSaida (cx->id, bat->id); t.m.envio (bu->id, par->id, true)->nivel = 1.f; t.m.envio (cx->id, rev->id, true)->nivel = 1.f; t.m.envio (vz->id, rev->id, true)->nivel = 1.f;
    for (float& x : t.in[0]) x = .1f; for (float& x : t.in[1]) x = .02f; for (float& x : t.in[2]) x = .003f; auto so = [&] (FaixaPtr f, bool s) { f->solo = s; t.m.refazerSolo(); }; const float tudo = .2f + .04f + .006f; OK (perto (t.estavel(), tudo), "mesa sem solo");
    so (bu, true); OK (std::abs (t.estavel() - .2f) < 1e-5f, "solo no bumbo: so ele, com o grupo e a paralela dele"); so (cx, true); OK (std::abs (t.estavel() - .24f) < 1e-5f, "dois solos somam"); so (bu, false); OK (std::abs (t.estavel() - .04f) < 1e-5f, "solo na caixa leva o reverb dela, sem a voz"); so (cx, false);
    so (bat, true); OK (std::abs (t.estavel() - .12f) < 1e-5f, "solo no grupo: todos os canais dele, sem os envios"); so (bat, false); so (rev, true); OK (std::abs (t.estavel() - .023f) < 1e-5f, "solo no reverb: so o efeito"); so (rev, false);
    vz->dcas = 4u; t.m.dca[2]->solo = true; t.m.refazerSolo(); OK (std::abs (t.estavel() - .006f) < 1e-5f, "solo no DCA"); t.m.limparSolo(); OK (! t.m.temSolo() && perto (t.estavel(), tudo), "tirar solos: volta tudo");
    std::vector<float> f1 (64), f2 (64); const float* e[3] { t.in[0].data(), t.in[1].data(), t.in[2].data() }; float* o[4] { t.L.data(), t.R.data(), f1.data(), f2.data() }; auto roda = [&] (int b) { noAudio = true; while (b--) t.m.processar (e, 3, o, 4, 64); noAudio = false; };
    t.m.foneFis = 2; bu->fader = 0.f; bu->mudo = true; so (bu, true); roda (1500); OK (std::abs (f1[63] - .1f) < 1e-5f && std::abs (f2[63] - .1f) < 1e-5f && perto (t.L[63], .046f), "solo no fone: ouve com fader embaixo e mute, e o P.A. nao muda"); so (bu, false); roda (1500); OK (std::abs (f1[63]) < 1e-6f, "sem solo o fone cala"); t.m.foneFis = 0; so (bu, true); OK (! t.m.soloNoFone(), "fone na saida do P.A. e recusado"); }
  { // compressao paralela, FX, matriz e DCA
    Rig t (2); auto c = t.m.adicionar (Tipo::canal, "c"), bat = t.m.adicionar (Tipo::bus, "bat"), par = t.m.adicionar (Tipo::bus, "paralela"), fx = t.m.adicionar (Tipo::fx, "rev"), mt = t.m.adicionar (Tipo::matriz, "mt");
    DE (t, c, 0); t.m.definirSaida (c->id, bat->id); t.m.definirSaida (par->id, bat->id); auto e = t.m.envio (c->id, par->id, true); e->nivel = 1.f;
    t.dc (0.1f); OK (perto (t.estavel(), 0.2f), "envio para grupo paralelo soma com o direto");
    t.m.inserir (*par, std::make_unique<Lat> (250)); t.dc (0); t.estavel(); for (auto& x : t.in) x[0] = 0.1f; int pos = -1, qtd = 0; for (int b = 0; b < 10; ++b) { t.bloco(); for (int i = 0; i < 64; ++i) if (std::abs (t.L[(size_t) i]) > 1e-6f) { pos = b * 64 + i; qtd++; } t.dc (0); }
    OK (qtd == 1 && pos == 250, "paralela com plugin lento chega junto com o direto (fase preservada)");
    t.dc (0.1f); c->fader = 0.5f; OK (perto (t.estavel(), 0.1f), "envio POS acompanha o fader"); e->pre = true; OK (perto (t.estavel(), 0.15f), "envio PRE nao acompanha o fader"); c->mudo = true; OK (perto (t.estavel(), 0.f), "mute cala tambem os envios"); c->mudo = false; e->pre = false; c->fader = 1.f;
    c->dcas = 1u; t.m.dca[0]->fader = 0.5f; OK (perto (t.estavel(), 0.1f), "DCA baixa o canal"); c->dcas = 3u; t.m.dca[1]->fader = 0.5f; OK (perto (t.estavel(), 0.05f), "dois DCAs somam"); t.m.dca[1]->mudo = true; OK (perto (t.estavel(), 0.f), "mute do DCA"); c->dcas = 0u;
    t.m.inserir (*fx, std::make_unique<Lat> (3000)); t.m.envio (c->id, fx->id, true)->nivel = 1.f; t.estavel(); OK (t.m.latenciaPlugins() == 250, "reverb lento nao atrasa a mesa");
    OK (! t.m.podeEnviar (bat->id, par->id) && ! t.m.podeEnviar (t.m.master->id, bat->id) && t.m.podeEnviar (t.m.master->id, mt->id), "envios em circulo bloqueados");
    t.m.tirarEnvio (c->id, fx->id); t.m.envio (0, mt->id, true)->nivel = 0.5f; mt->saidaFis = 0; t.m.master->saidaFis = -1; OK (perto (t.estavel(), 0.1f), "P.A. para matriz, em outra saida"); }
  { // compensacao por plugin
    Rig t (2); auto a = t.m.adicionar (Tipo::canal, "a"), b = t.m.adicionar (Tipo::canal, "b"); DE (t, a, 0); DE (t, b, 1); auto i = t.m.inserir (*a, std::make_unique<Lat> (200));
    auto onde = [&] { t.dc (0); t.estavel(); for (auto& x : t.in) x[0] = .1f; std::vector<int> v; for (int k = 0; k < 12; ++k) { t.bloco(); for (int j = 0; j < 64; ++j) if (std::abs (t.L[(size_t) j]) > 1e-6f) v.push_back (k * 64 + j); t.dc (0); } return v; };
    OK ((onde() == std::vector<int> { 200 }) && t.m.latenciaPlugins() == 200, "compensado: os dois canais chegam juntos");
    i->compensar = false; t.m.publicar(); OK ((onde() == std::vector<int> { 0, 200 }) && t.m.latenciaPlugins() == 0 && t.m.latenciaMaisLento() == 200 && t.m.latenciaDe (a->id) == 200, "sem compensar: o outro canal nao espera, este continua atrasado");
    auto g = t.m.inserir (*t.m.master, std::make_unique<Lat> (50)); g->compensar = false; t.m.publicar(); OK ((onde() == std::vector<int> { 50, 250 }) && t.m.latenciaPlugins() == 50 && t.m.latenciaMaisLento() == 250, "plugin no P.A. sempre conta: todo o som passa por ele");
    OK (t.m.noCaminhoMaisLento (a->id) && ! t.m.noCaminhoMaisLento (b->id), "acha o caminho mais lento"); i->ativo = g->ativo = false; t.m.publicar(); OK ((onde() == std::vector<int> { 0 }) && t.m.latenciaMaisLento() == 0, "plugin inativo nao gasta latencia"); }
  for (int modo = 0; modo < 3; ++modo) { Rig t (1); auto c = t.m.adicionar (Tipo::canal, "x"); DE (t, c, 0); auto i = t.m.inserir (*c, std::make_unique<Ruim> (modo));
    t.dc (0.2f); OK (perto (t.estavel(), 0.2f) && i->falhou, modo == 0 ? "plugin que solta NaN e isolado, som continua" : modo == 1 ? "plugin que estoura e isolado, som continua" : "plugin que lanca erro e isolado, som continua"); }
  { Rig t (1); auto c = t.m.adicionar (Tipo::canal, "x"); DE (t, c, 0); t.dc (0.5f); t.estavel(); float ant = t.L[63], salto = 0; c->fader = 0;
    for (int b = 0; b < 100; ++b) { t.bloco(); for (float x : t.L) { salto = std::max (salto, std::abs (x - ant)); ant = x; } } OK (salto < 0.004f, "mute/fader sem estalo"); }
  { // tela mexendo em tudo enquanto o audio roda
    Rig t (32); std::atomic<bool> fim { false }; std::atomic<int> maus { 0 }; t.dc (0.01f);
    std::thread a ([&] { while (! fim) { t.bloco(); for (float x : t.L) if (! std::isfinite (x)) maus++; } });
    std::mt19937 g (1); const char* seg = getenv ("SEG"); auto ate = std::chrono::steady_clock::now() + std::chrono::seconds (seg ? atoi (seg) : 8); int ops = 0;
    while (std::chrono::steady_clock::now() < ate) { ops++; auto& fs = t.m.faixas; int k = (int) (g() % 8); auto f = fs.empty() ? t.m.master : fs[g() % fs.size()];
      if (k == 0 && fs.size() < 40) { auto n = t.m.adicionar (g() % 3 ? Tipo::canal : g() % 2 ? Tipo::bus : g() % 2 ? Tipo::fx : Tipo::matriz, "n"); n->dcas = g() % 1024; DE (t, n, (int) (g() % 32)); }
      else if (k == 1 && fs.size() > 20) t.m.remover (f->id);
      else if (k == 2 && f->inserts.size() < 3) t.m.inserir (*f, std::make_unique<Lat> ((int) (g() % 500)));
      else if (k == 3 && ! f->inserts.empty()) t.m.tirarInsert (*f, f->inserts[0]);
      else if (k == 4 && ! fs.empty()) { int o = fs[g() % fs.size()]->id; if (g() % 2) t.m.definirSaida (f->id, o); else if (g() % 3) { if (auto e = t.m.envio (f->id, o, true)) e->nivel = 0.3f; } else t.m.tirarEnvio (f->id, o); }
      else if (k == 5) { f->mudo = ! f->mudo; f->solo = g() % 4 == 0; t.m.foneFis = g() % 2 ? 1 : -1; t.m.refazerSolo(); } else f->fader = (float) (g() % 100) / 100.f; }
    fim = true; a.join(); printf ("       %d mudancas com o audio rodando\n", ops); OK (maus == 0, "mudancas ao vivo sem som invalido"); }
  OK (alocou == 0, "thread de audio nunca alocou nem liberou memoria");
  { Rig t (64); auto b = t.m.adicionar (Tipo::bus, "b"); for (int i = 0; i < 64; ++i) { auto c = t.m.adicionar (Tipo::canal, "c"); DE (t, c, i); t.m.definirSaida (c->id, b->id); }
    t.dc (0.01f); auto t0 = std::chrono::steady_clock::now(); t.estavel (20000); double us = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count() / 20000;
    printf ("       64 canais, bloco de 64: %.1f us de 1333 us disponiveis (%.1f%%)\n", us, us / 13.33); }
  printf ("%d falha(s)\n", falhas); return falhas != 0;
}
