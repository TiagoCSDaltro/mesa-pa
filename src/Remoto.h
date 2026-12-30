// Liga a rede com a mesa: aplica o que o iPad manda e conta para ele o que mudou. Tudo na linha da tela.
#pragma once
#include "Rede.h"
#include "Tela.h"
struct Remoto : J::AsyncUpdater
{
    Mesa& m; Tela& t; Rede rede; bool ligado = false; int porta = 8090; J::String senha, chave, erro; std::map<int, std::vector<int>> vendo; std::map<int, int> vez; std::map<int, std::array<float, 2>> pico; std::map<int, J::String> ant; J::String mesa, geral; int conta = 0; const J::uint32 nasceu = J::Time::getMillisecondCounter();
    struct Aberto { bool espelho = false, pronto = true; J::uint32 tQuadro = 0, tToque = 0; J::int64 soma = 0; int destino = -1; J::String bas, ext; std::map<int, J::String> evs; int faixa = -1, uid = 0; J::String rack, rota, cpu; std::vector<std::pair<int, float>> ps; }; std::map<int, Aberto> abertos;      // o canal e o plugin que cada aparelho esta vendo
    std::map<J::String, J::PluginDescription> porId; std::map<J::String, J::String> fotos;
    std::map<J::String, std::set<int>> favs; static J::File arqFavs() { return pastaDados().getChildFile ("principais.xml"); }                                        // controles marcados com estrela, por plugin
    void guardarFavs() { J::XmlElement x ("PRINCIPAIS"); for (auto& [n, v] : favs) if (! v.empty()) { auto* e = x.createNewChildElement ("PLUGIN"); e->setAttribute ("id", n); J::StringArray s; for (int k : v) s.add (J::String (k)); e->setAttribute ("ps", s.joinIntoString (" ")); } gravarSeguro (x, arqFavs()); }
    static J::File arq() { return pastaDados().getChildFile ("remoto.xml"); }
    Remoto (Mesa& x, Tela& y) : m (x), t (y)
    {
        if (auto e = J::parseXML (arq())) { ligado = e->getBoolAttribute ("ligado"); porta = J::jlimit (1024, 65000, e->getIntAttribute ("porta", 8090)); senha = e->getStringAttribute ("senha"); chave = e->getStringAttribute ("chave"); }
        if (auto x = J::parseXML (arqFavs())) for (auto* e : x->getChildWithTagNameIterator ("PLUGIN")) for (auto& s : J::StringArray::fromTokens (e->getStringAttribute ("ps"), false)) favs[e->getStringAttribute ("id")].insert (s.getIntValue());
        if (senha.length() != 6 || chave.length() < 32) { senha = Rede::sorteio (6, true); chave = Rede::sorteio (40, false); } rede.chegou = [this] { triggerAsyncUpdate(); }; rede.vigia = [this] { return vigiarTela(); }; rede.socorro = [this] (const J::var& v) { return socorrer (v); }; if (ligado) erro = rede.ligar (porta, senha, chave);
    }
    ~Remoto() override { rede.desligar(); cancelPendingUpdate(); }
    // -------- a tela do Mac travou: o som segue, e o iPad ainda mexe em fader e mute, sem passar por ela --------
    std::atomic<J::uint32> batida { J::Time::getMillisecondCounter() }; std::atomic<bool> mexeuFora { false }; bool avisouTrava = false; std::mutex tRap; std::map<int, FaixaPtr> rapidas; static constexpr J::uint32 travaMs = 5000;
    bool travada() const { return J::Time::getMillisecondCounter() - batida.load() > travaMs; }
    J::String vigiarTela() { const bool a = travada(); if (a == avisouTrava) return {}; avisouTrava = a; return J::String ("{\"t\":\"trava\",\"v\":") + (a ? "1}" : "0}"); }      // so a linha da rede
    bool socorrer (const J::var& d)
    {
        if (! travada()) return false; const auto o = d["c"].toString(); if (o == "novo") { avisouTrava = false; return false; } if (o == "reabrir") { pastaDados().getChildFile ("reabrir-pedido").create(); ::kill (::getpid(), SIGKILL); return true; }
        FaixaPtr f; if (d["i"].isInt()) { std::lock_guard<std::mutex> g (tRap); if (auto k = rapidas.find ((int) d["i"]); k != rapidas.end()) f = k->second; } const double v = (double) d["v"]; if (f && o == "fader" && std::isfinite (v)) { f->fader = ganho (faderParaDb (J::jlimit (0.0, 1.0, v))); mexeuFora = true; } else if (f && o == "mudo") { f->mudo = (bool) d["v"]; mexeuFora = true; } return true;
    }
    void bater() { batida = J::Time::getMillisecondCounter(); if (mexeuFora.exchange (false)) m.sujo = true; if (conta % 8 == 0 || rapidas.empty()) { std::map<int, FaixaPtr> n; for (auto& f : m.todas()) if (! f->oculta) n[f->id] = f; std::lock_guard<std::mutex> g (tRap); rapidas.swap (n); } }
    // -------- gravacao --------
    // -------- analisador no iPad: cada aparelho pode olhar uma faixa; ate 3 ao mesmo tempo --------
    struct Olho { int faixa = -1, onde = 0; J::uint32 t = 0; }; std::map<int, Olho> olhos; J::uint32 tEsp = 0;
    static J::String letras (const std::array<float, Espectro::B>& v) { J::String s; s.preallocateBytes (200); for (int i = 0; i < Espectro::B; ++i) s << J::String::charToString ((J::juce_wchar) (48 + J::jlimit (0, 74, J::roundToInt ((v[(size_t) i] + 84) * 74 / 84)))); return s; }      // -84 a 0 dB em letras simples; a barra invertida (92) e trocada no fim
    void passoOlhos()
    {
        const auto t2 = J::Time::getMillisecondCounter(); const float dt = (float) std::min (.25, (t2 - tEsp) / 1000.0); tEsp = t2; int k = 1;
        for (auto i = olhos.begin(); i != olhos.end();) { if (i->second.faixa < 0 || t2 - i->second.t > 6000) { i = olhos.erase (i); continue; } if (k > 3) break; auto& w = i->second; m.lupa (k, w.faixa, w.onde); m.passoLupa (k, dt); auto& a = m.esp[(size_t) k * 2]; auto& d = m.esp[(size_t) k * 2 + 1];
            J::String s = "{\"t\":\"esp\",\"i\":" + J::String (w.faixa) + ",\"a\":\"" + letras (a.db) + "\",\"d\":\"" + letras (d.db) + "\",\"p\":\"" + letras (d.pico) + "\",\"mf\":[" + J::String (J::roundToInt (d.mfHz)) + "," + J::String (J::roundToInt (d.mfDb)) + "]"; s = s.replace ("\\", "\\\\");
            if (w.faixa == 0) { auto& q = m.analise; s << ",\"pa\":{\"f\":" << J::String (q.fase, 2) << ",\"s\":" << (q.som ? 1 : 0) << ",\"n\":[" << J::String (q.picoL, 1) << "," << J::String (q.picoR, 1) << "," << J::String (q.rmsL, 1) << "," << J::String (q.rmsR, 1) << "],\"l\":["; for (int z = 0; z < AnalisePA::A; ++z) s << (z ? "," : "") << J::roundToInt (q.leque[(size_t) z] * 100); s << "],\"e\":\"" << letras (q.e.db).replace ("\\", "\\\\") << "\"}"; }
            rede.mandar (i->first, s + "}"); ++k; ++i; }
        for (; k < 4; ++k) if (m.motor.lupas[(size_t) k].id >= 0) m.motor.lupas[(size_t) k].id = -1;
    }
    J::uint32 vendoConf = 0; J::String conf; J::String contarConf() { J::Array<J::var> l; for (auto& x : m.conferir()) l.add (J::Array<J::var> { (int) x.n, x.t, x.d, x.id }); auto* o = new J::DynamicObject(); J::var r (o); o->setProperty ("t", "conf"); o->setProperty ("l", l); return J::JSON::toString (r, true); }
    J::String fita; J::String contarFita()
    {
        auto* o = new J::DynamicObject(); J::var r (o); auto& g = m.gravador; o->setProperty ("t", "fita"); o->setProperty ("r", g.gravando() ? (int) g.segundos() : -1); o->setProperty ("p", g.tocando()); o->setProperty ("q", (int) m.posicaoGrav()); o->setProperty ("d", (int) m.gravDur); o->setProperty ("rep", m.gravRepete); o->setProperty ("n", m.gravAtual == J::File() ? J::String() : m.gravAtual.getFileName()); int k = -1; J::Array<J::var> gs, ts;
        for (size_t i = 0; i < m.gravs.size() && i < 60; ++i) { gs.add (m.gravs[i].getFileName()); if (m.gravs[i] == m.gravAtual) k = (int) i; } for (size_t i = 0; i < m.trechos.size() && i < 80; ++i) { auto& t2 = m.trechos[i]; J::Array<J::var> x { t2.nome, (int) t2.a, (int) t2.b, m.tFim > m.tIni && t2.a == m.tIni && t2.b == m.tFim ? 1 : 0 }; ts.add (x); }
        o->setProperty ("k", k); o->setProperty ("gs", gs); o->setProperty ("tr", ts); return J::JSON::toString (r, true);
    }
    void guardar() { J::XmlElement e ("REMOTO"); e.setAttribute ("ligado", ligado); e.setAttribute ("porta", porta); e.setAttribute ("senha", senha); e.setAttribute ("chave", chave); gravarSeguro (e, arq()); }
    void por (bool on) { ligado = on; erro.clear(); if (on) erro = rede.ligar (porta, senha, chave); else rede.desligar(); esquecer(); guardar(); }
    void novaSenha() { senha = Rede::sorteio (6, true); chave = Rede::sorteio (40, false); por (ligado); }      // desconecta todos
    void esquecer() { vendo.clear(); vez.clear(); ant.clear(); fita.clear(); mesa.clear(); geral.clear(); abertos.clear(); vendoP.clear(); patchAnt.clear(); ultLu.clear(); ultRot.clear(); }

    void handleAsyncUpdate() override
    {
        Rede::Pedido p; std::set<int> mexidas; bool tudo = false;
        while (rede.pegar (p))
        {
            auto& d = p.dados; const auto o = d["c"].toString(); const int i = d["i"].isInt() ? (int) d["i"] : -1; const double v = (double) d["v"]; auto f = m.motor.achar (i); if (f && f->oculta) f = nullptr;
            if (o == "novo") { if (m.avisoQueda.isNotEmpty() && J::Time::getMillisecondCounter() - nasceu < 600000) rede.mandar (p.cliente, "{\"t\":\"queda\",\"k\":" + J::JSON::toString (J::var (J::String (nasceu) + J::String (m.nQueda))) + ",\"a\":" + J::JSON::toString (J::var (m.tituloQueda)) + ",\"m\":" + J::JSON::toString (J::var (m.avisoQueda)) + "}"); rede.mandar (p.cliente, contarMesa()); rede.mandar (p.cliente, contarFita()); rede.mandar (p.cliente, contarGeral()); rede.mandar (p.cliente, contarRoteiro()); ultLu.clear(); rede.mandar (p.cliente, "{\"t\":\"v\",\"f\":{" + juntar (true) + "}}"); }
            else if (o == "ver") { auto& l = vendo[p.cliente]; l.clear(); if (auto* a = d["ids"].getArray()) for (auto& x : *a) if (l.size() < 80) l.push_back ((int) x); vez[p.cliente] = (int) d["k"]; }
            else if (o == "fader" && f && std::isfinite (v)) { f->fader = ganho (faderParaDb (J::jlimit (0.0, 1.0, v))); m.sujo = true; mexidas.insert (i); }
            else if (o == "mudo" && f) { f->mudo = (bool) d["v"]; m.sujo = true; tudo = true; }
            else if (o == "solo" && f && f->tipo != Tipo::master && f->tipo != Tipo::matriz) { if ((bool) d["v"] && ! t.podeSolar()) aviso (p.cliente, U ("Escolha no Mac onde o solo sai: botão direito no SOLO do alto. Assim ninguém cala o P.A. sem querer.")); else if (f->solo != (bool) d["v"]) t.solar (f, false); }
            else if (o == "canal") { auto& a = abertos[p.cliente]; { const int de = a.destino; auto ev = a.evs; a = {}; a.destino = de; a.evs = ev; } if (f && f->tipo != Tipo::dca) { a.faixa = i; a.rack = contarCanal (*f); a.rota = contarRota (*f); a.cpu.clear(); a.bas = contarBasico (*f); a.ext = contarExtra (*f); rede.mandar (p.cliente, a.rack); rede.mandar (p.cliente, a.rota); rede.mandar (p.cliente, a.ext); rede.mandar (p.cliente, a.bas); } }
            else if (o == "ent" && f && f->tipo == Tipo::canal && d["l"].isInt() && d["r"].isInt()) { const int l = d["l"], q = d["r"], n = nomes (true).size(); if (l >= -1 && q >= -1 && l < n && q < n && ! (l < 0 && q >= 0)) { m.motor.definirEntrada (*f, l, q); m.sujo = true; tudo = true; } }
            else if (o == "sai" && f && d["v"].isInt()) { if ((f->tipo == Tipo::canal || f->tipo == Tipo::bus || f->tipo == Tipo::fx) && m.motor.definirSaida (i, d["v"])) { m.sujo = true; tudo = true; } else ant.erase (i); }      // recusada: conta de novo como esta
            else if (o == "fis" && f && (f->tipo == Tipo::master || f->tipo == Tipo::matriz) && d["v"].isInt() && (int) d["v"] >= -1 && (int) d["v"] < nomes (false).size()) { f->saidaFis = (int) d["v"]; m.sujo = true; tudo = true; }
            else if (o == "fase" && f && f->tipo == Tipo::canal) { f->fase = (bool) d["v"]; m.sujo = true; mexidas.insert (i); }
            else if (o == "trim" && f && f->tipo != Tipo::dca && std::isfinite (v)) { f->trim = ganho (std::round (J::jlimit (0.0, 1.0, v) * 480) / 10 - 24); m.sujo = true; mexidas.insert (i); }
            else if (o == "alvo" && f && f->tipo == Tipo::canal && std::isfinite (v)) { f->alvoDb = (float) (std::round (J::jlimit (0.0, 1.0, v) * 80) / 2 - 40); f->usarAuto = true; if (! m.autotrim.medindo) m.autotrim.calcular (*f); m.sujo = true; tudo = true; }
            else if (o == "pan" && f && f->tipo != Tipo::dca && std::isfinite (v)) { f->pan = (float) (std::round (J::jlimit (0.0, 1.0, v) * 100) / 50 - 1); m.sujo = true; mexidas.insert (i); }
            else if (o == "dca" && f && f->tipo != Tipo::dca && f->tipo != Tipo::master && f->tipo != Tipo::matriz && d["k"].isInt()) { const int k = d["k"]; if (k >= 0 && k < kDcas) { if ((bool) d["v"]) f->dcas |= 1u << k; else f->dcas &= ~(1u << k); m.sujo = true; tudo = true; } }
            else if (o == "envio" && f && d["d"].isInt() && std::isfinite (v)) { if (auto e = m.motor.envio (i, d["d"], false)) { e->nivel = ganho (faderParaDb (J::jlimit (0.0, 1.0, v))); m.sujo = true; } }
            else if (o == "pre" && f && d["d"].isInt()) { if (auto e = m.motor.envio (i, d["d"], false)) { e->pre = (bool) d["v"]; m.sujo = true; tudo = true; } }
            else if (o == "maisEnvio" && f && d["d"].isInt()) { auto z = m.motor.achar ((int) d["d"]); if (z && ! z->oculta && m.motor.envio (i, d["d"], true)) { m.sujo = true; tudo = true; } }
            else if (o == "menosEnvio" && f && d["d"].isInt()) { m.motor.tirarEnvio (i, d["d"]); m.sujo = true; tudo = true; }
            else if (o == "bas" && f && f->tipo != Tipo::dca && d["k"].isInt() && std::isfinite (v)) { const int k = d["k"]; if (k >= 0 && k < Basico::total) { f->basico.por (k, basicoDe (k, v)); if (k >= Basico::f1 && k <= Basico::q4) f->basico.por (Basico::eq, 1); m.sujo = true; } }
            else if (o == "basZera" && f) { f->basico.zerar(); m.sujo = true; }
            else if (o == "destino") { auto& a = abertos[p.cliente]; auto z = m.motor.achar (d["d"].isInt() ? (int) d["d"] : -1); a.destino = z && ! z->oculta && (z->tipo == Tipo::fx || z->tipo == Tipo::bus || z->tipo == Tipo::matriz) ? z->id : -1; a.evs.clear(); mandarEnvios (p.cliente, a); }
            else if (o == "envioF" && f && d["d"].isInt() && std::isfinite (v)) { if (auto e = m.motor.envio (i, d["d"], v > 0)) { e->nivel = ganho (faderParaDb (J::jlimit (0.0, 1.0, v))); m.sujo = true; } }
            else if (o == "mono" && f && f->tipo == Tipo::canal) { m.porMono (*f, (bool) d["v"]); tudo = true; }
            else if (o == "atraso" && f && f->tipo != Tipo::dca && std::isfinite (v)) { m.motor.definirAtraso (*f, (float) (std::round (J::jlimit (0.0, 1.0, v) * 1000) / 10)); m.sujo = true; }
            else if (o == "lim" && f && (f->tipo == Tipo::master || f->tipo == Tipo::matriz)) { f->limLig = (bool) d["v"]; m.sujo = true; tudo = true; }
            else if (o == "limDb" && f && (f->tipo == Tipo::master || f->tipo == Tipo::matriz) && std::isfinite (v)) { f->limDb = (float) (std::round (J::jlimit (0.0, 1.0, v) * 240) / 10 - 24); f->limLig = true; m.sujo = true; tudo = true; }
            else if (o == "chave" && d["d"].isInt()) { if (auto q = achar (d["u"])) for (auto& x : m.todas()) if (std::find (x->inserts.begin(), x->inserts.end(), q) != x->inserts.end()) { if (! m.porChave (*x, q, d["d"])) aviso (p.cliente, U ("Este plugin não aceitou o side chain dessa faixa.")); tudo = true; break; } }
            else if (o == "desfaz") t.desfazer ((bool) d["v"]);
            else if (o == "tela") { auto& a = abertos[p.cliente]; a.espelho = (bool) d["v"]; a.pronto = true; a.soma = 0; a.tToque = J::Time::getMillisecondCounter(); }
            else if (o == "telaOk") abertos[p.cliente].pronto = true;
            else if (o == "toque" && d["x"].isDouble() | d["x"].isInt()) { auto& a = abertos[p.cliente]; const double x = d["x"], y = d["y"]; const int fa = d["f"]; if (a.espelho && a.uid && std::isfinite (x) && std::isfinite (y) && fa >= 0 && fa <= 2) if (auto q = achar (a.uid)) { Encaixe::Alvo al; if (t.espelhar (q, al)) { a.tToque = J::Time::getMillisecondCounter(); Encaixe::toque (al, J::jlimit (0.0, 1.0, x), J::jlimit (0.0, 1.0, y), fa); plug (q)->avisado(); } } }
            else if (o == "plug") { auto& a = abertos[p.cliente]; a.espelho = false; a.uid = 0; a.ps.clear(); if (auto q = achar (d["u"])) abrirPlug (p.cliente, a, q); }
            else if (o == "par" && std::isfinite (v)) { if (auto q = achar (d["u"]); q && plug (q)->inst) { auto& ps = plug (q)->inst->getParameters(); const int k = d["k"].isInt() ? (int) d["k"] : -1; if (k >= 0 && k < ps.size() && ps[k]->isAutomatable()) { ps[k]->setValue ((float) J::jlimit (0.0, 1.0, v)); m.guardarDepois (q, J::Time::getMillisecondCounter()); } } }
            else if (o == "pronto" && f) { const auto n = d["n"].toString(); if (m.prontos.contains (n)) { aviso (p.cliente, t.porPronto (i, n)); tudo = true; } }
            else if (o == "salvaPronto" && f && f->tipo != Tipo::dca) { const auto n = d["n"].toString().trim().substring (0, 60); if (n.isNotEmpty()) { if (Mesa::arqPronto (n).existsAsFile() && ! (bool) d["v"]) aviso (p.cliente, U ("Já existe ") + n + U (". Use outro nome.")); else aviso (p.cliente, t.salvarPronto (i, n)); } }
            else if (o == "abrePlaca") t.placa();
            else if (o == "confere") { m.conferindo ((bool) d["v"]); vendoConf = J::Time::getMillisecondCounter() + 8000; if ((bool) d["v"]) conf.clear(); }
            else if (o == "rec") { if ((bool) d["v"]) { if (const auto e = t.gravarFita(); e.isNotEmpty()) aviso (p.cliente, e); } else t.pararFita(); }
            else if (o == "toca") { if ((bool) d["v"]) { if (const auto e = t.tocarJa(); e.isNotEmpty()) aviso (p.cliente, e); } else t.tocarFita (false); }
            else if (o == "ponto" && std::isfinite (v)) m.irPara (v);
            else if (o == "trecho" && i >= 0) m.porTrecho (i);
            else if (o == "repete") m.porRepete ((bool) d["v"]);
            else if (o == "fita") { if (! m.gravador.tocando() && ! m.gravador.gravando()) m.lerGravacoes(); }
            else if (o == "grav" && i >= 0 && i < (int) m.gravs.size() && m.gravs[(size_t) i].getFileName() == d["n"].toString()) m.escolherGravacao (m.gravs[(size_t) i]);
            else if (o == "religa") { if (auto q = achar (d["u"])) { m.religar (q); tudo = true; } }
            else if (o == "comp") { if (auto q = achar (d["u"])) { q->compensar = (bool) d["v"]; m.motor.publicar(); m.sujo = true; tudo = true; } }
            else if (o == "dobro") { if (auto q = achar (d["u"])) aviso (p.cliente, t.porDobro (q, (bool) d["v"])); }
            else if (o == "insLiga") { if (auto q = achar (d["u"])) { if (q == m.lado.i) { t.ligarLado ((bool) d["v"]); tudo = true; continue; } if (q->falhou) m.religar (q); q->ligado = (bool) d["v"]; m.sujo = true; tudo = true; } }
            else if (o == "nome" && f) { f->nome = d["v"].toString().trim().substring (0, 40).toStdString(); m.sujo = true; tudo = true; }
            else if (o == "cor" && f) { const auto c = d["v"].toString(); if (c.length() == 7 && c[0] == '#' && c.substring (1).containsOnly ("0123456789abcdefABCDEF")) m.cores[i] = J::Colour::fromString ("ff" + c.substring (1)); else m.cores.erase (i); m.sujo = true; tudo = true; }
            else if (o == "lista") mandarLista (p.cliente);
            else if (o == "foto") mandarFoto (p.cliente, d["id"].toString());
            else if (o == "por" && f && f->tipo != Tipo::dca) { auto k = porId.find (d["id"].toString()); std::shared_ptr<Insert> n; J::String e; if (k == porId.end()) e = U ("Plugin não encontrado neste Mac."); else t.colocarPlugin (f, k->second, e, n); if (n) { t.fotografarEscondido (n); const auto x = contarCanal (*f); auto& a = abertos[p.cliente]; if (a.faixa == i) { a.rack = x; rede.mandar (p.cliente, x); } rede.mandar (p.cliente, "{\"t\":\"posto\",\"u\":" + J::String (n->uid) + "}"); } else aviso (p.cliente, e); }
            else if (o == "rotIr" && d["k"].isInt()) { if (m.nomeDoMomento (d["k"]) == d["n"].toString()) t.irMomento (d["k"]); tudo = true; }      // o nome confere: a lista pode ter mudado
            else if (o == "pdf" && d["k"].isInt())      // PDF vindo do iPad, em pedacos
            {
                auto& b = pdfs[p.cliente]; const int k = d["k"]; if (k == 0) b.clear(); if (b.size() != k || b.size() > 1200) { b.clear(); aviso (p.cliente, U ("O PDF não chegou inteiro. Tente de novo.")); } else { b.add (d["d"].toString()); if ((bool) d["f"]) { J::MemoryOutputStream z; const auto tudo64 = b.joinIntoString (""); b.clear(); auto f2 = pastaDados().getChildFile ("roteiro-do-ipad.pdf"); J::String e = U ("O PDF não chegou inteiro. Tente de novo."); if (J::Base64::convertFromBase64 (z, tudo64) && f2.replaceWithData (z.getData(), z.getDataSize())) e = m.lerPdf (f2, d["n"].toString()); if (e.isNotEmpty()) aviso (p.cliente, e); else rede.mandar (p.cliente, contarLido()); } }
            }
            else if (o == "pdfUsa" && d["q"].isArray()) { std::set<int> q; for (auto& z : *d["q"].getArray()) if (z.isInt()) q.insert ((int) z); t.usarLido (q, (bool) d["v"]); const auto sm = m.semMicrofone(); if (sm.isNotEmpty()) aviso (p.cliente, U ("Diga o microfone de: ") + sm + "."); tudo = true; }
            else if (o == "rotNovo") { m.roteiro.push_back ({}); m.sujo = true; t.verRoteiro(); }
            else if (o == "rotSuave" && std::isfinite (v)) { m.porSuave (v); t.verRoteiro(); }
            else if (o == "rotCala") { m.rotCala = (bool) d["v"]; m.sujo = true; t.verRoteiro(); }
            else if (o == "rotInicio") { m.rotAtual = -1; m.sujo = true; t.verRoteiro(); }
            else if (o == "rotLimpa") { m.limparRoteiro(); t.verRoteiro(); tudo = true; }
            else if (o == "rotVoz") { const auto n = d["n"].toString(); if (d["k"].isInt()) m.porVoz (n, (int) d["k"]); else m.tirarVoz (n); t.verRoteiro(); tudo = true; }
            else if (o == "rotSalva" && d["k"].isInt()) { if ((int) d["k"] == m.rotAtual) { if (m.salvarVolumes (m.rotAtual) == 0) aviso (p.cliente, U ("Escolha antes os faders desta música.")); else if (! (bool) d["v"]) aviso (p.cliente, "Volume salvo em " + m.nomeDoMomento (m.rotAtual) + "."); if ((bool) d["v"] && m.rotAtual + 1 < (int) m.roteiro.size()) t.irMomento (m.rotAtual + 1); t.verRoteiro(); tudo = true; } }
            else if (o == "rotEd" && d["k"].isInt() && (int) d["k"] >= 0 && (int) d["k"] < (int) m.roteiro.size())
            {
                const int k = d["k"]; auto& a = m.roteiro[(size_t) k]; const auto q = d["q"].toString(); auto& v2 = d["v"];
                if (q == "nome") a.nome = v2.toString().trim().substring (0, 80); else if (q == "nota") a.nota = v2.toString().substring (0, 200); else if (q == "cena") a.cena = v2.toString(); else if (q == "tom" && v2.isInt()) { a.tom = J::jlimit (-1, 24, (int) v2); if (a.tom >= 0) m.resolver (a, "Tom"); } else if (q == "bpm") { const double b = (double) v2; a.bpm = b >= 30 && b <= 300 ? b : 0; }
                else if (q == "fad" && v2.isArray()) { std::vector<int> z; for (auto& x : *v2.getArray()) if (x.isInt()) if (auto f2 = m.motor.achar ((int) x); f2 && f2->tipo != Tipo::master) z.push_back (x); m.escolher (k, z); }
                else if (q == "canta" && v2.isArray()) { a.canta.clear(); for (auto& z : *v2.getArray()) if (z.isInt()) if (auto f2 = m.motor.achar ((int) z); f2 && f2->tipo == Tipo::canal) a.canta.push_back (z); }
                else if (q.startsWith ("voz") && q.length() == 4) { const int i2 = q.getLastCharacter() - 48; if (i2 >= 0 && i2 < 3) { const auto n = v2.toString().trim().substring (0, 40); a.voz[(size_t) i2] = n; if (n.isNotEmpty()) m.resolver (a, "Quem canta"); if (n.isNotEmpty() && ! std::any_of (m.vozes.begin(), m.vozes.end(), [&] (auto& z) { return z.nome.equalsIgnoreCase (n); })) m.porVoz (n, -1); if (k == m.rotAtual) m.nomearVozes(); tudo = true; } } else if (q == "volApaga") a.vol.clear(); else if (q == "visto") a.duvida.clear(); else if (q == "apaga") m.apagarMomento (k); else if (q == "dobra") { auto c = a; m.roteiro.insert (m.roteiro.begin() + k + 1, c); if (m.rotAtual > k) ++m.rotAtual; }
                else if (q == "move" && v2.isInt()) { const int b = k + ((int) v2 < 0 ? -1 : 1); if (b >= 0 && b < (int) m.roteiro.size()) { std::swap (m.roteiro[(size_t) k], m.roteiro[(size_t) b]); if (m.rotAtual == k) m.rotAtual = b; else if (m.rotAtual == b) m.rotAtual = k; } }
                m.sujo = true; t.verRoteiro();
            }
            else if (o == "caca" && f && f->tipo != Tipo::dca) { m.porCaca (f, (bool) d["v"]); tudo = true; }
            else if (o == "corta" && f && f->tipo != Tipo::dca && std::isfinite (v) && v >= 40 && v <= 18000) { const float g = m.cortarAqui (f, (float) v); aviso (p.cliente, g < 0 ? "Cortei " + txtHz (v) + " (" + J::String (g, 0) + " dB)." : U ("Já está no máximo de cortes.")); }
            else if (o == "solta" && f) { const double h = d["h"]; for (int k = 0; k < motor::Cortes::N; ++k) if (const float z = f->cortes.v[(size_t) k].hz; z > 0 && std::abs (z - h) < 1) m.soltarCorte (*f, k); }      // pela frequencia: a ordem pode ter mudado
            else if (o == "volZera") m.vol.zerar();
            else if (o == "sinal") { auto& s = m.motor.sinal; if (d["db"].isInt() || d["db"].isDouble()) s.db = J::jlimit (-70.f, -10.f, (float) (double) d["db"]); if (d["hz"].isInt() || d["hz"].isDouble()) s.hz = J::jlimit (20.f, 20000.f, (float) (double) d["hz"]); if (d["l"].isInt()) s.lado = J::jlimit (0, 2, (int) d["l"]); if (d["v"].isInt()) { const int k = J::jlimit (0, 4, (int) d["v"]); m.fez ("teste de sinal"); s.tipo = k; donoSinal = k ? p.cliente : 0; } if (donoSinal == p.cliente) tSinal = J::Time::getMillisecondCounter(); }
            else if (o == "patchVe") { vendoP[p.cliente] = J::Time::getMillisecondCounter(); if ((bool) d["v"]) patchAnt.erase (p.cliente); }
            else if (o == "patchEnt" && f && f->tipo == Tipo::canal && d["a"].isInt() && d["b"].isInt()) { const int a = d["a"], b = d["b"], q = nomes (true).size(); if (a >= -1 && a < q && b >= -1 && b < q) { m.fez ("patch"); m.motor.definirEntrada (*f, a, a < 0 ? -1 : b); m.sujo = true; tudo = true; } }
            else if (o == "patchSai" && f && f->tipo != Tipo::canal && f->tipo != Tipo::dca && d["v"].isInt()) { const int a = d["v"]; if (a >= -1 && a < nomes (false).size()) { m.fez ("patch"); f->saidaFis = a; m.sujo = true; tudo = true; } }
            else if (o == "patchPor") { t.usarPatch (d["n"].toString()); const auto n = d["n"].toString(); aviso (p.cliente, m.patchAtual == n ? "Patch " + n + U (" em uso. Confira os avisos embaixo.") : U ("Não consegui abrir o patch ") + n + "."); tudo = true; }
            else if (o == "patchSalva") { const auto n = d["n"].toString().trim().substring (0, 60); const bool ja = Mesa::arqPatch (n).existsAsFile(); if (n.isEmpty()) {} else if (ja && n != m.patchAtual) aviso (p.cliente, U ("Já existe um patch com esse nome.")); else aviso (p.cliente, m.salvarPatch (n) ? "Patch salvo: " + n + "." : U ("NÃO consegui salvar o patch.")); }
            else if (o == "patchSeq" && d["a"].isInt() && d["b"].isInt() && d["e"].isInt()) { std::vector<int> v; for (auto& x : m.motor.faixas) if (x->tipo == Tipo::canal && ! x->oculta && x->id >= (int) d["a"] && x->id <= (int) d["b"]) v.push_back (x->id); m.fez (U ("ligar em sequência")); m.ligarSequencia (v, d["e"], nomes (true).size()); tudo = true; }
            else if (o == "patchAcha") { if ((bool) d["v"]) m.acharComecar(); else m.achar.on = false; }
            else if (o == "patchNao") m.acharNao();
            else if (o == "ladoPor") { auto k = porId.find (d["id"].toString()); const auto e = k == porId.end() ? U ("Plugin não encontrado neste Mac.") : t.porLado (k->second); if (e.isNotEmpty()) aviso (p.cliente, e); else rede.mandar (p.cliente, "{\"t\":\"posto\",\"u\":" + J::String (m.lado.i->uid) + "}"); tudo = true; }
            else if (o == "ladoPos") { m.lado.posFader = (bool) d["v"]; m.sujo = true; tudo = true; }
            else if (o == "esp") { olhos[p.cliente] = { i, (int) d["k"], J::Time::getMillisecondCounter() }; }
            else if (o == "tirar" && m.lado.i && achar (d["u"]) == m.lado.i) { t.tirarLado(); tudo = true; }
            else if (o == "tirar" || o == "subir") { if (auto q = achar (d["u"])) for (auto& x : m.todas()) { auto& v2 = x->inserts; const auto at = std::find (v2.begin(), v2.end(), q); if (at == v2.end()) continue; if (o == "tirar") { const auto n = plug (q)->desc.name; t.tirarPlugin (x, q); aviso (p.cliente, n + " tirado do canal."); } else { const int k = (int) (at - v2.begin()), a = k + ((int) d["v"] < 0 ? -1 : 1); if (a >= 0 && a < (int) v2.size()) { std::swap (v2[(size_t) k], v2[(size_t) a]); m.motor.publicar(); m.sujo = true; if (auto* rk = t.rack()) rk->montar(); tudo = true; } } break; } }
            else if (o == "fav") { if (auto q = achar (d["u"]); q && d["k"].isInt()) { auto& s = favs[plug (q)->desc.createIdentifierString()]; if ((bool) d["v"]) s.insert ((int) d["k"]); else s.erase ((int) d["k"]); guardarFavs(); } }
            else if (o == "semSolo") t.tirarSolos();
            else if (o == "atalho" && i >= 0 && i < 16 && m.atalhos[(size_t) i].tipo != Atalho::nada && m.atalhos[(size_t) i].tipo != Atalho::pagina) t.executar (i);
            else if (o == "cena" && i >= 0 && i < (int) m.cenas.size() && d["n"].toString() == m.cenas[(size_t) i].nome) t.carregarCena (i);      // o nome confere: a lista pode ter mudado
        }
        if (tudo) t.textos(); else for (int i : mexidas) t.mostrarValores (i);
    }
    void aviso (int c, const J::String& s) { rede.mandar (c, "{\"t\":\"aviso\",\"m\":" + J::JSON::toString (J::var (s)) + "}"); }
    void mandarEnvios (int c, Aberto& a)                    // niveis de envio, quando os faders do iPad mexem nos envios
    {
        J::String s; for (auto& f : m.todas()) { if (f->oculta) continue; auto e = a.destino > 0 && f->tipo != Tipo::dca ? m.motor.envio (f->id, a.destino, false) : nullptr; const bool pode = e || (a.destino > 0 && f->tipo != Tipo::dca && m.motor.podeEnviar (f->id, a.destino)); const J::String v = pode ? J::String (e ? J::roundToInt (dbParaFader (emDb (e->nivel)) * 10000) : 0) : J::String (-1); auto& w = a.evs[f->id]; if (w == v) continue; w = v; s << (s.isEmpty() ? "" : ",") << "\"" << f->id << "\":" << v; }
        if (s.isNotEmpty() || a.destino < 0) rede.mandar (c, "{\"t\":\"ev\",\"d\":" + J::String (a.destino) + ",\"v\":{" + s + "}}");
    }
    J::String contarBasico (const Faixa& f) { J::String s = "{\"t\":\"bas\",\"i\":" + J::String (f.id) + ",\"v\":["; for (int k = 0; k < Basico::total; ++k) { const float v = f.basico.p[(size_t) k]; s << (k ? "," : "") << "[" << J::String (basicoPara (k, v), 4) << "," << J::JSON::toString (J::var (txtBasico (k, v))) << "," << J::String (v, 3) << "]"; } return s + "]}"; }
    J::String contarExtra (const Faixa& f)
    {
        J::String s = "{\"t\":\"ext\",\"i\":" + J::String (f.id) + ",\"mono\":" + (f.mono ? "1" : "0") + ",\"at\":" + J::String (f.atrasoMs.load(), 1) + ",\"lim\":" + (f.limLig ? "1" : "0") + ",\"ldb\":" + J::String (f.limDb.load(), 1) + ",\"ca\":" + (f.caca ? "1" : "0") + ",\"cq\":\"" + Mesa::textoCortes (f) + "\",\"ch\":{", c; J::String fo;
        for (auto& i : f.inserts) if (plug (i)->aceitaChave()) c << (c.isEmpty() ? "" : ",") << "\"" << i->uid.load() << "\":" << i->chave; if (c.isNotEmpty()) for (auto& o : m.motor.faixas) if (o->id != f.id && (o->tipo != Tipo::canal || o->entradaL >= 0) && m.motor.podeChave (f.id, o->id)) fo << (fo.isEmpty() ? "" : ",") << o->id; return s + c + "},\"fo\":[" + fo + "]}";
    }
    void passoEspelho (int c, Aberto& a, J::uint32 agora)
    {
        if (! a.espelho || ! a.uid || ! a.pronto) return; const bool vivo = agora - a.tToque < 2500; if (agora - a.tQuadro < (vivo ? 80u : 350u)) return; a.tQuadro = agora; auto q = achar (a.uid); Encaixe::Alvo al; if (! q || ! t.espelhar (q, al)) return;
        J::MemoryBlock j; int w = 0, h = 0; if (! Encaixe::quadro (al, 1200, j, w, h)) return; J::uint64 h64 = 1469598103934665603ull; for (size_t z = 0; z < j.getSize(); ++z) h64 = (h64 ^ (J::uint8) j[z]) * 1099511628211ull; const auto soma = (J::int64) h64; if (soma == a.soma) return; a.soma = soma; a.pronto = false; rede.mandar (c, "{\"t\":\"tela\",\"u\":" + J::String (a.uid) + ",\"w\":" + J::String (w) + ",\"h\":" + J::String (h) + ",\"d\":\"" + J::Base64::toBase64 (j.getData(), j.getSize()) + "\"}");
    }
    void mandarLista (int c)
    {
        porId.clear(); auto ts = m.lista.getTypes(); std::sort (ts.begin(), ts.end(), [] (auto& a, auto& b) { return a.name.compareNatural (b.name) < 0; }); J::Array<J::var> l;
        for (auto& d : ts) if (! d.isInstrument) { const auto id = d.createIdentifierString(); if (! porId.emplace (id, d).second) continue; J::Array<J::var> e; e.add (d.name); e.add (d.manufacturerName); e.add (d.pluginFormatName == "AudioUnit" ? "AU" : d.pluginFormatName); e.add (id); e.add (Fotos::arq (d).existsAsFile() ? 1 : 0); l.add (e); }
        auto* o = new J::DynamicObject(); J::var r (o); o->setProperty ("t", "lista"); o->setProperty ("l", l); rede.mandar (c, J::JSON::toString (r, true));
    }
    void mandarFoto (int c, const J::String& id)
    {
        auto& b = fotos[id]; if (b.isEmpty()) { J::PluginDescription d; auto k = porId.find (id); bool tem = k != porId.end(); if (tem) d = k->second; else m.paraTodos ([&] (auto& i) { if (! tem && plug (i)->desc.createIdentifierString() == id) { d = plug (i)->desc; tem = true; } });
            if (tem) if (auto im = Fotos::pegar (d); im.isValid()) { const int w = std::min (320, im.getWidth()); im = im.rescaled (w, std::max (1, im.getHeight() * w / im.getWidth()), J::Graphics::highResamplingQuality).convertedToFormat (J::Image::RGB); J::MemoryOutputStream o; J::JPEGImageFormat j; j.setQuality (.7f); if (j.writeImageToStream (im, o)) b = J::Base64::toBase64 (o.getData(), o.getDataSize()); } }
        rede.mandar (c, "{\"t\":\"foto\",\"id\":" + J::JSON::toString (J::var (id)) + ",\"d\":\"" + b + "\"}"); if (b.isEmpty()) fotos.erase (id);
    }
    std::shared_ptr<Insert> achar (const J::var& u) { std::shared_ptr<Insert> r; if (u.isInt()) m.paraTodos ([&] (auto& i) { if (i->uid == (int) u) r = i; }); return r; }
    J::StringArray nomes (bool ent) { J::StringArray n; if (auto* d = m.placa.getCurrentAudioDevice()) n = ent ? d->getInputChannelNames() : d->getOutputChannelNames(); if (n.isEmpty()) for (int i = 0; i < 64; ++i) n.add ({}); return n; }
    J::String contarRota (const Faixa& f)                  // mandadas do canal aberto
    {
        J::String s = "{\"t\":\"rota\",\"i\":" + J::String (f.id) + ",\"env\":["; J::String e, d;
        for (auto& v : f.envios) e << (e.isEmpty() ? "" : ",") << "[" << v->destino << "," << J::String (dbParaFader (emDb (v->nivel)), 4) << ",\"" << txtDb (emDb (v->nivel)) << "\"," << (v->pre ? 1 : 0) << "]";
        for (auto t2 : { Tipo::fx, Tipo::bus, Tipo::matriz }) for (auto& o : m.motor.faixas) if (o->tipo == t2 && ! o->oculta && m.motor.podeEnviar (f.id, o->id) && ! std::any_of (f.envios.begin(), f.envios.end(), [&] (auto& v) { return v->destino == o->id; })) d << (d.isEmpty() ? "" : ",") << o->id;
        return s + e + "],\"dst\":[" + d + "]}";
    }
    int donoSinal = 0, vistoCaca = 0; J::uint32 tSinal = 0; J::String ultLu, ultRot;
    std::map<int, J::StringArray> pdfs;
    J::String contarLido() { auto* o = new J::DynamicObject(); J::var r (o); o->setProperty ("t", "lido"); o->setProperty ("n", m.lidoDe); J::Array<J::var> l; for (auto& a : m.lido) { J::Array<J::var> e; e.add (a.nome); e.add (a.tom >= 0 ? tom::nome (a.tom, true) : J::String()); J::StringArray v; for (auto& z : a.voz) if (z.isNotEmpty()) v.add (z); e.add (v.joinIntoString (", ")); e.add (a.duvida); e.add (a.nota); l.add (e); } o->setProperty ("m", l); return J::JSON::toString (r, true); }
    J::String contarRoteiro()
    {
        auto* o = new J::DynamicObject(); J::var r (o); o->setProperty ("t", "rot"); o->setProperty ("em", m.rotAtual); o->setProperty ("cala", m.rotCala); o->setProperty ("sv", m.rotSuave); J::Array<J::var> l, tn; for (int k = 0; k < (int) m.roteiro.size() && k < 100; ++k) { auto& a = m.roteiro[(size_t) k]; J::Array<J::var> e, c; for (int i : a.canta) c.add (i); e.add (a.nome); e.add (a.cena); e.add (a.nota); e.add (a.tom); e.add (a.bpm); e.add (c); e.add (m.nomeDoMomento (k)); e.add (m.quemCanta (a)); e.add (a.cena.isEmpty() || m.acharCena (a.cena) >= 0); J::Array<J::var> vz; for (auto& z : a.voz) vz.add (z); e.add (vz); e.add (m.textoVol (a)); e.add (k == m.rotAtual && m.volumeMudou (k)); e.add (a.duvida); { J::Array<J::var> es, mi; for (int c2 : m.escolhidos (a)) es.add (c2); for (int c2 : m.micsDe (a)) mi.add (c2); e.add (es); e.add (mi); e.add (m.faltaSalvar (a)); } l.add (e); } J::Array<J::var> gv; for (auto& v : m.vozes) { J::Array<J::var> z; z.add (v.nome); z.add (v.canal); z.add (v.antes); gv.add (z); } o->setProperty ("vz", gv); o->setProperty ("m", l); for (int k = 0; k <= 24; ++k) tn.add (tom::nome (k, true)); o->setProperty ("tons", tn); return J::JSON::toString (r, true);
    }
    std::map<int, J::uint32> vendoP; std::map<int, J::String> patchAnt;
    J::String contarPatch()
    {
        auto* o = new J::DynamicObject(); J::var r (o); o->setProperty ("t", "patch"); auto* d = m.placa.getCurrentAudioDevice(); o->setProperty ("pl", d ? d->getName() : J::String()); o->setProperty ("at", m.patchAtual); o->setProperty ("mu", m.patchMudou()); J::Array<J::var> ps, av, fx; for (auto& x : m.patches) ps.add (x); for (auto& x : m.avisosPatch()) av.add (x); o->setProperty ("ps", ps); o->setProperty ("av", av);
        for (auto& f : m.todas()) { if (f->oculta || f->tipo == Tipo::dca) continue; J::Array<J::var> e; e.add (f->id); e.add (f->entradaL.load()); e.add (f->entradaR.load()); e.add (f->saidaFis.load()); e.add (Mesa::batizado (*f) ? 1 : 0); fx.add (e); } o->setProperty ("f", fx); return J::JSON::toString (r, true);
    }
    J::String contarCanal (const Faixa& f)
    {
        auto* o = new J::DynamicObject(); J::var r (o); o->setProperty ("t", "canal"); o->setProperty ("i", f.id); int s = 0; J::Array<J::var> pl;
        auto um = [&] (const std::shared_ptr<Insert>& i, bool la) { auto* p = new J::DynamicObject(); const bool ruim = i->falhou || ! plug (i)->inst; const int l = i->ativo && ! la ? plug (i)->latencia() : 0; s += l; p->setProperty ("u", i->uid.load()); p->setProperty ("lc", i->compensar); p->setProperty ("db", plug (i)->querDobro); p->setProperty ("lt", plug (i)->latencia()); p->setProperty ("n", plug (i)->desc.name); p->setProperty ("id", plug (i)->desc.createIdentifierString()); p->setProperty ("im", Fotos::arq (plug (i)->desc).existsAsFile() ? 1 : 0); p->setProperty ("f", plug (i)->desc.manufacturerName); p->setProperty ("e", ruim ? 3 : ! i->ativo ? 2 : i->ligado ? 1 : 0); p->setProperty ("ms", txtMs (m.ms (l))); if (i->elo) p->setProperty ("v", 1); if (la) { p->setProperty ("ld", m.lado.posFader ? 2 : 1); p->setProperty ("ms", J::String()); } pl.add (J::var (p)); }; for (auto& i : f.inserts) um (i, false); if (f.tipo == Tipo::master && m.lado.i) um (m.lado.i, true);
        o->setProperty ("pl", pl); o->setProperty ("ms", txtMs (m.ms (s))); o->setProperty ("tot", txtMs (m.ms (m.motor.latenciaDe (f.id)))); return J::JSON::toString (r, true);
    }
    void abrirPlug (int cliente, Aberto& a, const std::shared_ptr<Insert>& q)      // lista de controles do plugin, com os nomes que ele mesmo da
    {
        auto* o = new J::DynamicObject(); J::var r (o); o->setProperty ("t", "plug"); o->setProperty ("u", q->uid.load()); o->setProperty ("n", plug (q)->desc.name); J::Array<J::var> l, fv; a.uid = q->uid;
        if (auto* in = plug (q)->inst.get())
        {
            auto& ps = in->getParameters();
            for (int k = 0; k < ps.size() && l.size() < 600; ++k)
            {
                auto& p = *ps[k]; const auto n = p.getName (64).trim(); if (! p.isAutomatable() || n.isEmpty() || n.startsWith ("MIDI CC")) continue;
                auto* e = new J::DynamicObject(); e->setProperty ("k", k); e->setProperty ("n", n); const int s = p.getNumSteps(); if (s >= 2 && s <= 1000) e->setProperty ("s", s);
                if (s >= 2 && s <= 40) { J::Array<J::var> op; J::StringArray vistos; for (int z = 0; z < s; ++z) { const auto x = p.getText ((float) z / (float) (s - 1), 40).trim(); vistos.addIfNotAlreadyThere (x); op.add (x); } if (vistos.size() == s) e->setProperty ("o", op); }
                l.add (J::var (e)); a.ps.push_back ({ k, -1.f });
            }
            for (int k : favs[plug (q)->desc.createIdentifierString()]) fv.add (k);
        }
        o->setProperty ("ps", l); o->setProperty ("fv", fv); rede.mandar (cliente, J::JSON::toString (r, true)); valoresPlug (cliente, a);
    }
    void valoresPlug (int cliente, Aberto& a)             // so o que mudou, venha do iPad, do Mac, de cena ou de atalho
    {
        auto q = achar (a.uid); if (! q || ! plug (q)->inst) { a.uid = 0; a.ps.clear(); rede.mandar (cliente, "{\"t\":\"plug\",\"u\":0}"); return; } auto& ps = plug (q)->inst->getParameters(); J::String s;
        for (size_t z = 0; z < a.ps.size(); ++z) { auto& [k, w] = a.ps[z]; if (k >= ps.size()) continue; const float x = ps[k]->getValue(); if (! std::isfinite (x) || std::abs (x - w) < 1e-5f) continue; w = x; s << (s.isEmpty() ? "" : ",") << "\"" << k << "\":[" << J::String (x, 5) << "," << J::JSON::toString (J::var (ps[k]->getText (x, 40).trim())) << "]"; }
        if (s.isNotEmpty()) rede.mandar (cliente, "{\"t\":\"pv\",\"u\":" + J::String (a.uid) + ",\"v\":{" + s + "}}");
    }
    J::String contarMesa()
    {
        auto* o = new J::DynamicObject(); J::var r (o); o->setProperty ("t", "mesa"); { J::Array<J::var> z; for (auto& x : m.prontos) z.add (x); o->setProperty ("prontos", z); } J::Array<J::var> pg, fx, at, ce; const char* n[] { "1-16", "17-32", "33-48", "49-64", "FX", "Grupos", "Matrizes", "DCA" };
        for (int k = 0; k < 8 + (int) m.paginas.size(); ++k) { auto* p = new J::DynamicObject(); p->setProperty ("n", k < 8 ? J::String (n[k]) : m.paginas[(size_t) (k - 8)].nome); J::Array<J::var> ids; for (auto& f : t.daPagina (k)) if (! f->oculta) ids.add (f->id); p->setProperty ("ids", ids); pg.add (J::var (p)); }
        for (auto& f : m.todas()) { if (f->oculta) continue; auto* p = new J::DynamicObject(); p->setProperty ("i", f->id); p->setProperty ("n", U (rotulo (*f).c_str())); p->setProperty ("nm", U (f->nome.c_str())); if (f->tipo == Tipo::dca) p->setProperty ("d", U (f->nome.c_str())); p->setProperty ("t", (int) f->tipo); if (m.cores.count (f->id)) p->setProperty ("c", "#" + m.cor (f->id).toDisplayString (false)); fx.add (J::var (p)); }
        for (int k = 0; k < 16; ++k) { auto& a = m.atalhos[(size_t) k]; if (a.tipo == Atalho::nada) continue; auto* p = new J::DynamicObject(); p->setProperty ("i", k); p->setProperty ("n", t.nomeAtalho (a, k)); p->setProperty ("t", a.tipo); if (a.tipo == Atalho::pagina) p->setProperty ("p", a.valor); if (a.temCor) p->setProperty ("c", "#" + a.cor.toDisplayString (false)); at.add (J::var (p)); }
        for (auto& c : m.cenas) ce.add (c.nome); { J::Array<J::var> bi; for (auto& x : Basico::info()) bi.add (U (x.nome)); o->setProperty ("bi", bi); } o->setProperty ("pags", pg); o->setProperty ("faixas", fx); o->setProperty ("atalhos", at); o->setProperty ("cenas", ce); { J::Array<J::var> en, sa; for (auto& x : nomes (true)) en.add (x); for (auto& x : nomes (false)) sa.add (x); o->setProperty ("ents", en); { J::Array<J::var> co; for (auto& x : paleta()) co.add ("#" + J::Colour (x.cor).toDisplayString (false)); o->setProperty ("cores", co); } o->setProperty ("sais", sa); } return J::JSON::toString (r, true);
    }
    J::String contarGeral() { int b = 0; for (int k = 0; k < 16; ++k) if (m.aceso (m.atalhos[(size_t) k])) b |= 1 << k; return "{\"t\":\"g\",\"a\":" + J::String (b) + ",\"cn\":" + J::String (m.cenaAtual) + ",\"so\":" + (m.motor.temSolo() ? "1" : "0") + ",\"fo\":" + (m.motor.soloNoFone() ? "1" : "0") + ",\"som\":" + (m.temSom ? "1" : "0") + "}"; }
    static int luz (const Faixa& f) { const double s = emDb (f.seg), d = s - f.alvoDb; return f.tipo != Tipo::canal || ! f.usarAuto || s < AutoTrim::mudoDb ? 0 : d > 3 ? 3 : d < -6 ? 2 : 1; }
    static int basLigado (const Faixa& f) { return (int) f.basico.ligado (Basico::hpf) | (int) f.basico.ligado (Basico::gate) << 1 | (int) f.basico.ligado (Basico::eq) << 2 | (int) f.basico.ligado (Basico::comp) << 3; }
    J::String juntar (bool todos)
    {
        J::String s; for (auto& f : m.todas()) { if (f->oculta) continue; J::String v = "[" + J::String (J::roundToInt (dbParaFader (emDb (f->vendo >= 0 ? f->vendo : f->fader)) * 10000)) + "," + (f->mudo ? "1" : "0") + "," + (f->solo ? "1" : "0") + "," + J::String (f->entradaL.load()) + "," + J::String (f->entradaR.load()) + "," + J::String (f->saida) + "," + J::String (f->saidaFis.load()) + "," + (f->fase ? "1" : "0") + "," + J::String ((int) f->dcas.load()) + "," + J::String (J::roundToInt (emDb (f->trim) * 10)) + "," + J::String (f->alvoDb.load(), 1) + "," + J::String (J::roundToInt (f->pan * 100)) + "," + J::String (luz (*f)) + "," + J::String (basLigado (*f)) + "]"; auto& a = ant[f->id]; if (! todos && a == v) continue; if (! todos) a = v; if (s.isNotEmpty()) s << ","; s << "\"" << f->id << "\":" << v; } return s;
    }
    void passo()                                          // 30 vezes por segundo, logo depois de ler os niveis
    {
        bater(); if (! ligado) return; auto cs = rede.clientes(); if (cs.empty()) { if (! vendo.empty()) { esquecer(); t.fecharEspelho(); } return; } ++conta;
        for (auto& f : m.todas()) { auto& p = pico[f->id]; p[0] = std::max ({ p[0], f->vis[0], f->vis[1] }); p[1] = std::max ({ p[1], f->vis[2], f->vis[3] }); }
        if (donoSinal && (m.motor.sinal.tipo == 0 || J::Time::getMillisecondCounter() - tSinal > 6000)) { m.motor.sinal.tipo = 0; donoSinal = 0; }      // o iPad sumiu com o ruido ligado: para sozinho
        if (conta % 15 == 0) { const auto x = "{\"t\":\"lu\",\"s\":" + J::String (m.vol.s, 1) + ",\"d\":" + J::String (m.vol.dia, 1) + ",\"x\":" + J::String (m.vol.maior, 1) + ",\"m\":" + J::String (m.vol.m, 1) + ",\"si\":" + J::String (m.motor.sinal.tipo.load()) + ",\"sl\":" + J::String (m.motor.sinal.lado.load()) + ",\"sd\":" + J::String (m.motor.sinal.db.load(), 0) + ",\"sh\":" + J::String (m.motor.sinal.hz.load(), 0) + ",\"av\":" + J::JSON::toString (J::var (m.motor.sinal.tipo > 0 ? m.avisoSinal() : J::String())) + "}"; if (x != ultLu) { ultLu = x; rede.mandar (0, x); } }
        if (conta % 8 == 0) { auto x = contarRoteiro(); if (x != ultRot) { ultRot = x; rede.mandar (0, x); } } if (t.nAvisoCaca != vistoCaca) { vistoCaca = t.nAvisoCaca; aviso (0, t.avisoCaca); }
        if (vendoP.size()) { const auto t2 = J::Time::getMillisecondCounter(); for (auto i = vendoP.begin(); i != vendoP.end();) if (t2 - i->second > 6000) { patchAnt.erase (i->first); i = vendoP.erase (i); } else ++i; }
        if (vendoP.size() && conta % 3 == 0)
        {
            m.verEntradas(); J::String x = "{\"t\":\"pn\",\"e\":["; const int q = std::min (256, nomes (true).size()); for (int i = 0; i < q; ++i) x << (i ? "," : "") << J::jlimit (0, 100, J::roundToInt ((emDb (m.visE[(size_t) i]) + 60) / .6)); x << "],\"a\":[" << (m.achar.on ? 1 : 0) << "," << m.achar.qual << "," << (m.achar.on && m.achar.calma() ? 1 : 0) << "],\"o\":["; bool um = false; for (int i = 0; i < q; ++i) if (m.orfa (i)) { x << (um ? "," : "") << i; um = true; } x << "]}"; for (auto& c : vendoP) rede.mandar (c.first, x);
            if (conta % 15 == 0) { const auto z = contarPatch(); for (auto& c : vendoP) if (patchAnt[c.first] != z) { patchAnt[c.first] = z; rede.mandar (c.first, z); } }
        }
        if (conta % 3 == 0) passoOlhos();
        if (conta % 10 == 0 && vendoConf && J::Time::getMillisecondCounter() < vendoConf) if (auto x = contarConf(); x != conf) { conf = x; rede.mandar (0, x); }
        if (conta % 6 == 0) if (auto x = contarFita(); x != fita) { fita = x; rede.mandar (0, x); }
        if (conta % 8 == 0) { auto x = contarMesa(); if (x != mesa) { const bool primeira = mesa.isEmpty(); mesa = x; if (! primeira) rede.mandar (0, x); } }
        if (auto x = juntar (false); x.isNotEmpty()) rede.mandar (0, "{\"t\":\"v\",\"f\":{" + x + "}}"); if (auto x = contarGeral(); x != geral) { geral = x; rede.mandar (0, x); }
        if (conta % 2) return;
        for (auto i = abertos.begin(); i != abertos.end();) { bool tem = false; for (auto& c : cs) tem |= c.id == i->first; if (tem) ++i; else i = abertos.erase (i); }
        for (auto& [c, a] : abertos)
        {
            if (a.faixa >= 0 && conta % 8 == 0) { auto f = m.motor.achar (a.faixa); if (! f || f->oculta) { a = {}; rede.mandar (c, "{\"t\":\"canal\",\"i\":-1}"); continue; } if (auto x = contarCanal (*f); x != a.rack) { a.rack = x; rede.mandar (c, x); } }
            if (a.faixa >= 0) if (auto f = m.motor.achar (a.faixa)) if (auto x = contarRota (*f); x != a.rota) { a.rota = x; rede.mandar (c, x); }
            if (a.faixa >= 0 && conta % 14 == 0) if (auto f = m.motor.achar (a.faixa)) { J::String s; for (auto& i : f->inserts) s << (s.isEmpty() ? "" : ",") << "\"" << i->uid << "\":" << J::String (i->ativo ? std::max (0.f, i->uso.load() * 100) : 0.f, 1); if (s != a.cpu) { a.cpu = s; rede.mandar (c, "{\"t\":\"cpu\",\"v\":{" + s + "}}"); } }
            if (a.uid) valoresPlug (c, a);
            if (a.faixa >= 0 && conta % 4 == 0) if (auto f = m.motor.achar (a.faixa)) { if (auto x = contarBasico (*f); x != a.bas) { a.bas = x; rede.mandar (c, x); } if (auto x = contarExtra (*f); x != a.ext) { a.ext = x; rede.mandar (c, x); } }
            if (a.destino > 0) mandarEnvios (c, a);
            passoEspelho (c, a, J::Time::getMillisecondCounter());
        }
        if (std::none_of (abertos.begin(), abertos.end(), [] (auto& x) { return x.second.espelho && x.second.uid; })) t.fecharEspelho();
        for (auto& c : cs) { J::String s = "{\"t\":\"n\",\"k\":" + J::String (vez[c.id]) + ",\"v\":["; bool v1 = false; for (int id : vendo[c.id]) { auto& p = pico[id]; for (float x : p) { if (v1) s << ","; v1 = true; s << J::roundToInt (J::jmax (-90.0, emDb (x))); } } rede.mandar (c.id, s + "]}"); } pico.clear();
        for (auto i = vendo.begin(); i != vendo.end();) { bool tem = false; for (auto& c : cs) tem |= c.id == i->first; if (tem) ++i; else { vez.erase (i->first); i = vendo.erase (i); } }
    }
};

struct PainelRemoto : J::Component, J::Timer
{
    Remoto& r; J::TextButton liga, troca { "Trocar senha" }; J::ComboBox end; std::vector<std::vector<bool>> qr; J::String url, lista;
    PainelRemoto (Remoto& x) : r (x)
    {
        for (J::Component* c : { (J::Component*) &liga, (J::Component*) &troca, (J::Component*) &end }) addAndMakeVisible (c); for (auto& e : Rede::enderecos()) end.addItem (e, end.getNumItems() + 1); end.setTextWhenNothingSelected ("Sem rede"); if (end.getNumItems()) end.setSelectedId (1, J::dontSendNotification);
        end.onChange = [this] { ver(); }; liga.onClick = [this] { r.por (! r.ligado); ver(); }; troca.onClick = [this] { r.novaSenha(); ver(); }; setSize (620, 400); ver(); startTimer (700);
    }
    void ver() { const bool on = r.ligado && r.erro.isEmpty(); liga.setButtonText (r.ligado ? "Desligar" : "Ligar"); liga.setColour (J::TextButton::buttonColourId, r.ligado ? Cor::campo : Cor::destaque); troca.setVisible (on); end.setVisible (on); url = "http://" + end.getText() + ":" + J::String (r.porta); qr = on && end.getNumItems() ? fazerQr ((url + "/#" + r.senha).toStdString()) : std::vector<std::vector<bool>>(); repaint(); }
    void timerCallback() override { J::String s; for (auto& c : r.rede.clientes()) s << (s.isEmpty() ? "" : ", ") << c.ip; if (s != lista) { lista = s; repaint(); } }
    void paint (J::Graphics& g) override
    {
        g.fillAll (Cor::fundo); auto a = getLocalBounds().reduced (20); a.removeFromTop (50); auto txt = [&] (const J::String& s, float h, J::Colour c, int alt) { g.setColour (c); g.setFont (J::FontOptions (h, h > 18 ? J::Font::bold : J::Font::plain)); g.drawFittedText (s, a.removeFromTop (alt), J::Justification::topLeft, 5); };
        if (! r.ligado || r.erro.isNotEmpty()) { txt (r.erro.isNotEmpty() ? U ("Não consegui ligar: ") + r.erro + "." : U ("Controle a mesa pelo iPad ou celular, na mesma rede deste Mac. O som continua todo aqui: se o Wi-Fi cair, nada muda no P.A."), 15.f, Cor::texto, 90); return; }
        auto q = a.removeFromLeft (250).withHeight (250).toFloat(); g.setColour (J::Colours::white); g.fillRoundedRectangle (q, 6); if (! qr.empty()) { const float l = q.getWidth() / (float) (qr.size() + 8); g.setColour (J::Colours::black); for (size_t y = 0; y < qr.size(); ++y) for (size_t x = 0; x < qr.size(); ++x) if (qr[y][x]) g.fillRect (q.getX() + (float) (x + 4) * l, q.getY() + (float) (y + 4) * l, l + .3f, l + .3f); }
        a.removeFromLeft (20); a.removeFromTop (44); txt (U ("Aponte a câmera do iPad para o código, ou digite no Safari:"), 14.f, Cor::fraco, 38); txt (url, 17.f, Cor::texto, 30); txt ("Senha", 14.f, Cor::fraco, 20); txt (r.senha.substring (0, 3) + " " + r.senha.substring (3), 30.f, Cor::texto, 44); txt (lista.isEmpty() ? U ("Ninguém conectado.") : "Conectado: " + lista, 14.f, lista.isEmpty() ? Cor::fraco : Cor::verde, 40);
    }
    void resized() override { auto a = getLocalBounds().reduced (20); auto b = a.removeFromTop (34); liga.setBounds (b.removeFromLeft (120)); troca.setBounds (b.removeFromRight (140)); a.removeFromTop (16); end.setBounds (a.withTrimmedLeft (270).withHeight (32)); }
};
