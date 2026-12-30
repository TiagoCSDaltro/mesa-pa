// Janela da superficie de faders: que aparelho e cada bloco de 8, e o que cada fader comanda. Incluido por Tela.h.
#pragma once
struct PainelSuperficie : J::Component, J::Timer
{
    Mesa& m; Tela& t; Superficie& s; J::ToggleButton liga { "Usar os faders da mesa ou do controlador" }, mast { U ("Fader master manda no MASTER") }; J::TextButton wing { "Achar a Wing" }, manda { U ("Reenviar posições") }, ajuda { "Como ligar" }; std::array<J::ComboBox, 4> ap, fo; J::StringArray nomes; std::vector<std::pair<int, J::String>> fontes; J::String ant;
    PainelSuperficie (Mesa& x, Tela& y) : m (x), t (y), s (x.superficie)
    {
        for (J::Component* c : { (J::Component*) &liga, (J::Component*) &mast, (J::Component*) &wing, (J::Component*) &manda, (J::Component*) &ajuda }) addAndMakeVisible (c); for (int k = 0; k < 4; ++k) { addAndMakeVisible (ap[(size_t) k]); addAndMakeVisible (fo[(size_t) k]); ap[(size_t) k].onChange = [this, k] { trocou (k); }; fo[(size_t) k].onChange = [this, k] { const int i = fo[(size_t) k].getSelectedId() - 1; if (i >= 0 && i < (int) fontes.size()) fonte (k, fontes[(size_t) i].first); }; }
        liga.setToggleState (s.ligada, J::dontSendNotification); mast.setToggleState (s.comMaster, J::dontSendNotification); liga.onClick = [this] { if (liga.getToggleState() && s.primeira() < 0) s.acharWing(); s.por (liga.getToggleState()); m.refazerMidi(); m.sujo = true; encher(); }; mast.onClick = [this] { s.comMaster = mast.getToggleState(); s.reenviar(); m.sujo = true; }; wing.onClick = [this] { s.acharWing(); if (s.primeira() < 0) t.avisar (U ("Não achei a Wing. Ligue o cabo USB e confira o DAW ENABLE nela."), 6000); else if (! s.ligada) { s.por (true); liga.setToggleState (true, J::dontSendNotification); } m.refazerMidi(); m.sujo = true; encher(); }; manda.onClick = [this] { s.reenviar(); };
        ajuda.onClick = [] { J::AlertWindow::showMessageBoxAsync (J::MessageBoxIconType::InfoIcon, "Como ligar", U ("Na Wing:\n1. Ligue o cabo USB da mesa no Mac.\n2. Em SETUP > DAW, ponha DAW ENABLE em ON, CONNECTION em USB e EMULATION em Mackie MCU.\n3. Aperte o botão DAW na superfície.\n4. Aqui, clique em Achar a Wing.\n\nEm outro controlador (X-Touch e parecidos):\n1. Ponha o aparelho no modo Mackie Control (MC ou MCU).\n2. Escolha o aparelho num dos blocos aqui.\n\nControlador simples, sem motor: use Ajustes > MIDI e ensine cada fader.")); };
        setSize (860, 560); encher(); startTimerHz (12);
    }
    void encher()
    {
        nomes = Superficie::aparelhos(); fontes = { { Superficie::tela, U ("A página aberta na tela") } }; const char* fx[] { "Canais 1-16", "Canais 17-32", "Canais 33-48", "Canais 49-64", "Efeitos (FX)", "Grupos", "Matrizes", "DCAs" }; for (int i = 0; i < 8; ++i) fontes.push_back ({ i, fx[i] }); for (size_t i = 0; i < m.paginas.size(); ++i) fontes.push_back ({ 8 + (int) i, U ("Sua página: ") + m.paginas[i].nome }); fontes.push_back ({ Superficie::escolhidas, "Fader por fader" });
        for (int k = 0; k < 4; ++k)
        {
            auto& c = ap[(size_t) k]; auto& x = s.secoes[(size_t) k]; c.clear (J::dontSendNotification); c.addItem (U ("— nenhum —"), 1); for (int i = 0; i < nomes.size(); ++i) c.addItem (nomes[i], i + 2); if (! x.usada()) c.setSelectedId (1, J::dontSendNotification); else if (const int i = nomes.indexOf (x.nome); i >= 0) c.setSelectedId (i + 2, J::dontSendNotification); else c.setText (x.nome + " (desligado)", J::dontSendNotification);
            auto& f = fo[(size_t) k]; f.clear (J::dontSendNotification); for (int i = 0; i < (int) fontes.size(); ++i) { f.addItem (fontes[(size_t) i].second, i + 1); if (fontes[(size_t) i].first == x.fonte) f.setSelectedId (i + 1, J::dontSendNotification); } f.setEnabled (x.usada());
        } repaint();
    }
    void trocou (int k) { const int i = ap[(size_t) k].getSelectedId() - 2; auto& x = s.secoes[(size_t) k]; if (i >= nomes.size()) return; const auto n = i < 0 ? J::String() : nomes[i]; if (n.isNotEmpty()) for (int q = 0; q < 4; ++q) if (q != k && s.secoes[(size_t) q].nome == n && nomes.indexOf (n) == nomes.size() - 1 - J::StringArray (nomes).indexOf (n)) s.secoes[(size_t) q].nome = {}; x.nome = n; x.chave = {}; if (i >= 0) { const auto ds = J::MidiInput::getAvailableDevices(); if (i < ds.size()) x.chave = ds[i].identifier; } if (n.isNotEmpty() && ! s.ligada) { s.ligada = true; liga.setToggleState (true, J::dontSendNotification); } s.mudou(); m.refazerMidi(); m.sujo = true; encher(); }
    void fonte (int k, int f) { auto& x = s.secoes[(size_t) k]; if (f == Superficie::escolhidas && x.fonte != f) { std::array<int, 8> v; for (int c = 0; c < 8; ++c) v[(size_t) c] = s.idEm (k, c); x.ids = v; } x.fonte = f; s.rolou.erase (f); m.sujo = true; encher(); }
    J::Rectangle<int> bloco (int k) const { return getLocalBounds().reduced (12).withTrimmedTop (76).withHeight (112).translated (0, k * 118); }
    J::Rectangle<int> casa (int k, int c) const { auto r = bloco (k).withTrimmedTop (42).reduced (8, 0).withHeight (62); const int w = r.getWidth() / 8; return { r.getX() + c * w, r.getY(), w - 5, r.getHeight() }; }
    void timerCallback() override { J::String z; for (int k = 0; k < 4; ++k) { z << (int) s.aberta (k); for (int c = 0; c < 8; ++c) { const int i = s.idEm (k, c); auto f = i >= 0 ? m.motor.achar (i) : nullptr; z << i << (f ? J::String (f->fader, 3) + (f->mudo ? "m" : "") + f->nome.c_str() : J::String()); const auto& q = s.fitas[(size_t) k][(size_t) c]; z << (int) (q.toque || J::Time::getMillisecondCounter() - q.tToque < 600); } } if (z != ant) { ant = z; repaint(); } if (Superficie::aparelhos() != nomes) encher(); }
    void mouseUp (const J::MouseEvent& e) override
    {
        for (int k = 0; k < 4; ++k) for (int c = 0; c < 8; ++c) if (s.secoes[(size_t) k].usada() && casa (k, c).contains (e.getPosition()) && casa (k, c).contains (e.getMouseDownPosition())) { menu (k, c); return; }
    }
    void menu (int k, int c)
    {
        J::PopupMenu p; J::Component::SafePointer<PainelSuperficie> q (this); auto poe = [q, k, c] (int id) { return [q, k, c, id] { if (! q) return; if (q->s.secoes[(size_t) k].fonte != Superficie::escolhidas) q->fonte (k, Superficie::escolhidas); q->s.secoes[(size_t) k].ids[(size_t) c] = id; q->m.sujo = true; q->encher(); }; }; const int at = s.idEm (k, c); p.addSectionHeader ("Fader " + J::String (k * 8 + c + 1) + " comanda"); p.addItem ("Nada", true, at < 0, poe (-1));
        for (auto [tp, n] : { std::pair<Tipo, const char*> { Tipo::canal, "Canal" }, { Tipo::bus, "Grupo" }, { Tipo::fx, "Efeito" }, { Tipo::matriz, "Matriz" }, { Tipo::dca, "DCA" } }) { J::PopupMenu z; auto por = [&] (const FaixaPtr& f) { if (f->tipo == tp && ! f->oculta) z.addItem ((tp == Tipo::canal ? J::String (f->id) + "  " : J::String()) + U (rotulo (*f).c_str()), true, at == f->id, poe (f->id)); }; for (auto& f : m.motor.faixas) por (f); for (auto& f : m.motor.dca) por (f); if (z.getNumItems()) p.addSubMenu (n, z); } p.addItem ("MASTER", true, at == 0, poe (0)); p.showMenuAsync (J::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (casa (k, c))));
    }
    void paint (J::Graphics& g) override
    {
        g.fillAll (Cor::fundo); const auto ag = J::Time::getMillisecondCounter(); for (int k = 0; k < 4; ++k)
        {
            auto b = bloco (k); const auto& x = s.secoes[(size_t) k]; const bool on = s.ligada && x.usada() && s.aberta (k); g.setColour (Cor::cartao); g.fillRoundedRectangle (b.toFloat(), 6); g.setColour (! x.usada() ? Cor::risco : on ? Cor::verde : Cor::verm); g.fillEllipse ((float) b.getX() + 10, (float) b.getY() + 15, 9, 9); g.setColour (Cor::texto); g.setFont (J::FontOptions (13.5f, J::Font::bold)); g.drawText ("Faders " + J::String (k * 8 + 1) + "-" + J::String (k * 8 + 8), b.getX() + 26, b.getY() + 6, 100, 28, J::Justification::centredLeft);
            for (int c = 0; c < 8; ++c)
            {
                auto r = casa (k, c).toFloat(); const int i = s.idEm (k, c); auto f = i >= 0 ? m.motor.achar (i) : nullptr; if (f && f->oculta) f = nullptr; const auto& q = s.fitas[(size_t) k][(size_t) c]; const bool mao = q.toque || (q.tToque && ag - q.tToque < 600); g.setColour (Cor::campo); g.fillRoundedRectangle (r, 4); if (! x.usada()) continue; g.setColour (f ? m.cor (i) : Cor::risco); g.fillRoundedRectangle (r.withHeight (4), 2);
                if (f) { auto z = r.reduced (6, 0).withTrimmedTop (r.getHeight() - 11).withHeight (5); g.setColour (Cor::medidor); g.fillRoundedRectangle (z, 2.5f); g.setColour (f->mudo ? Cor::verm : Cor::destaque); g.fillRoundedRectangle (z.withWidth (z.getWidth() * (float) dbParaFader (emDb (f->fader))), 2.5f); } g.setColour (f ? Cor::texto : Cor::fraco); g.setFont (J::FontOptions (13.f, J::Font::bold)); g.drawFittedText (f ? U (rotulo (*f).c_str()) : U ("vazio"), r.toNearestInt().reduced (4, 0).withTrimmedTop (6).withTrimmedBottom (14), J::Justification::centred, 2, .75f); if (mao) { g.setColour (Cor::verde); g.drawRoundedRectangle (r.reduced (1), 4, 2); }
            }
        }
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (12); auto a = r.removeFromTop (34); liga.setBounds (a.removeFromLeft (330)); ajuda.setBounds (a.removeFromRight (110).reduced (0, 2)); a.removeFromRight (6); manda.setBounds (a.removeFromRight (150).reduced (0, 2)); a.removeFromRight (6); wing.setBounds (a.removeFromRight (120).reduced (0, 2)); mast.setBounds (r.removeFromTop (34).removeFromLeft (330));
        for (int k = 0; k < 4; ++k) { auto b = bloco (k).removeFromTop (40).reduced (8, 5); b.removeFromLeft (118); ap[(size_t) k].setBounds (b.removeFromLeft (b.getWidth() / 2 - 4)); b.removeFromLeft (8); fo[(size_t) k].setBounds (b); }
    }
};
inline void Tela::verSuperficie() { if (jSup) { jSup->toFront (true); return; } jSup = new JanelaSolta ("Faders da mesa ou do controlador", new PainelSuperficie (m, *this), false); }
