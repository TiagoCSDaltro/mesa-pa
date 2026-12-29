// Tela do processamento proprio do canal: corte de graves, gate, equalizador e compressor. Incluido por Tela.h.
#pragma once
inline J::String txtBasico (int i, float v)
{
    auto& x = Basico::info()[(size_t) i]; const J::String un = U (x.un); if (un == "Hz") return v >= 1000 ? J::String (v / 1000, v >= 10000 ? 1 : 2) + " kHz" : J::String (J::roundToInt (v)) + " Hz";
    if (un == "dB") return (v > 0 && i != Basico::gateR && i != Basico::compG ? "+" : "") + J::String (v, 1) + " dB"; if (un == "ms") return (v < 10 ? J::String (v, 1) : J::String (J::roundToInt (v))) + " ms"; if (un == ":1") return J::String (v, 1) + ":1"; return J::String (v, 2);
}
inline double basicoPara (int i, float v) { auto& x = Basico::info()[(size_t) i]; return x.log ? std::log (v / x.min) / std::log (x.max / x.min) : (v - x.min) / (x.max - x.min); }      // valor -> 0 a 1
inline float basicoDe (int i, double p) { auto& x = Basico::info()[(size_t) i]; p = J::jlimit (0.0, 1.0, p); return x.log ? x.min * (float) std::pow (x.max / x.min, p) : x.min + (float) p * (x.max - x.min); }

#include "PainelPA.h"

struct PainelBasico : J::Component, J::Timer
{
    struct Giro : J::Component
    {
        PainelBasico& pa; int k; J::Slider s; Giro (PainelBasico& p, int i) : pa (p), k (i)
        {
            addAndMakeVisible (s); s.setSliderStyle (J::Slider::RotaryHorizontalVerticalDrag); s.setTextBoxStyle (J::Slider::NoTextBox, true, 0, 0); s.setRotaryParameters (-2.35f, 2.35f, true); s.setMouseDragSensitivity (220); s.setScrollWheelEnabled (false); auto& x = Basico::info()[(size_t) i];
            s.setNormalisableRange ({ x.min, x.max, [i] (double, double, double q) { return (double) basicoDe (i, q); }, [i] (double, double, double v) { return basicoPara (i, (float) v); } }); s.setDoubleClickReturnValue (true, x.padrao); s.setValue (pa.b().p[(size_t) i], J::dontSendNotification);
            s.onValueChange = [this] { pa.muda (k, (float) s.getValue()); };
        }
        void ler() { if (! s.isMouseButtonDown()) s.setValue (pa.b().p[(size_t) k], J::dontSendNotification); repaint(); }
        void paint (J::Graphics& g) override { auto r = getLocalBounds(); g.setColour (Cor::fraco); g.setFont (J::FontOptions (11.5f)); g.drawText (U (Basico::info()[(size_t) k].nome), r.removeFromTop (15), J::Justification::centred, false); g.setColour (Cor::texto); g.setFont (J::FontOptions (12.5f)); g.drawText (txtBasico (k, pa.b().p[(size_t) k]), r.removeFromBottom (16), J::Justification::centred, false); }
        void mouseUp (const J::MouseEvent& e) override { if (e.y > getHeight() - 18) { J::Component::SafePointer<Giro> t (this); pedirTexto (U (Basico::info()[(size_t) k].nome), J::String (pa.b().p[(size_t) k].load(), 1), [t] (J::String x) { double v; if (t && lerDb (x, v)) { t->pa.muda (t->k, (float) v); t->ler(); } }); } }
        void resized() override { s.setBounds (getLocalBounds().withTrimmedTop (15).withTrimmedBottom (16)); s.setColour (J::Slider::thumbColourId, pa.cor); }
    };
    Mesa& m; FaixaPtr f; J::Colour cor; J::OwnedArray<Giro> gs; J::TextButton lig[4]; J::TextButton zera { "Zerar tudo" }; J::Rectangle<int> graf, caixa[4]; int pega = -1; float gg = 0, gc = 0; J::TextButton bEsp { "Analisador" }, bCong { "Congelar" }, bPlug { "Com os plugins" }, bCaca { U ("Caçar microfonia") }; std::array<J::Rectangle<int>, motor::Cortes::N> chips; J::Rectangle<int> rMf; J::uint32 tEsp = 0; bool cong = false; J::Rectangle<int> faixaChips; J::String txtCortes;
    static constexpr int kLig[4] { Basico::hpf, Basico::eq, Basico::gate, Basico::comp };
    Basico& b() { return f->basico; }
    PainelBasico (Mesa& x, FaixaPtr y, J::Colour c) : m (x), f (std::move (y)), cor (c)
    {
        for (int i = 0; i < Basico::total; ++i) if (i != Basico::hpf && i != Basico::gate && i != Basico::eq && i != Basico::comp) addAndMakeVisible (gs.add (new Giro (*this, i)));
        for (int i = 0; i < 4; ++i) { addAndMakeVisible (lig[i]); lig[i].setButtonText (U (Basico::info()[(size_t) kLig[i]].nome)); lig[i].setColour (J::TextButton::buttonOnColourId, J::Colour (0xff1f9d76)); lig[i].onClick = [this, i] { muda (kLig[i], b().ligado (kLig[i]) ? 0.f : 1.f); ler(); }; }
        addAndMakeVisible (zera); zera.onClick = [this] { b().zerar(); m.sujo = true; ler(); }; ler(); startTimerHz (20);
        bCaca.setTooltip (U ("Quando um apito aparecer neste canal, faz um corte bem estreito nele, sozinho. No máximo 6 cortes de até 15 dB")); bCaca.onClick = [this] { m.porCaca (f, ! f->caca); botoes(); }; for (auto* z : { &bEsp, &bCong, &bPlug, &bCaca }) { addAndMakeVisible (z); z->setColour (J::TextButton::buttonOnColourId, corEsp.darker (.35f)); } bEsp.setTooltip (U ("Mostra as frequências do canal atrás da curva: cinza antes do equalizador, azul depois")); bPlug.setTooltip (U ("O azul passa a ser o som depois de todos os plugins do canal")); bCong.setTooltip (U ("Para o desenho para você olhar com calma. O som continua"));
        bEsp.onClick = [this] { m.verEsp = ! m.verEsp; m.guardarAjustes(); botoes(); }; bPlug.onClick = [this] { m.espPlug = ! m.espPlug; m.guardarAjustes(); botoes(); }; bCong.onClick = [this] { cong = ! cong; botoes(); }; botoes();
    }
    ~PainelBasico() override { if (m.motor.lupas[0].id == f->id) m.motor.lupas[0].id = -1; }
    void botoes() { bEsp.setToggleState (m.verEsp, J::dontSendNotification); bPlug.setToggleState (m.espPlug, J::dontSendNotification); bCong.setToggleState (cong, J::dontSendNotification); bCaca.setToggleState (f->caca, J::dontSendNotification); bPlug.setEnabled (m.verEsp); bCong.setEnabled (m.verEsp); if (m.verEsp) m.lupa (0, f->id, m.espPlug); else m.motor.lupas[0].id = -1; repaint (graf); }
    void muda (int k, float v) { b().por (k, v); if (k >= Basico::f1 && k <= Basico::q4 && ! b().ligado (Basico::eq)) { b().por (Basico::eq, 1); ler(); } m.sujo = true; repaint (graf); }
    void ler() { for (auto* g : gs) g->ler(); for (int i = 0; i < 4; ++i) lig[i].setToggleState (b().ligado (kLig[i]), J::dontSendNotification); repaint(); }
    J::String ant; void timerCallback() override { { auto s = Mesa::textoCortes (*f); if (s != txtCortes) { txtCortes = s; repaint(); } if (bCaca.getToggleState() != f->caca) botoes(); } { const auto t = J::Time::getMillisecondCounter(); const float dt = (float) std::min (.25, (t - tEsp) / 1000.0); tEsp = t; if (m.verEsp && ! cong && isShowing()) { m.lupa (0, f->id, m.espPlug); m.passoLupa (0, dt); repaint (graf); } } J::String s; for (auto& p : b().p) s << p.load() << ","; if (s != ant) { ant = s; ler(); } const float a = b().grGate, c = b().grComp; if (std::abs (a - gg) > .1f || std::abs (c - gc) > .1f) { gg = a; gc = c; repaint(); } }
    Giro* giro (int k) { for (auto* g : gs) if (g->k == k) return g; return nullptr; }
    float xDe (double hz) const { return (float) graf.getX() + (float) (std::log (hz / 20) / std::log (1000.0)) * (float) graf.getWidth(); } float yDe (double db) const { return (float) graf.getCentreY() - (float) (db / 18) * (float) graf.getHeight() / 2; }
    double hzDe (float x) const { return 20 * std::pow (1000.0, J::jlimit (0.0, 1.0, (double) (x - (float) graf.getX()) / graf.getWidth())); } double dbDe (float y) const { return ((float) graf.getCentreY() - y) * 36 / (float) graf.getHeight(); }
    J::Point<float> ponto (int i) { if (i == 0) return { xDe (b().p[Basico::hpfF]), yDe (0) }; const int k = Basico::f1 + (i - 1) * 3; return { xDe (b().p[(size_t) k]), yDe (b().p[(size_t) k + 1]) }; }
    void menuCorte (int k) { auto& u = f->cortes.v[(size_t) k]; if (u.hz <= 0) return; J::Component::SafePointer<PainelBasico> s (this); J::PopupMenu p; p.addSectionHeader (txtHz (u.hz) + "   " + J::String (u.db.load(), 0) + " dB"); p.addItem (U ("Fixo: não solta sozinho"), true, u.fixo, [s, k] { if (s) s->m.prenderCorte (*s->f, k, ! s->f->cortes.v[(size_t) k].fixo); }); p.addItem ("Soltar este", [s, k] { if (s) s->m.soltarCorte (*s->f, k); }); p.addItem ("Soltar todos", [s] { if (s) s->m.soltarCorte (*s->f, -1); }); p.showMenuAsync (J::PopupMenu::Options()); }
    void mouseDown (const J::MouseEvent& e) override { pega = -1; if (! rMf.isEmpty() && rMf.contains (e.getPosition()) && m.esp[1].mfHz > 0) { m.cortarAqui (f, m.esp[1].mfHz); return; } for (int i = 0; i < motor::Cortes::N; ++i) if (chips[(size_t) i].contains (e.getPosition())) { menuCorte (i); return; } float d = 26; if (graf.contains (e.getPosition())) for (int i = 0; i < 5; ++i) if (const float q = ponto (i).getDistanceFrom (e.position); q < d) { d = q; pega = i; } }
    void mouseDrag (const J::MouseEvent& e) override { if (pega < 0) return; if (pega == 0) { if (! b().ligado (Basico::hpf)) muda (Basico::hpf, 1); muda (Basico::hpfF, (float) hzDe (e.position.x)); } else { const int k = Basico::f1 + (pega - 1) * 3; muda (k, (float) hzDe (e.position.x)); muda (k + 1, (float) dbDe (e.position.y)); } ler(); }
    void mouseDoubleClick (const J::MouseEvent& e) override { mouseDown (e); if (pega > 0) { muda (Basico::f1 + (pega - 1) * 3 + 1, 0); ler(); } }
    void mouseWheelMove (const J::MouseEvent& e, const J::MouseWheelDetails& w) override { mouseDown (e); if (pega > 0) { const int k = Basico::q1 + (pega - 1) * 3; muda (k, b().p[(size_t) k] * std::pow (2.f, w.deltaY * 2)); ler(); } }
    void paint (J::Graphics& g) override
    {
        auto q = graf.toFloat(); g.setColour (Cor::escuro ? J::Colour (0xff080b0f) : Cor::cartao); g.fillRoundedRectangle (q, 5); g.setFont (J::FontOptions (10.f));
        for (double h : { 50., 100., 200., 500., 1000., 2000., 5000., 10000. }) { const float x = xDe (h); g.setColour (Cor::risco.withAlpha (.35f)); g.fillRect (x, q.getY(), 1.f, q.getHeight()); g.setColour (Cor::fraco); g.drawText (h >= 1000 ? J::String (J::roundToInt (h / 1000)) + "k" : J::String (J::roundToInt (h)), J::Rectangle<float> (x - 20, q.getBottom() - 14, 40, 12), J::Justification::centred); }
        for (int d : { -12, -6, 0, 6, 12 }) { g.setColour (Cor::risco.withAlpha (d ? .35f : .9f)); g.fillRect (q.getX(), yDe (d), q.getWidth(), 1.f); g.setColour (Cor::fraco); g.drawText ((d > 0 ? "+" : "") + J::String (d), J::Rectangle<float> (q.getX() + 4, yDe (d) - 13, 30, 12), J::Justification::centredLeft); }
        if (m.verEsp)
        {
            J::Graphics::ScopedSaveState s (g); g.reduceClipRegion (graf); auto& a = m.esp[0]; auto& d = m.esp[1]; g.setColour (Cor::fraco.withAlpha (.22f)); g.fillPath (espLinha (a.db, q, true)); g.setGradientFill (J::ColourGradient::vertical (corEsp.withAlpha (.6f), q.getY(), corEsp.withAlpha (.12f), q.getBottom())); g.fillPath (espLinha (d.db, q, true)); g.setColour (corEsp.withAlpha (.9f)); g.strokePath (espLinha (d.db, q, false), J::PathStrokeType (1.2f)); g.setColour (Cor::texto.withAlpha (.25f)); g.strokePath (espLinha (d.pico, q, false), J::PathStrokeType (1.f));
            rMf = {}; if (d.mfHz > 0) { const float x = xDe (d.mfHz); g.setColour (Cor::verm); g.fillRect (x - .5f, q.getY(), 1.5f, q.getHeight()); auto z = J::Rectangle<float> (x + 5, q.getY() + 5, 206, 24); if (z.getRight() > q.getRight()) z.setX (x - 211); rMf = z.toNearestInt(); g.fillRoundedRectangle (z, 4); g.setColour (J::Colours::white); g.setFont (J::FontOptions (12.5f, J::Font::bold)); g.drawText ("Microfonia?  " + txtHz (d.mfHz) + "   cortar", z, J::Justification::centred); }
        }
        std::array<Basico::Filtro, 4> e; Basico::Filtro h1, h2; float v[Basico::total]; for (size_t i = 0; i < Basico::total; ++i) v[i] = b().p[i]; const double sr = 96000; Basico::montar (e, v, sr); h1.corte (v[Basico::hpfF], .5412, sr); h2.corte (v[Basico::hpfF], 1.3066, sr); const bool le = b().ligado (Basico::eq), lh = b().ligado (Basico::hpf);
        J::Path p; bool ini = true; for (float x = q.getX(); x <= q.getRight(); x += 2) { const double hz = hzDe (x); double s = 0; if (le) for (auto& z : e) s += z.resposta (hz, sr); if (lh) s += h1.resposta (hz, sr) + h2.resposta (hz, sr); const float y = J::jlimit (q.getY() + 1, q.getBottom() - 1, yDe (s)); if (ini) p.startNewSubPath (x, y); else p.lineTo (x, y); ini = false; }
        const auto cc = Cor::escuro ? cor.brighter (.5f) : cor; g.setColour (cc.withAlpha (le || lh ? 1.f : .35f)); g.strokePath (p, J::PathStrokeType (2.2f)); { auto z = p; z.lineTo (q.getRight(), yDe (0)); z.lineTo (q.getX(), yDe (0)); z.closeSubPath(); g.setColour (cc.withAlpha (.13f)); g.fillPath (z); }
        {   // cortes de microfonia: dente vermelho no grafico e etiqueta em cima
            int xc = faixaChips.getX(); for (int k = 0; k < motor::Cortes::N; ++k) { auto& u = f->cortes.v[(size_t) k]; chips[(size_t) k] = {}; const float hz = u.hz, db = u.db; if (hz <= 0) continue; const float x = xDe (hz); J::Path d; d.addTriangle (x - 5, yDe (0), x + 5, yDe (0), x, yDe (db)); g.setColour (Cor::verm.withAlpha (.8f)); g.fillPath (d); const auto s = txtHz (hz) + (u.fixo ? U (" ●") : J::String()); g.setFont (J::FontOptions (12.f, J::Font::bold)); const int l = (int) J::GlyphArrangement::getStringWidth (g.getCurrentFont(), s) + 14; if (xc + l > faixaChips.getRight()) continue; J::Rectangle<int> c (xc, faixaChips.getY() + 2, l, faixaChips.getHeight() - 4); g.setColour (Cor::verm.withAlpha (.3f)); g.fillRoundedRectangle (c.toFloat(), 4); g.setColour (Cor::texto); g.drawText (s, c, J::Justification::centred); chips[(size_t) k] = c; xc += l + 5; }
        }
        for (int i = 0; i < 5; ++i) { const bool on = i ? le : lh; auto c = ponto (i); J::Rectangle<float> z (c.x - 10, c.y - 10, 20, 20); g.setColour (on ? cc : Cor::fosco); g.fillEllipse (z); g.setColour (J::Colours::black.withAlpha (.5f)); g.drawEllipse (z, 1); g.setColour (J::Colours::white); g.setFont (J::FontOptions (11.f, J::Font::bold)); g.drawText (i ? J::String (i) : "C", z, J::Justification::centred); }
        for (int i = 0; i < 4; ++i) { g.setColour (Cor::cartao); g.fillRoundedRectangle (caixa[i].toFloat(), 6); }
        auto gr = [&] (J::Rectangle<int> c, float db, float max) { auto z = c.removeFromRight (18).reduced (4, 40).toFloat(); g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.6f) : Cor::medidor); g.fillRect (z); g.setColour (Cor::ambar); g.fillRect (z.withHeight (z.getHeight() * J::jlimit (0.f, 1.f, -db / max))); g.setColour (Cor::fraco); g.setFont (J::FontOptions (10.f)); g.drawText ((db > -10 ? J::String (db, 1) : J::String (J::roundToInt (db))), J::Rectangle<float> (z.getX() - 12, z.getBottom() + 3, z.getWidth() + 24, 12), J::Justification::centred); };
        gr (caixa[2], gg, 40); gr (caixa[3], gc, 20);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (6); const int alt = J::jlimit (82, 116, r.getHeight() / 7); { auto t = r.removeFromTop (28).withTrimmedBottom (4); bPlug.setBounds (t.removeFromRight (128)); t.removeFromRight (5); bCong.setBounds (t.removeFromRight (90)); t.removeFromRight (5); bEsp.setBounds (t.removeFromRight (100)); bCaca.setBounds (t.removeFromLeft (136)); t.removeFromLeft (6); faixaChips = t; } graf = r.removeFromTop (std::max (120, r.getHeight() - 3 * (alt + 32) - 18)); r.removeFromTop (6); const int cab = 30;
        auto linha = [&] { auto x = r.removeFromTop (alt + cab); r.removeFromTop (6); return x; }; auto poe = [&] (int c, J::Rectangle<int> q, std::initializer_list<int> ks, int folga) { caixa[c] = q; q = q.reduced (6, 4); lig[c].setBounds (q.removeFromTop (24).removeFromLeft (std::min (150, q.getWidth()))); q.removeFromTop (2); q.removeFromRight (folga); const int w = q.getWidth() / (int) ks.size(); for (int k : ks) if (auto* g = giro (k)) g->setBounds (q.removeFromLeft (w)); };
        auto a = linha(); poe (0, a.removeFromLeft (a.getWidth() / 5), { Basico::hpfF }, 0); a.removeFromLeft (6); auto a1 = a; caixa[1] = a.withHeight (alt + cab); { auto q = a1.reduced (6, 4); lig[1].setBounds (q.removeFromTop (24).removeFromLeft (150)); zera.setBounds (q.withY (a1.getY() + 4).withHeight (24).removeFromRight (100)); q.removeFromTop (2); const int w = q.getWidth() / 12; for (int k = Basico::f1; k <= Basico::q4; ++k) if (auto* g = giro (k)) g->setBounds (q.removeFromLeft (w)); }
        a = linha(); poe (2, a, { Basico::gateT, Basico::gateR, Basico::gateS }, 26); a = linha(); poe (3, a, { Basico::compT, Basico::compR, Basico::compA, Basico::compS, Basico::compG }, 26);
    }
};

struct LuzBasico : J::Component, J::SettableTooltipClient      // na faixa: o que esta ligado; clique abre
{
    Faixa& f; std::function<void()> abrir; int ant = -1; LuzBasico (Faixa& x) : f (x) { setTooltip (U ("Corte de graves, gate, equalizador e compressor da própria mesa")); setRepaintsOnMouseActivity (true); }
    int estado() const { int e = 0; const int k[] { Basico::hpf, Basico::gate, Basico::eq, Basico::comp }; for (int i = 0; i < 4; ++i) e |= f.basico.ligado (k[i]) << i; if (f.basico.grGate < -3) e |= 16; if (f.basico.grComp < -.5f) e |= 32; return e; }
    void medir() { const int e = estado(); if (e != ant) { ant = e; repaint(); } }
    void paint (J::Graphics& g) override { const int e = estado(); const char* n[] { "HP", "G", "EQ", "C" }; const float w = (float) getWidth() / 4; for (int i = 0; i < 4; ++i) { J::Rectangle<float> r ((float) i * w, 0, w - 2, (float) getHeight()); const bool on = e >> i & 1; g.setColour (on ? (i == 1 && (e & 16) ? Cor::verm : i == 3 && (e & 32) ? Cor::ambar.darker (.1f) : J::Colour (0xff1f9d76)) : Cor::escuro ? J::Colours::black.withAlpha (isMouseOver() ? .5f : .32f) : Cor::medidor); g.fillRoundedRectangle (r, 3); g.setColour (on ? J::Colours::white : Cor::fraco); g.setFont (J::FontOptions (9.5f, J::Font::bold)); g.drawText (n[i], r, J::Justification::centred, false); } }
    void mouseUp (const J::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && abrir) abrir(); }
};
