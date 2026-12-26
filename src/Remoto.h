// Liga a rede com a mesa: aplica o que o iPad manda e conta para ele o que mudou. Tudo na linha da tela.
#pragma once
#include "Rede.h"
#include "Tela.h"
struct Remoto : J::AsyncUpdater
{
    Mesa& m; Tela& t; Rede rede; bool ligado = false; int porta = 8090; J::String senha, chave, erro; std::map<int, std::vector<int>> vendo; std::map<int, int> vez; std::map<int, std::array<float, 2>> pico; std::map<int, J::String> ant; J::String mesa, geral; int conta = 0;
    static J::File arq() { return pastaDados().getChildFile ("remoto.xml"); }
    Remoto (Mesa& x, Tela& y) : m (x), t (y)
    {
        if (auto e = J::parseXML (arq())) { ligado = e->getBoolAttribute ("ligado"); porta = J::jlimit (1024, 65000, e->getIntAttribute ("porta", 8090)); senha = e->getStringAttribute ("senha"); chave = e->getStringAttribute ("chave"); }
        if (senha.length() != 6 || chave.length() < 32) { senha = Rede::sorteio (6, true); chave = Rede::sorteio (40, false); } rede.chegou = [this] { triggerAsyncUpdate(); }; if (ligado) erro = rede.ligar (porta, senha, chave);
    }
    ~Remoto() override { rede.desligar(); cancelPendingUpdate(); }
    void guardar() { J::XmlElement e ("REMOTO"); e.setAttribute ("ligado", ligado); e.setAttribute ("porta", porta); e.setAttribute ("senha", senha); e.setAttribute ("chave", chave); gravarSeguro (e, arq()); }
    void por (bool on) { ligado = on; erro.clear(); if (on) erro = rede.ligar (porta, senha, chave); else rede.desligar(); esquecer(); guardar(); }
    void novaSenha() { senha = Rede::sorteio (6, true); chave = Rede::sorteio (40, false); por (ligado); }      // desconecta todos
    void esquecer() { vendo.clear(); vez.clear(); ant.clear(); mesa.clear(); geral.clear(); }

    void handleAsyncUpdate() override
    {
        Rede::Pedido p; std::set<int> mexidas; bool tudo = false;
        while (rede.pegar (p))
        {
            auto& d = p.dados; const auto o = d["c"].toString(); const int i = d["i"].isInt() ? (int) d["i"] : -1; const double v = (double) d["v"]; auto f = m.motor.achar (i); if (f && f->oculta) f = nullptr;
            if (o == "novo") { rede.mandar (p.cliente, contarMesa()); rede.mandar (p.cliente, contarGeral()); rede.mandar (p.cliente, "{\"t\":\"v\",\"f\":{" + juntar (true) + "}}"); }
            else if (o == "ver") { auto& l = vendo[p.cliente]; l.clear(); if (auto* a = d["ids"].getArray()) for (auto& x : *a) if (l.size() < 80) l.push_back ((int) x); vez[p.cliente] = (int) d["k"]; }
            else if (o == "fader" && f && std::isfinite (v)) { f->fader = ganho (faderParaDb (J::jlimit (0.0, 1.0, v))); m.sujo = true; mexidas.insert (i); }
            else if (o == "mudo" && f) { f->mudo = (bool) d["v"]; m.sujo = true; tudo = true; }
            else if (o == "solo" && f && f->tipo != Tipo::master && f->tipo != Tipo::matriz) { if (f->solo != (bool) d["v"]) t.solar (f, false); }
            else if (o == "semSolo") t.tirarSolos();
            else if (o == "atalho" && i >= 0 && i < 16 && m.atalhos[(size_t) i].tipo != Atalho::nada && m.atalhos[(size_t) i].tipo != Atalho::pagina) t.executar (i);
            else if (o == "cena" && i >= 0 && i < (int) m.cenas.size() && d["n"].toString() == m.cenas[(size_t) i].nome) t.carregarCena (i);      // o nome confere: a lista pode ter mudado
        }
        if (tudo) t.textos(); else for (int i : mexidas) t.mostrarValores (i);
    }
    J::String contarMesa()
    {
        auto* o = new J::DynamicObject(); J::var r (o); o->setProperty ("t", "mesa"); J::Array<J::var> pg, fx, at, ce; const char* n[] { "1-16", "17-32", "33-48", "49-64", "FX", "Grupos", "Matrizes", "DCA" };
        for (int k = 0; k < 8 + (int) m.paginas.size(); ++k) { auto* p = new J::DynamicObject(); p->setProperty ("n", k < 8 ? J::String (n[k]) : m.paginas[(size_t) (k - 8)].nome); J::Array<J::var> ids; for (auto& f : t.daPagina (k)) if (! f->oculta) ids.add (f->id); p->setProperty ("ids", ids); pg.add (J::var (p)); }
        for (auto& f : m.todas()) { if (f->oculta) continue; auto* p = new J::DynamicObject(); p->setProperty ("i", f->id); p->setProperty ("n", U (rotulo (*f).c_str())); if (f->tipo == Tipo::dca) p->setProperty ("d", U (f->nome.c_str())); p->setProperty ("t", (int) f->tipo); if (m.cores.count (f->id)) p->setProperty ("c", "#" + m.cor (f->id).toDisplayString (false)); fx.add (J::var (p)); }
        for (int k = 0; k < 16; ++k) { auto& a = m.atalhos[(size_t) k]; if (a.tipo == Atalho::nada) continue; auto* p = new J::DynamicObject(); p->setProperty ("i", k); p->setProperty ("n", t.nomeAtalho (a, k)); p->setProperty ("t", a.tipo); if (a.tipo == Atalho::pagina) p->setProperty ("p", a.valor); if (a.temCor) p->setProperty ("c", "#" + a.cor.toDisplayString (false)); at.add (J::var (p)); }
        for (auto& c : m.cenas) ce.add (c.nome); o->setProperty ("pags", pg); o->setProperty ("faixas", fx); o->setProperty ("atalhos", at); o->setProperty ("cenas", ce); return J::JSON::toString (r, true);
    }
    J::String contarGeral() { int b = 0; for (int k = 0; k < 16; ++k) if (m.aceso (m.atalhos[(size_t) k])) b |= 1 << k; return "{\"t\":\"g\",\"a\":" + J::String (b) + ",\"cn\":" + J::String (m.cenaAtual) + ",\"so\":" + (m.motor.temSolo() ? "1" : "0") + ",\"fo\":" + (m.motor.soloNoFone() ? "1" : "0") + ",\"som\":" + (m.placa.getCurrentAudioDevice() ? "1" : "0") + "}"; }
    J::String juntar (bool todos)
    {
        J::String s; for (auto& f : m.todas()) { if (f->oculta) continue; J::String v = "[" + J::String (J::roundToInt (dbParaFader (emDb (f->fader)) * 10000)) + "," + (f->mudo ? "1" : "0") + "," + (f->solo ? "1" : "0") + "]"; auto& a = ant[f->id]; if (! todos && a == v) continue; if (! todos) a = v; if (s.isNotEmpty()) s << ","; s << "\"" << f->id << "\":" << v; } return s;
    }
    void passo()                                          // 30 vezes por segundo, logo depois de ler os niveis
    {
        if (! ligado) return; auto cs = rede.clientes(); if (cs.empty()) { if (! vendo.empty()) esquecer(); return; } ++conta;
        for (auto& f : m.todas()) { auto& p = pico[f->id]; p[0] = std::max ({ p[0], f->vis[0], f->vis[1] }); p[1] = std::max ({ p[1], f->vis[2], f->vis[3] }); }
        if (conta % 8 == 0) { auto x = contarMesa(); if (x != mesa) { const bool primeira = mesa.isEmpty(); mesa = x; if (! primeira) rede.mandar (0, x); } }
        if (auto x = juntar (false); x.isNotEmpty()) rede.mandar (0, "{\"t\":\"v\",\"f\":{" + x + "}}"); if (auto x = contarGeral(); x != geral) { geral = x; rede.mandar (0, x); }
        if (conta % 2) return;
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
