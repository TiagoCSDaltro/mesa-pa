// Superficie de faders. Dois modos: Mackie Control (MCU), com motor e visor (modo DAW da Wing, X-Touch...), e "ensinado", para qualquer controlador MIDI, com cabo ou Bluetooth.
// A mesa manda na posicao: ao ligar, os faders fisicos vao para onde a mesa esta, nunca o contrario. Incluido por Mesa.h.
#pragma once
inline double faderParaDb (double p) { return p <= 0 ? -90 : p < .25 ? -90 + 50 * p / .25 : p < .5 ? -40 + 20 * (p - .25) / .25 : p < .75 ? -20 + 20 * (p - .5) / .25 : 10 * (p - .75) / .25; }
inline double dbParaFader (double d) { return d <= -90 ? 0 : d < -40 ? .25 * (d + 90) / 50 : d < -20 ? .25 + .25 * (d + 40) / 20 : d < 0 ? .5 + .25 * (d + 20) / 20 : .75 + .25 * d / 10; }
inline float ganho (double db) { return db <= -89.9 ? 0.f : (float) J::Decibels::decibelsToGain (db); }
inline double emDb (float g) { return J::Decibels::gainToDecibels ((double) g, -90.0); }

struct Superficie : J::AsyncUpdater
{
    static constexpr int kSec = 4, kF = 8; enum Fonte { tela = -1, escolhidas = -2 };
    enum Modo { mackie, ensinado }; enum Fun { fFader, fMudo, fSolo, fGiro, fBanco, kFuns };
    struct Liga { int tipo = 0, canal = 1, num = 0, fun = 0, col = 0; bool rel = false; bool mesma (const Liga& o) const { return tipo == o.tipo && canal == o.canal && num == o.num; } };      // tipo: 0 CC, 1 nota, 2 pitch bend
    using Perfil = std::vector<Liga>; std::map<J::String, Perfil> perfis; std::function<void()> guardarPerfis; std::function<bool()> querTudo; std::function<void (const J::MidiMessage&)> resto;      // resto: o que a superficie nao usa vai para o MIDI comum (atalhos, cenas)
    struct Secao { J::String nome, chave; int fonte = 0, modo = mackie; std::array<int, kF> ids { -1, -1, -1, -1, -1, -1, -1, -1 }; bool usada() const { return nome.isNotEmpty(); } bool operator== (const Secao& o) const { return nome == o.nome && chave == o.chave && modo == o.modo && fonte == o.fonte && ids == o.ids; } };
    struct Fita { int id = -2, pos = -1, mudo = -1, solo = -1, sel = -1, pan = -1, nivel = -1; J::uint32 mexeu = 0, surdo = 0, tToque = 0; bool toque = false, devo = false, pego = false; float ult = -1; J::String cima, baixo; };
    struct Porta : J::MidiInputCallback { Superficie& s; int n; std::unique_ptr<J::MidiInput> e; std::unique_ptr<J::MidiOutput> o; Porta (Superficie& x, int k) : s (x), n (k) {} void handleIncomingMidiMessage (J::MidiInput*, const J::MidiMessage& m) override { { const J::ScopedLock l (s.tr); if (s.fila.size() < 4096) s.fila.push_back ({ n, m }); } s.triggerAsyncUpdate(); } };
    bool ligada = false, comMaster = false; std::array<Secao, kSec> secoes; std::map<int, int> rolou;      // rolou: quanto cada lista andou pelos botoes BANK
    std::function<std::vector<int> (int)> lista; std::function<FaixaPtr (int)> achar; std::function<J::String (const Faixa&)> nomeDe; std::function<void (int)> aoMexer, aoSelecionar, aoAtalho; std::function<void (const FaixaPtr&)> aoSolo; std::function<int()> qualAberta; std::function<void (int, const J::MidiMessage&)> espia;      // espia: testes
    std::array<std::array<Fita, kF + 1>, kSec> fitas; std::array<J::uint32, kSec> viva {}; J::uint32 tProcura = 0, tNivel = 0;
    ~Superficie() override { cancelPendingUpdate(); fechar(); }

    void por (bool s) { ligada = s; fechar(); if (s) procurar(); }
    void mudou() { fechar(); if (ligada) procurar(); }
    void fechar() { for (auto& p : portas) { if (p && p->e) p->e->stop(); p.reset(); } zerar(); }
    void zerar() { for (auto& s : fitas) for (auto& f : s) f = {}; }
    bool aberta (int s) const { return espia || (portas[(size_t) s] && portas[(size_t) s]->e && (portas[(size_t) s]->o || secoes[(size_t) s].modo == ensinado)); }
    static J::StringArray aparelhos() { J::StringArray a; for (auto& d : J::MidiInput::getAvailableDevices()) a.add (d.name); return a; }
    std::set<J::String> meus() const { std::set<J::String> v; if (ligada) for (auto& s : secoes) if (s.usada()) v.insert (s.nome); return v; }      // o MIDI comum nao abre estes
    void procurar()                                  // liga o que for conectado depois e solta o que sumiu
    {
        if (! ligada || espia) return; const auto es = J::MidiInput::getAvailableDevices(), os = J::MidiOutput::getAvailableDevices();
        for (int k = 0; k < kSec; ++k)
        {
            auto& s = secoes[(size_t) k]; auto& p = portas[(size_t) k]; if (p && p->e) { bool tem = false; for (auto& d : es) tem |= d.identifier == p->e->getIdentifier(); if (! tem) p.reset(); } if (! s.usada() || p) continue;
            const J::MidiDeviceInfo* e = nullptr; int ordem = 0; for (auto& d : es) if (s.chave.isNotEmpty() && d.identifier == s.chave) e = &d; if (! e) for (auto& d : es) if (d.name == s.nome) { e = &d; break; } if (! e) continue;
            for (auto& d : es) { if (&d == e) break; ordem += d.name == e->name; } const J::MidiDeviceInfo* o = nullptr; int q = 0; for (auto& d : os) if (d.name == e->name) { o = &d; if (q++ == ordem) break; } if (! o && s.modo == mackie) continue;      // dois aparelhos com o mesmo nome: o primeiro com o primeiro
            auto n = std::make_unique<Porta> (*this, k); if (o) n->o = J::MidiOutput::openDevice (o->identifier); n->e = J::MidiInput::openDevice (e->identifier, n.get()); if ((! n->o && s.modo == mackie) || ! n->e) continue; for (auto& f : fitas[(size_t) k]) { f = {}; f.surdo = J::Time::getMillisecondCounter() + 600; } p = std::move (n); p->e->start();
        }
    }
    J::StringArray faltando() const { J::StringArray v; if (ligada && ! espia) for (int k = 0; k < kSec; ++k) if (secoes[(size_t) k].usada() && ! aberta (k)) v.add (secoes[(size_t) k].nome); return v; }

    // Que faixa esta no fader c da secao s. Secoes seguidas com a mesma lista continuam uma da outra (1-8, 9-16...).
    int idEm (int s, int c) const
    {
        const auto& x = secoes[(size_t) s]; if (! x.usada()) return -1; if (c == kF) return s == primeira() && comMaster ? 0 : -1; if (x.fonte == escolhidas) return x.ids[(size_t) c]; if (! lista) return -1; const auto l = lista (x.fonte); int antes = 0; for (int k = 0; k < s; ++k) if (secoes[(size_t) k].usada() && secoes[(size_t) k].fonte == x.fonte) ++antes;
        const auto r = rolou.find (x.fonte); const int i = antes * kF + c + (r == rolou.end() ? 0 : r->second); return i >= 0 && i < (int) l.size() ? l[(size_t) i] : -1;
    }
    int primeira() const { for (int k = 0; k < kSec; ++k) if (secoes[(size_t) k].usada()) return k; return -1; }
    void rolar (int d)                               // BANK e CHANNEL: andam em todas as listas que nao cabem inteiras
    {
        std::map<int, int> n; for (auto& s : secoes) if (s.usada() && s.fonte != escolhidas) ++n[s.fonte]; for (auto [f, q] : n) { const int cabe = q * kF, tem = lista ? (int) lista (f).size() : 0; auto& r = rolou[f]; r = J::jlimit (0, std::max (0, tem - cabe + (d == 1 || d == -1 ? 0 : kF - 1)) / (d == 1 || d == -1 ? 1 : kF) * (d == 1 || d == -1 ? 1 : kF), r + d); }
    }
    FaixaPtr faixa (int s, int c) const { const int i = idEm (s, c); auto f = i >= 0 && achar ? achar (i) : nullptr; return f && ! f->oculta ? f : nullptr; }

    void handleAsyncUpdate() override { std::vector<std::pair<int, J::MidiMessage>> v; { const J::ScopedLock l (tr); v.swap (fila); } for (auto& [s, m] : v) chegou (s, m, J::Time::getMillisecondCounter()); }
    void chegou (int s, const J::MidiMessage& m, J::uint32 t)
    {
        if (s < 0 || s >= kSec) return; viva[(size_t) s] = t; if (licao.sec == s) { aula (m); return; } if (querTudo && querTudo()) { if (resto) resto (m); return; } if (secoes[(size_t) s].modo == ensinado) { chegouEnsinado (s, m, t); return; } if (m.isPitchWheel())
        {
            const int c = m.getChannel() - 1; if (c > kF) return; auto& x = fitas[(size_t) s][(size_t) c]; const int v = m.getPitchWheelValue(); auto f = faixa (s, c);
            if (! f || x.id != f->id) { x.devo = true; x.mexeu = t; return; }                                       // fader sem dono, ou a lista acabou de trocar: volta para o lugar
            if (! x.toque && t < x.surdo) { if (std::abs (v - x.pos) > 200) { x.devo = true; x.mexeu = t; } return; }      // e o motor andando, nao a mao
            x.mexeu = t; x.tToque = t; x.pos = v; x.devo = true; f->fader = ganho (faderParaDb (v >= 16320 ? 1.0 : v < 24 ? 0.0 : v / 16383.0)); if (aoMexer) aoMexer (f->id); return;
        }
        if (m.isNoteOnOrOff())
        {
            const int n = m.getNoteNumber(); const bool on = m.isNoteOn(); if (n >= 104 && n <= 104 + kF) { auto& x = fitas[(size_t) s][(size_t) (n - 104)]; x.toque = on; x.tToque = t; if (! on) x.mexeu = t; return; } if (! on) return;
            if (n < 40) { const int c = n % 8, q = n / 8; auto f = faixa (s, c); if (! f) return; if (q == 1) { if (aoSolo && f->tipo != Tipo::master && f->tipo != Tipo::matriz) aoSolo (f); } else if (q == 2) { f->mudo = ! f->mudo; if (aoMexer) aoMexer (f->id); } else if (q == 3) { if (aoSelecionar) aoSelecionar (f->id); } else if (q == 4) { f->pan = 0.f; if (aoMexer) aoMexer (f->id); } return; }      // REC (q = 0) nao faz nada
            if (n == 46 || n == 47) rolar (n == 46 ? -kF : kF); else if (n == 48 || n == 49) rolar (n == 48 ? -1 : 1); else if (n >= 54 && n <= 61 && aoAtalho) aoAtalho (n - 54); else if (n > 61 && resto) resto (m); return;
        }
        if (m.isController() && m.getControllerNumber() >= 16 && m.getControllerNumber() < 24) if (auto f = faixa (s, m.getControllerNumber() - 16); f && f->tipo != Tipo::dca) { const int v = m.getControllerValue(), d = (v & 63) * (v & 64 ? -1 : 1); f->pan = J::jlimit (-1.f, 1.f, f->pan + (float) d * .02f); if (std::abs (f->pan) < .009f) f->pan = 0.f; if (aoMexer) aoMexer (f->id); }
    }

    // -------- controlador ensinado --------
    static bool ler1 (const J::MidiMessage& m, Liga& l, float& v)
    {
        l.canal = std::max (1, m.getChannel()); if (m.isController()) { l.tipo = 0; l.num = m.getControllerNumber(); v = (float) m.getControllerValue() / 127.f; } else if (m.isNoteOnOrOff()) { l.tipo = 1; l.num = m.getNoteNumber(); v = m.isNoteOn() ? std::max (.01f, m.getFloatVelocity()) : 0.f; } else if (m.isPitchWheel()) { l.tipo = 2; l.num = 0; v = (float) m.getPitchWheelValue() / 16383.f; if (v > .995f) v = 1.f; } else return false; return true;
    }
    static int passoRel (int v) { return v == 0 || v == 64 ? 0 : v < 64 ? v : v >= 96 ? v - 128 : 64 - v; }      // giratorio sem fim: 1 = direita; 127 ou 65 = esquerda
    static Perfil deFabrica (const J::String& n)     // so o que e padrao conhecido do fabricante
    {
        Perfil p; if (n.containsIgnoreCase ("nanoKONTROL2")) for (int c = 0; c < kF; ++c) { p.push_back ({ 0, 1, c, fFader, c }); p.push_back ({ 0, 1, 16 + c, fGiro, c }); p.push_back ({ 0, 1, 32 + c, fSolo, c }); p.push_back ({ 0, 1, 48 + c, fMudo, c }); } if (p.size()) { p.push_back ({ 0, 1, 58, fBanco, 0 }); p.push_back ({ 0, 1, 59, fBanco, 1 }); } return p;
    }
    Perfil perfilDe (const J::String& n) const { const auto p = perfis.find (n); return p != perfis.end() ? p->second : deFabrica (n); }
    static int modoPara (const J::String& n) { const auto q = n.toLowerCase(); return q.contains ("wing") || (q.contains ("x-touch") && ! q.contains ("mini") && ! q.contains ("compact")) || q.contains ("mackie") || q.contains ("mcu") ? mackie : ensinado; }
    void chegouEnsinado (int s, const J::MidiMessage& m, J::uint32 t)
    {
        Liga k; float v = 0; if (! ler1 (m, k, v)) return; const auto& p = perfilDe (secoes[(size_t) s].nome); auto q = std::find_if (p.begin(), p.end(), [&] (auto& z) { return z.mesma (k); }); if (q == p.end()) { if (resto) resto (m); return; } if (q->col < 0 || q->col > kF) return;
        if (q->fun == fBanco) { if (v > .3f) rolar (q->col ? kF : -kF); return; } auto& x = fitas[(size_t) s][(size_t) q->col]; auto f = faixa (s, q->col); x.tToque = t; if (! f || x.id != f->id) return;
        if (q->fun == fFader)      // sem motor, o fader fisico pode estar em outro lugar: so assume quando cruza a posicao da tela. Com motor, ele ja vem para o lugar.
        {
            const float at = (float) dbParaFader (emDb (f->fader)); if (x.pego && std::abs (at - x.ult) > .02f) x.pego = false; if (! x.pego) x.pego = std::abs (v - at) < .03f || (x.ult >= 0 && (x.ult - at) * (v - at) <= 0); x.ult = v; if (! x.pego) return; x.mexeu = t; f->fader = ganho (faderParaDb (v)); x.ult = (float) dbParaFader (emDb (f->fader)); x.pos = J::roundToInt (v * 127);
        }
        else if (q->fun == fGiro) { if (f->tipo == Tipo::dca) return; if (q->rel) f->pan = J::jlimit (-1.f, 1.f, f->pan + (float) passoRel (m.isController() ? m.getControllerValue() : 0) * .02f); else f->pan = std::abs (v - .5f) < .012f ? 0.f : v * 2 - 1; if (std::abs (f->pan) < .009f) f->pan = 0.f; }
        else if (v > 0.f && v >= (k.tipo == 0 ? .3f : 0.f)) { if (q->fun == fMudo) f->mudo = ! f->mudo; else { if (aoSolo && f->tipo != Tipo::master && f->tipo != Tipo::matriz) aoSolo (f); return; } } else return;
        if (aoMexer) aoMexer (f->id);
    }
    void passoEnsinado (int s, J::uint32 t)          // devolve posicao e luz: motor e LED de quem tem acompanham; quem nao tem ignora
    {
        const auto p = perfilDe (secoes[(size_t) s].nome); for (int c = 0; c <= kF; ++c) { auto& x = fitas[(size_t) s][(size_t) c]; auto f = faixa (s, c); const int id = f ? f->id : -1; if (x.id != id) { x = {}; x.id = id; } }
        for (auto& l : p)
        {
            if (l.col < 0 || l.col > kF || l.fun == fBanco || l.fun == fGiro) continue; auto& x = fitas[(size_t) s][(size_t) l.col]; auto f = faixa (s, l.col); int v; int* vi; if (l.fun == fFader) { if (x.mexeu && t - x.mexeu < 400) continue; v = f ? J::roundToInt (dbParaFader (emDb (f->fader)) * 127) : 0; vi = &x.pos; } else { v = f && (l.fun == fMudo ? f->mudo.load() : f->solo.load()) ? 127 : 0; vi = l.fun == fMudo ? &x.mudo : &x.solo; } if (*vi == v) continue; *vi = v;
            manda (s, l.tipo == 0 ? J::MidiMessage (0xb0 | (l.canal - 1), l.num, v) : l.tipo == 1 ? J::MidiMessage (0x90 | (l.canal - 1), l.num, v) : J::MidiMessage::pitchWheel (l.canal, v * 129));
        }
    }
    struct Licao { int sec = -1, fun = 0; Perfil p; std::map<std::array<int, 3>, std::vector<float>> visto; } licao;      // ensinar: um passo por funcao, na ordem em que a pessoa mexe
    static int quantos (int fun) { return fun == fBanco ? 2 : fun == fFader ? kF + 1 : kF; }
    int feitos() const { int n = 0; for (auto& l : licao.p) n += l.fun == licao.fun; return n; }
    void ensinar (int s) { licao = {}; licao.sec = s; }
    bool avancar() { licao.visto.clear(); if (++licao.fun < kFuns) return true; const auto n = secoes[(size_t) licao.sec].nome; if (! licao.p.empty()) { perfis[n] = licao.p; if (guardarPerfis) guardarPerfis(); } licao = {}; zerar(); return false; }
    void cancelarAula() { licao = {}; }
    void aula (const J::MidiMessage& m)
    {
        Liga k; float v = 0; if (! ler1 (m, k, v)) return; for (auto& l : licao.p) if (l.mesma (k)) return; const int n = feitos(); if (n >= quantos (licao.fun)) return; k.fun = licao.fun; k.col = n; const bool corre = k.fun == fFader || k.fun == fGiro;
        if (! corre) { if (v > .3f || (k.tipo == 1 && v > 0)) licao.p.push_back (k); return; } if (k.tipo == 1) return; auto& h = licao.visto[{ k.tipo, k.canal, k.num }]; h.push_back (v);
        if (k.fun == fGiro && k.tipo == 0 && h.size() >= 3) { const auto z = h.size(); const int c = J::roundToInt (v * 127); if (h[z - 1] == h[z - 2] && h[z - 2] == h[z - 3] && c != 0 && c != 127 + 1 && (c < 16 || c > 111 || (c > 64 && c < 80))) { k.rel = true; licao.p.push_back (k); return; } }      // o mesmo numero repetido: giratorio sem fim
        const auto [a, b] = std::minmax_element (h.begin(), h.end()); if (h.size() >= 3 && *b - *a > .12f) licao.p.push_back (k);
    }
    void lerPerfis (const J::File& a) { perfis.clear(); if (auto x = J::parseXML (a)) for (auto* e : x->getChildWithTagNameIterator ("C")) { Perfil p; for (auto* q : e->getChildWithTagNameIterator ("L")) { Liga l; l.tipo = J::jlimit (0, 2, q->getIntAttribute ("t")); l.canal = J::jlimit (1, 16, q->getIntAttribute ("c", 1)); l.num = J::jlimit (0, 127, q->getIntAttribute ("n")); l.fun = J::jlimit (0, (int) kFuns - 1, q->getIntAttribute ("f")); l.col = J::jlimit (0, kF, q->getIntAttribute ("k")); l.rel = q->getBoolAttribute ("r"); p.push_back (l); } if (p.size()) perfis[e->getStringAttribute ("nome")] = p; } }
    std::unique_ptr<J::XmlElement> xmlPerfis() const { auto x = std::make_unique<J::XmlElement> ("CONTROLADORES"); for (auto& [n, p] : perfis) { auto* e = x->createNewChildElement ("C"); e->setAttribute ("nome", n); for (auto& l : p) { auto* q = e->createNewChildElement ("L"); q->setAttribute ("t", l.tipo); q->setAttribute ("c", l.canal); q->setAttribute ("n", l.num); q->setAttribute ("f", l.fun); q->setAttribute ("k", l.col); if (l.rel) q->setAttribute ("r", 1); } } return x; }

    static J::String curto (const J::String& q)     // cabe em 6 letras, sem acento
    {
        auto n = q.contains (": ") ? q.fromFirstOccurrenceOf (": ", false, false) : q; const auto com = J::String::fromUTF8 ("áàâãäéêèëíìîïóòôõöúùûüçñÁÀÂÃÄÉÊÈËÍÌÎÏÓÒÔÕÖÚÙÛÜÇÑ"), sem = J::String ("aaaaaeeeeiiiiooooouuuucnAAAAAEEEEIIIIOOOOOUUUUCN"); J::String o; for (auto c : n) { const int i = com.indexOfChar (c); if (i >= 0) c = sem[i]; if (c >= 32 && c < 127) o += J::String::charToString (c); }
        o = o.trim(); if (o.length() > 6) o = o.removeCharacters (" "); for (int i = o.length() - 1; i > 0 && o.length() > 6; --i) if (J::String ("aeiou").containsChar (o[i])) o = o.substring (0, i) + o.substring (i + 1); return o.substring (0, 6);
    }
    void passo (J::uint32 t)                         // na linha da tela, 30 vezes por segundo
    {
        if (! ligada) return; if (t - tProcura > 1500) { tProcura = t; procurar(); } const bool nv = t - tNivel > 60; if (nv) tNivel = t; const int ab = qualAberta ? qualAberta() : -1;
        for (int s = 0; s < kSec; ++s)
        {
            if (! secoes[(size_t) s].usada() || ! aberta (s)) continue; if (secoes[(size_t) s].modo == ensinado) { passoEnsinado (s, t); continue; } for (int c = 0; c <= kF; ++c)
            {
                if (c == kF && (s != primeira() || ! comMaster)) continue; auto& x = fitas[(size_t) s][(size_t) c]; auto f = faixa (s, c); const int id = f ? f->id : -1; if (x.id != id) { const bool q = x.toque; const auto sd = x.surdo; x = {}; x.id = id; x.toque = q; x.tToque = t; x.surdo = std::max (sd, t + 400); } if (x.toque && t - x.tToque > 10000) x.toque = false;      // "soltou" que se perdeu
                const int p = f ? J::jlimit (0, 16383, J::roundToInt (dbParaFader (emDb (f->fader)) * 16383)) : 0; if (! x.toque && (! x.mexeu || t - x.mexeu > 250) && (x.devo || x.pos < 0 || std::abs (p - x.pos) > 8)) { if (std::abs (p - x.pos) > 100) x.surdo = t + 350; x.pos = p; x.devo = false; x.mexeu = 0; manda (s, J::MidiMessage::pitchWheel (c + 1, p)); }
                if (c == kF) continue; auto luz = [&] (int& v, int nota, bool on) { if (v != (int) on) { v = on; manda (s, J::MidiMessage (0x90, nota + c, on ? 127 : 0)); } }; luz (x.solo, 8, f && f->solo); luz (x.mudo, 16, f && f->mudo); luz (x.sel, 24, f && id == ab);
                const int pn = ! f || f->tipo == Tipo::dca ? 0 : 0x10 | (1 + J::roundToInt ((f->pan + 1) * 5)); if (pn != x.pan) { x.pan = pn; manda (s, J::MidiMessage (0xb0, 48 + c, pn)); }
                const auto a = f ? curto (nomeDe ? nomeDe (*f) : J::String (id)) : J::String(); const double db = f ? emDb (f->fader) : 0; const auto b = ! f ? J::String() : f->mudo ? J::String ("MUTE") : db <= -89.9 ? J::String ("-oo") : (db > 0.05 ? "+" : "") + J::String (std::abs (db) < .05 ? 0.0 : db, 1); if (a != x.cima) { x.cima = a; texto (s, c, a); } if (b != x.baixo) { x.baixo = b; texto (s, 56 / 7 + c, b); }
                if (nv) { const float v = f ? std::max (f->vis[2], f->vis[3]) : 0.f; const double d = emDb (v); const int n = d >= -.1 ? 13 : d >= -60 ? 1 + (int) ((d + 60) / 5) : 0; if (n > 0 || x.nivel > 0) manda (s, J::MidiMessage (0xd0, c << 4 | n)); x.nivel = n; }
            }
        }
    }
    void reenviar() { zerar(); }
    void trocarIds (std::function<int (int)> outro) { for (auto& s : secoes) for (int& i : s.ids) i = outro (i); }
    void acharWing()                                 // portas da Wing: 1 a 3 sao os faders; a ultima e o controle comum
    {
        J::StringArray w; for (auto& n : aparelhos()) if (n.containsIgnoreCase ("wing")) w.addIfNotAlreadyThere (n); w.sortNatural(); while (w.size() > 3) w.remove (w.size() - 1); if (w.isEmpty()) return; for (int k = 0; k < kSec; ++k) { auto& s = secoes[(size_t) k]; s.nome = k < w.size() ? w[k] : J::String(); s.chave = {}; s.modo = mackie; } mudou();
    }
    void guardar (J::XmlElement& x) const { bool tem = ligada || comMaster; for (auto& s : secoes) tem |= s.usada(); if (! tem) return; auto* e = x.createNewChildElement ("SUPERFICIE"); e->setAttribute ("ligada", ligada); e->setAttribute ("master", comMaster); for (int k = 0; k < kSec; ++k) if (auto& s = secoes[(size_t) k]; s.usada()) { auto* q = e->createNewChildElement ("S"); q->setAttribute ("k", k); q->setAttribute ("nome", s.nome); q->setAttribute ("chave", s.chave); q->setAttribute ("fonte", s.fonte); if (s.modo) q->setAttribute ("modo", s.modo); if (s.fonte == escolhidas) { J::StringArray v; for (int i : s.ids) v.add (J::String (i)); q->setAttribute ("ids", v.joinIntoString (" ")); } } }
    void ler (const J::XmlElement& x)
    {
        auto* e = x.getChildByName ("SUPERFICIE"); std::array<Secao, kSec> n; if (e) for (auto* q : e->getChildWithTagNameIterator ("S")) { const int k = q->getIntAttribute ("k", -1); if (k < 0 || k >= kSec) continue; auto& s = n[(size_t) k]; s.nome = q->getStringAttribute ("nome"); s.chave = q->getStringAttribute ("chave"); s.fonte = std::max (-2, q->getIntAttribute ("fonte")); s.modo = q->getIntAttribute ("modo") ? ensinado : mackie; auto v = J::StringArray::fromTokens (q->getStringAttribute ("ids"), false); for (int i = 0; i < std::min (kF, v.size()); ++i) s.ids[(size_t) i] = v[i].getIntValue(); }
        comMaster = e && e->getBoolAttribute ("master"); const bool l = e && e->getBoolAttribute ("ligada"); if (l == ligada && n == secoes) return; secoes = n; rolou.clear(); por (l);      // igual: nao pisca (desfazer passa por aqui)
    }
private:
    void manda (int s, const J::MidiMessage& m) { if (espia) espia (s, m); else if (auto& p = portas[(size_t) s]; p && p->o) p->o->sendMessageNow (m); }
    void texto (int s, int casa, const J::String& t) { J::uint8 b[14] { 0x00, 0x00, 0x66, (J::uint8) (s == primeira() ? 0x14 : 0x15), 0x12, (J::uint8) (casa * 7) }; const auto q = t.paddedRight (' ', 7); for (int i = 0; i < 7; ++i) b[6 + i] = (J::uint8) (q[i] & 127); manda (s, J::MidiMessage::createSysExMessage (b, 13)); }
    std::array<std::unique_ptr<Porta>, kSec> portas; J::CriticalSection tr; std::vector<std::pair<int, J::MidiMessage>> fila;
};
