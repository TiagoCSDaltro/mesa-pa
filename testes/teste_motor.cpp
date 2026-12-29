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
  { // troca suave: 64 amostras por bloco, 48 kHz: 750 blocos = 1 s
    Rig t (2); auto a = t.m.adicionar (Tipo::canal, "a"), b = t.m.adicionar (Tipo::canal, "b"); DE (t, a, 0); DE (t, b, 1); auto entra = [&] (float x, float y) { for (auto& z : t.in[0]) z = x; for (auto& z : t.in[1]) z = y; };
    float salto = 0, ant = 0; bool sobe = true; auto anda = [&] (int nb) { for (int k = 0; k < nb; ++k) { t.bloco(); for (float x : t.L) { salto = std::max (salto, std::abs (x - ant)); if (x < ant - 1e-6f) sobe = false; ant = x; } } return ant; };
    entra (.5f, 0); a->fader = .25f; t.estavel(); ant = t.L[63]; t.m.niveis (1); a->fader = 1.f; const float seg = anda (300); OK (perto (seg, .125f), "segura o som enquanto a musica e montada"); t.m.niveis (2, 1.5f); salto = 0; sobe = true; const float meio = anda (560); const bool noMeio = meio > .2f && meio < .4f && a->vendo > .4f && a->vendo < .8f; const float quase = anda (540); OK (noMeio && quase < .5f && sobe && salto < 2e-5f, "volume desliza sem degrau"); OK (perto (anda (120), .5f) && a->vendo < 0, "chega no valor novo em 1,5 s");
    t.m.niveis (1); a->fader = .1f; t.m.niveis (2, 3.f); anda (300); a->mudo = true; OK (std::abs (anda (60)) < 1e-4f, "mute no meio da troca cala na hora"); a->mudo = false; OK (perto (anda (100), .05f), "e volta no valor novo");
    t.m.niveis (1); a->fader = 1.f; t.m.niveis (2, 3.f); anda (300); a->fader = .3f; salto = 0; OK (perto (anda (300), .15f) && salto < .002f, "mao no fader no meio da troca manda, sem degrau");
    entra (.3f, .2f); a->fader = 1.f; b->fader = 1.f; b->mudo = true; anda (400); t.m.niveis (1); a->mudo = true; b->mudo = false; t.m.niveis (2, 2.f); const float dep = anda (170); OK (dep > .2f + .15f && dep < .5f, "quem entra abre logo; quem sai ainda desce"); OK (perto (anda (1500), .2f), "no fim so quem canta");
    auto& d = *t.m.dca[0]; b->dcas = 1; anda (50); t.m.niveis (1); d.fader = .5f; t.m.niveis (2, 1.f); const float dm = anda (375); OK (dm > .11f && dm < .19f && perto (anda (450), .1f), "DCA da cena tambem desliza"); d.mudo = true; OK (std::abs (anda (60)) < 1e-4f, "mute do DCA continua na hora"); d.mudo = false;
    auto fx = t.m.adicionar (Tipo::fx, "f"); auto ev = t.m.envio (b->id, fx->id, true); ev->nivel = 1.f; ev->pre = true; anda (400); t.m.niveis (1); b->mudo = true; t.m.niveis (2, 1.f); salto = 0; anda (300); OK (ant > .1f && salto < .003f, "envio PRE nao corta antes da voz terminar de descer"); OK (std::abs (anda (900)) < 1e-4f, "e fecha junto no fim"); }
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
      else if (k == 5) { f->mudo = ! f->mudo; f->solo = g() % 4 == 0; t.m.foneFis = g() % 2 ? 1 : -1; t.m.refazerSolo(); if (g() % 3 == 0) t.m.niveis (1); t.m.niveis (2, .05f); } else f->fader = (float) (g() % 100) / 100.f; }
    fim = true; a.join(); printf ("       %d mudancas com o audio rodando\n", ops); OK (maus == 0, "mudancas ao vivo sem som invalido"); }
  { // limiter final, delay, saida propria de grupo e alinhamento
    Rig t (1); auto c = t.m.adicionar (Tipo::canal, "c"); DE (t, c, 0); auto& P = *t.m.master; t.dc (.9f); P.fader = 3.f; OK (perto (t.estavel(), 2.7f), "sem limiter passa como veio"); P.limLig = true; P.limDb = -1.f; const float teto = std::pow (10.f, -1.f / 20); float mx = 0; std::mt19937 g (2); for (int b = 0; b < 3000; ++b) { for (auto& x : t.in[0]) x = ((float) (g() % 2000) / 1000.f - 1) * (b % 7 ? .3f : 1.2f); t.bloco(); for (int i = 0; i < 64; ++i) mx = std::max ({ mx, std::abs (t.L[(size_t) i]), std::abs (t.R[(size_t) i]) }); }
    OK (mx <= teto + 1e-6f && mx > teto * .98f && P.limGr < .5f, "limiter final nunca passa do teto"); P.fader = 1.f; t.dc (.5f); OK (t.estavel (4000) == .5f, "abaixo do teto o limiter nao toca no som");
    auto impulso = [&] (float* o) { t.dc (0); t.estavel(); for (auto& x : t.in) x[0] = .1f; int pos = -1; for (int k = 0; k < 40; ++k) { t.bloco(); for (int j = 0; j < 64; ++j) if (std::abs (o[j]) > 1e-6f && pos < 0) pos = k * 64 + j; t.dc (0); } return pos; };
    t.m.definirAtraso (*c, 10); OK (impulso (t.L.data()) == 480, "delay de entrada do canal: 10 ms = 480 amostras"); t.m.definirAtraso (*c, 0); t.m.definirAtraso (P, 5); OK (impulso (t.L.data()) == 240, "delay de saida"); t.m.definirAtraso (P, 0);
    auto b = t.m.adicionar (Tipo::bus, "sub"); t.m.envio (c->id, b->id, true)->nivel = 1.f; t.m.definirSaida (b->id, -1); P.saidaFis = 0; b->saidaFis = 1; t.m.inserir (P, std::make_unique<Lat> (300)); std::vector<float> f1 (64), f2 (64);
    auto sub = [&] { const float* e[1] { t.in[0].data() }; float* o[3] { t.L.data(), f1.data(), f2.data() }; t.dc (0); for (int k = 0; k < 400; ++k) t.m.processar (e, 1, o, 3, 64); t.in[0][0] = .1f; int a = -1, d = -1; for (int k = 0; k < 20; ++k) { noAudio = true; t.m.processar (e, 1, o, 3, 64); noAudio = false; for (int j = 0; j < 64; ++j) { if (std::abs (f2[(size_t) j]) > 1e-6f && a < 0) a = k * 64 + j; if (std::abs (t.L[(size_t) j]) > 1e-6f && d < 0) d = k * 64 + j; } t.dc (0); } return std::pair<int, int> { a, d }; };
    OK ((sub() == std::pair<int, int> { 0, 300 }), "grupo sai direto por uma saida da placa"); t.m.definirAlinhar (*b, true); OK ((sub() == std::pair<int, int> { 300, 300 }), "saida do grupo alinhada com o P.A."); }
  { // side chain
    struct Cop : Processador { void preparar (double, int) override {} void processar (float*, float*, int) override {} void comChave (float* l, float* r, int n, const float* a, const float* b) override { std::copy_n (a, n, l); std::copy_n (b, n, r); } int latencia() const override { return 0; } };
    Rig t (2); auto a = t.m.adicionar (Tipo::canal, "baixo"), b = t.m.adicionar (Tipo::canal, "bumbo"), g = t.m.adicionar (Tipo::bus, "g"); DE (t, a, 0); DE (t, b, 1); for (float& x : t.in[0]) x = .1f; for (float& x : t.in[1]) x = .03f; b->fader = 0.f; t.m.inserir (*a, std::make_unique<Lat> (90)); auto i = t.m.inserir (*a, std::make_unique<Cop>());
    OK (perto (t.estavel(), .1f), "sem chave o plugin nao recebe nada"); OK (t.m.definirChave (*a, i, b->id) && perto (t.estavel(), .03f), "chave de outro canal, mesmo com o fader dele fechado");
    t.dc (0); t.estavel(); t.in[1][0] = .5f; int pos = -1; for (int k = 0; k < 6; ++k) { t.bloco(); for (int j = 0; j < 64; ++j) if (std::abs (t.L[(size_t) j]) > 1e-6f && pos < 0) pos = k * 64 + j; t.dc (0); } OK (pos == 90, "a chave chega junto com o som do canal");
    t.m.definirSaida (b->id, g->id); b->fader = 1.f; t.m.definirSaida (g->id, -1); OK (t.m.definirChave (*a, i, g->id), "chave de grupo"); t.dc (.02f); OK (perto (t.estavel(), .02f), "grupo comanda o plugin"); OK (! t.m.podeSair (a->id, g->id) && ! t.m.podeEnviar (a->id, g->id), "chave nao deixa fechar circulo"); auto j = t.m.inserir (*b, std::make_unique<Cop>()); OK (! t.m.definirChave (*b, j, g->id), "chave em circulo recusada"); t.m.remover (g->id); OK (i->chave == -1, "apagar a fonte solta a chave"); }
  { // basico
    auto ganhoEm = [] (Basico& b, double f) { b.preparar (48000); double e = 0, s = 0; float l[64], r[64]; for (int k = 0, t = 0; k < 1500; ++k) { for (int i = 0; i < 64; ++i, ++t) l[i] = r[i] = .1f * (float) std::sin (6.283185307 * f * t / 48000); if (k > 700) for (float x : l) e += x * x; b.processar (l, r, 64, 48000); if (k > 700) for (float x : l) s += x * x; } return 10 * std::log10 (s / e); };
    Basico b; float l[64], r[64]; for (int i = 0; i < 64; ++i) l[i] = r[i] = .3f; b.processar (l, r, 64, 48000); OK (l[63] == .3f, "basico desligado: som intacto");
    b.por (Basico::hpf, 1); b.por (Basico::hpfF, 100); OK (ganhoEm (b, 50) < -22 && std::abs (ganhoEm (b, 1000)) < .1 && std::abs (ganhoEm (b, 100) + 3) < .3, "corte de graves 24 dB por oitava"); b.zerar();
    b.por (Basico::eq, 1); b.por (Basico::g2, 6); b.por (Basico::f2, 1000); b.por (Basico::g1, -8); b.por (Basico::f1, 100); b.por (Basico::g4, 5); OK (std::abs (ganhoEm (b, 1000) - 6) < .3 && std::abs (ganhoEm (b, 25) + 8) < .8 && std::abs (ganhoEm (b, 18000) - 5) < .8, "equalizador: sino, graves e agudos");
    { std::array<Basico::Filtro, 4> e; float v[Basico::total]; for (size_t i = 0; i < Basico::total; ++i) v[i] = b.p[i]; Basico::montar (e, v, 48000); double soma = 0; for (auto& f : e) soma += f.resposta (300, 48000); OK (std::abs (soma - ganhoEm (b, 300)) < .1, "curva desenhada = som"); } b.zerar();
    b.por (Basico::comp, 1); b.por (Basico::compT, -30); b.por (Basico::compR, 4); b.por (Basico::compA, 1); b.por (Basico::compS, 1000); const double q = ganhoEm (b, 1000); OK (q < -6.3 && q > -7.8, "compressor 4:1, 10 dB acima"); b.por (Basico::compG, 7); OK (std::abs (ganhoEm (b, 1000) - q - 7) < .2, "ganho do compressor"); b.zerar();
    b.por (Basico::gate, 1); b.por (Basico::gateT, -10); b.por (Basico::gateR, 30); OK (std::abs (ganhoEm (b, 1000) + 30) < .5, "gate fecha"); b.por (Basico::gateT, -40); OK (std::abs (ganhoEm (b, 1000)) < .01, "gate aberto nao mexe no som"); }
  { // varios nucleos: mesmo som, amostra por amostra
    auto monta = [] (Rig& t) { std::mt19937 g (9); std::vector<FaixaPtr> bs; for (int i = 0; i < 6; ++i) bs.push_back (t.m.adicionar (Tipo::bus, "b")); auto fx = t.m.adicionar (Tipo::fx, "f"); for (int i = 0; i < 5; ++i) if (i % 2) t.m.definirSaida (bs[(size_t) i]->id, bs[(size_t) i + 1]->id);
      for (int i = 0; i < 24; ++i) { auto c = t.m.adicionar (Tipo::canal, "c"); DE (t, c, i); c->pan = (float) (g() % 100) / 50.f - 1; c->fader = .1f + (float) (g() % 100) / 100.f; t.m.definirSaida (c->id, bs[g() % 6]->id); t.m.envio (c->id, fx->id, true)->nivel = .2f; if (auto e = t.m.envio (c->id, bs[g() % 6]->id, true)) e->nivel = .4f; for (int k = 0; k < (int) (g() % 3); ++k) t.m.inserir (*c, std::make_unique<Lat> ((int) (g() % 400))); c->basico.por (Basico::hpf, 1); }
      for (auto& b : bs) t.m.inserir (*b, std::make_unique<Lat> ((int) (g() % 200))); t.m.inserir (*t.m.master, std::make_unique<Lat> (64)); };
    Rig a (24), b (24); monta (a); monta (b); b.m.sempre = true; b.m.ajudantes = 3; std::atomic<bool> fim { false }; std::vector<std::thread> v; for (int k = 0; k < 3; ++k) v.emplace_back ([&, k] { noAudio = true; for (;;) { b.m.sinais[(size_t) k].esperar(); if (fim) break; b.m.ajudar (k); } noAudio = false; });
    std::mt19937 g (4); int dif = 0; const char* sg = getenv ("SEG"); const int nb = sg ? 6000 : 20000; for (int k = 0; k < nb; ++k) { for (size_t c = 0; c < 24; ++c) for (size_t i = 0; i < 64; ++i) a.in[c][i] = b.in[c][i] = (float) (g() % 2001) / 10000.f - .1f; a.bloco(); b.bloco(); for (size_t i = 0; i < 64; ++i) dif += a.L[i] != b.L[i] || a.R[i] != b.R[i]; if (k % 500 == 250) { auto mexe = [k] (Rig& t) { auto f = t.m.faixas[(size_t) (7 + k / 500 % 20)]; f->mudo = ! f->mudo; t.m.publicar(); }; mexe (a); mexe (b); } }
    OK (b.m.dividindo() && ! a.m.dividindo() && dif == 0, "4 nucleos: som identico ao de 1 nucleo"); fim = true; for (auto& s : b.m.sinais) s.avisar(); for (auto& x : v) x.join(); }
  OK (alocou == 0, "thread de audio nunca alocou nem liberou memoria");
  { Rig t (64); auto b = t.m.adicionar (Tipo::bus, "b"); for (int i = 0; i < 64; ++i) { auto c = t.m.adicionar (Tipo::canal, "c"); DE (t, c, i); t.m.definirSaida (c->id, b->id); }
    t.dc (0.01f); auto t0 = std::chrono::steady_clock::now(); t.estavel (20000); double us = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count() / 20000;
    printf ("       64 canais, bloco de 64: %.1f us de 1333 us disponiveis (%.1f%%)\n", us, us / 13.33); }
  printf ("%d falha(s)\n", falhas); return falhas != 0;
}
