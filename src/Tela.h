// Tela da mesa: visual claro, cor por instrumento.
#pragma once
#include "Atualizador.h"
#include <set>
inline J::String U (const char* s) { return J::String::fromUTF8 (s); }
#define U8(x) x

namespace Cor { const J::Colour fundo { 0xffe9ecf0 }, cartao { 0xffffffff }, linha { 0xffd5dae1 }, texto { 0xff222b36 }, fraco { 0xff6b7683 }, campo { 0xfff3f5f8 },
                verde { 0xff35a765 }, ambar { 0xffe0a21b }, verm { 0xffd8403a }; }
constexpr int kInserts = 8, kLarg = 104;

inline double faderParaDb (double p) { return p <= 0 ? -90 : p < .25 ? -90 + 50 * p / .25 : p < .5 ? -40 + 20 * (p - .25) / .25 : p < .75 ? -20 + 20 * (p - .5) / .25 : 10 * (p - .75) / .25; }
inline double dbParaFader (double d) { return d <= -90 ? 0 : d < -40 ? .25 * (d + 90) / 50 : d < -20 ? .25 + .25 * (d + 40) / 20 : d < 0 ? .5 + .25 * (d + 20) / 20 : .75 + .25 * d / 10; }
inline float ganho (double db) { return db <= -89.9 ? 0.f : (float) J::Decibels::decibelsToGain (db); }
inline double emDb (float g) { return J::Decibels::gainToDecibels ((double) g, -90.0); }
inline J::String txtDb (double d) { return d <= -89.9 ? U ("-∞") : (d > 0.05 ? "+" : "") + J::String (d, 1); }

struct Visu : J::LookAndFeel_V4
{
    Visu()
    {
        setColour (J::TextButton::buttonColourId, Cor::campo); setColour (J::TextButton::textColourOffId, Cor::texto); setColour (J::TextButton::textColourOnId, J::Colours::white);
        setColour (J::ResizableWindow::backgroundColourId, Cor::fundo); setColour (J::Label::textColourId, Cor::texto); setColour (J::ScrollBar::thumbColourId, J::Colour (0xffaab3bf));
        setColour (J::PopupMenu::backgroundColourId, Cor::cartao); setColour (J::PopupMenu::textColourId, Cor::texto); setColour (J::PopupMenu::headerTextColourId, Cor::fraco);
        setColour (J::PopupMenu::highlightedBackgroundColourId, J::Colour (0xffdfe7f5)); setColour (J::PopupMenu::highlightedTextColourId, Cor::texto);
        setColour (J::ComboBox::backgroundColourId, Cor::cartao); setColour (J::ComboBox::textColourId, Cor::texto); setColour (J::ComboBox::outlineColourId, Cor::linha); setColour (J::ComboBox::arrowColourId, Cor::fraco);
        setColour (J::ListBox::backgroundColourId, Cor::cartao); setColour (J::ListBox::textColourId, Cor::texto);
        setColour (J::AlertWindow::backgroundColourId, Cor::cartao); setColour (J::AlertWindow::textColourId, Cor::texto); setColour (J::TextEditor::backgroundColourId, Cor::campo); setColour (J::TextEditor::textColourId, Cor::texto);
        setColour (J::ToggleButton::textColourId, Cor::texto); setColour (J::ToggleButton::tickColourId, Cor::texto);
    }
    void drawButtonBackground (J::Graphics& g, J::Button& b, const J::Colour& c, bool sobre, bool baixo) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (.5f); g.setColour (baixo ? c.darker (.12f) : sobre ? c.darker (.04f) : c); g.fillRoundedRectangle (r, 5);
        if (c == Cor::campo) { g.setColour (Cor::linha); g.drawRoundedRectangle (r, 5, 1); }
    }
    J::Font getTextButtonFont (J::TextButton&, int h) override { return J::FontOptions (J::jmin (13.f, (float) h * .6f)); }
    void drawLinearSlider (J::Graphics& g, int x, int y, int w, int h, float pos, float, float, J::Slider::SliderStyle st, J::Slider& s) override
    {
        const auto cor = s.findColour (J::Slider::thumbColourId);
        if (st == J::Slider::LinearVertical)
        {
            const float cx = (float) x + (float) w * .5f; g.setColour (J::Colour (0xffc9d0d9)); g.fillRoundedRectangle (cx - 2, (float) y, 4, (float) h, 2);
            g.setFont (J::FontOptions (9.f));
            for (int d : { 10, 5, 0, -5, -10, -20, -40 }) { const float yy = (float) y + (float) h * (float) (1 - dbParaFader (d)); g.setColour (d == 0 ? Cor::fraco : J::Colour (0xffc3cad3)); g.fillRect (cx - 12, yy - .5f, 7.f, d == 0 ? 2.f : 1.f); g.fillRect (cx + 5, yy - .5f, 7.f, d == 0 ? 2.f : 1.f); }
            J::Rectangle<float> cap (cx - 15, pos - 15, 30, 30); g.setColour (J::Colours::black.withAlpha (.16f)); g.fillRoundedRectangle (cap.translated (0, 2), 6);
            g.setColour (J::Colours::white); g.fillRoundedRectangle (cap, 6); g.setColour (cor); g.drawRoundedRectangle (cap.reduced (.75f), 6, 1.5f); g.fillRect (cap.withSizeKeepingCentre (22, 3));
        }
        else
        {
            auto r = J::Rectangle<int> (x, y, w, h).toFloat().withSizeKeepingCentre ((float) w, 4); g.setColour (J::Colour (0xffc9d0d9)); g.fillRoundedRectangle (r, 2);
            const float zero = s.getProperties().contains ("cheio") ? r.getX() : r.getX() + r.getWidth() * (float) s.valueToProportionOfLength (0); g.setColour (cor); g.fillRect (J::Rectangle<float>::leftTopRightBottom (std::min (zero, pos), r.getY(), std::max (zero, pos), r.getBottom()));
            g.fillEllipse (pos - 6, r.getCentreY() - 6, 12, 12);
        }
    }
    int getSliderThumbRadius (J::Slider& s) override { return s.isVertical() ? 15 : 7; }
};

struct Regua : J::Component                        // medidor vertical estereo
{
    float v[2] { -90, -90 }; bool clip = false; J::uint32 tClip = 0;
    void por (float a, float b)
    {
        float n[2] { a, b }; for (int i = 0; i < 2; ++i) { const float d = (float) emDb (n[i]); v[i] = std::max (d, v[i] - 1.2f); if (d >= -0.1f) { clip = true; tClip = J::Time::getMillisecondCounter(); } }
        if (clip && J::Time::getMillisecondCounter() - tClip > 2000) clip = false; repaint();
    }
    void paint (J::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat(); const float w = (r.getWidth() - 2) / 2;
        for (int i = 0; i < 2; ++i)
        {
            J::Rectangle<float> c (r.getX() + (float) i * (w + 2), 6, w, r.getHeight() - 6); g.setColour (J::Colour (0xffdde2e8)); g.fillRoundedRectangle (c, 1.5f);
            const float p = J::jlimit (0.f, 1.f, (v[i] + 60) / 60); auto f = c.removeFromBottom (c.getHeight() * p); g.setColour (v[i] > -3 ? Cor::verm : v[i] > -12 ? Cor::ambar : Cor::verde); g.fillRoundedRectangle (f, 1.5f);
        }
        g.setColour (clip ? Cor::verm : J::Colour (0xffcdd4dc)); g.fillRoundedRectangle (0, 0, r.getWidth(), 4, 2);
    }
};

inline J::Array<J::PluginDescription> varrerUm (J::AudioPluginFormat& f, const J::String& id)
{
    J::Array<J::PluginDescription> achou; J::TemporaryFile t (".xml"); J::ChildProcess c;
    if (c.start (J::StringArray { J::File::getSpecialLocation (J::File::currentExecutableFile).getFullPathName(), "--varrer", f.getName(), id, t.getFile().getFullPathName() }, 0))
    { if (! c.waitForProcessToFinish (180000)) c.kill(); }
    if (auto x = J::parseXML (t.getFile())) for (auto* e : x->getChildIterator()) { J::PluginDescription d; if (d.loadFromXml (*e)) achou.add (d); }
    return achou;
}
struct Varredura : J::Thread
{
    Mesa& m; J::CriticalSection tr; J::String texto; std::atomic<bool> acabou { false };
    Varredura (Mesa& x) : Thread ("varredura"), m (x) { startThread (J::Thread::Priority::low); }
    ~Varredura() override { stopThread (200000); }
    void run() override
    {
        for (auto* f : m.formatos.getFormats())
        {
            auto ids = f->searchPathsForPlugins (f->getDefaultLocationsToSearch(), true, false);
            for (int i = 0; i < ids.size() && ! threadShouldExit(); ++i)
            {
                { const J::ScopedLock l (tr); texto = f->getName() + "  " + J::String (i + 1) + "/" + J::String (ids.size()) + "  " + f->getNameOfPluginFromIdentifier (ids[i]); }
                if (m.lista.isListingUpToDate (ids[i], *f)) continue;
                for (auto& d : varrerUm (*f, ids[i])) m.lista.addType (d);
            }
        }
        if (auto x = m.lista.createXml()) gravarSeguro (*x, pastaDados().getChildFile ("plugins.xml"));
        acabou = true;
    }
    J::String ler() { const J::ScopedLock l (tr); return texto; }
};

struct JanelaPlugin : J::DocumentWindow
{
    std::shared_ptr<Insert> ins; Mesa& m; std::function<void()> fechou;
    JanelaPlugin (Mesa& me, std::shared_ptr<Insert> i, const J::String& t, J::Colour c) : DocumentWindow (t, c, closeButton), ins (std::move (i)), m (me)
    {
        auto* p = plug (ins)->inst.get(); auto* e = p->createEditorIfNeeded(); if (! e) e = new J::GenericAudioProcessorEditor (*p);
        setUsingNativeTitleBar (true); setContentOwned (e, true); setResizable (e->isResizable(), false); setAlwaysOnTop (true); centreWithSize (getWidth(), getHeight()); setVisible (true);
    }
    ~JanelaPlugin() override { clearContentComponent(); }
    void closeButtonPressed() override { plug (ins)->lerEstado(); m.sujo = true; auto f = fechou; if (f) f(); }
};

class Tela;
struct BotaoInsert : J::Component
{
    std::function<void()> abrir, ligar, menu; J::String nome; int estado = 0;   // 0 vazio 1 ligado 2 desligado 3 falhou/ausente
    J::Colour cor;
    void paint (J::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0, 1); g.setColour (estado == 0 ? Cor::campo : estado == 1 ? cor.withAlpha (.16f) : estado == 3 ? Cor::verm.withAlpha (.18f) : J::Colour (0xffe6e9ee)); g.fillRoundedRectangle (r, 4);
        if (! estado) { g.setColour (J::Colour (0xffaab3bf)); g.setFont (J::FontOptions (14.f)); g.drawText ("+", r, J::Justification::centred); return; }
        g.setColour (estado == 1 ? cor : estado == 3 ? Cor::verm : J::Colour (0xffb4bcc7)); g.fillEllipse (r.getX() + 5, r.getCentreY() - 4, 8, 8);
        g.setColour (estado == 1 ? Cor::texto : Cor::fraco); g.setFont (J::FontOptions (11.5f)); g.drawText (nome, r.withTrimmedLeft (17).withTrimmedRight (3), J::Justification::centredLeft, true);
    }
    void mouseUp (const J::MouseEvent& e) override
    { if (! getLocalBounds().contains (e.getPosition())) return; if (estado && (e.mods.isPopupMenu() || e.getLengthOfMousePress() > 500)) menu(); else if (estado && e.x < 17) ligar(); else abrir(); }
};

struct PainelAuto : J::Component, J::ListBoxModel, J::Timer   // AutoTrim geral, no master
{
    Mesa& m; std::function<void()> mudou; J::TextButton medir, aplicar { "Aplicar trims" }, desfaz { "Desfazer" }; J::ListBox lista { {}, this }; J::Label msg; std::vector<FaixaPtr> fs;
    PainelAuto (Mesa& x, std::function<void()> f) : m (x), mudou (std::move (f))
    {
        for (J::Component* c : { (J::Component*) &medir, (J::Component*) &aplicar, (J::Component*) &desfaz, (J::Component*) &lista, (J::Component*) &msg }) addAndMakeVisible (c);
        lista.setRowHeight (30); medir.onClick = [this] { if (m.autotrim.medindo) m.autotrim.terminar (m.motor); else m.autotrim.comecar(); timerCallback(); };
        aplicar.onClick = [this] { const int n = m.autotrim.aplicar (m.motor); m.sujo = true; mudou(); msg.setText (J::String (n) + U (" canais ajustados. Meça de novo para conferir."), J::dontSendNotification); };
        desfaz.onClick = [this] { m.autotrim.voltar (m.motor); m.sujo = true; mudou(); }; msg.setText (U ("Peça para a banda tocar forte e clique em Medir. Nada muda no som até você aplicar."), J::dontSendNotification);
        startTimerHz (10); setSize (700, 560); timerCallback();
    }
    void timerCallback() override
    {
        auto& a = m.autotrim; if (a.medindo && a.progresso() >= 1.f) { a.terminar (m.motor); msg.setText (U ("Medição pronta. Confira e aplique se quiser."), J::dontSendNotification); }
        fs.clear(); for (auto& f : m.motor.faixas) if (f->tipo == Tipo::canal && f->entradaL >= 0) fs.push_back (f);
        medir.setButtonText (a.medindo ? "Parar (" + J::String (J::roundToInt (a.progresso() * 100)) + "%)" : "Medir (30 s)"); aplicar.setEnabled (! a.medindo && ! a.med.empty()); desfaz.setEnabled (! a.desfazer.empty()); lista.updateContent(); lista.repaint();
    }
    int getNumRows() override { return (int) fs.size(); }
    void paintListBoxItem (int i, J::Graphics& g, int w, int h, bool) override
    {
        if (i >= (int) fs.size()) return; auto& f = *fs[(size_t) i]; auto it = m.autotrim.med.find (f.id); const bool tem = it != m.autotrim.med.end();
        g.setColour (i % 2 ? Cor::campo : Cor::cartao); g.fillRect (0, 0, w, h); g.setColour (m.cores[f.id]); g.fillRoundedRectangle (6, 6, 6, (float) h - 12, 3);
        auto t = [&] (int x, int l, const J::String& s, J::Colour c) { g.setColour (c); g.setFont (J::FontOptions (13.f)); g.drawText (s, x, 0, l, h, J::Justification::centredLeft, true); };
        t (20, 160, U (f.nome.c_str()), Cor::texto); t (190, 80, tem && it->second.pico > 0 ? txtDb (emDb (it->second.pico)) : U ("—"), Cor::texto); t (280, 80, J::String (f.alvoDb.load(), 0), Cor::texto); t (360, 80, txtDb (emDb (f.trim)), Cor::texto);
        if (! tem || m.autotrim.medindo) return; const auto& x = it->second; const double falta = x.sugerido - emDb (f.trim); const bool bom = x.estado == AutoTrim::ok && std::abs (falta) <= 1;
        if (x.estado == AutoTrim::ok || x.estado == AutoTrim::clipou) t (440, 80, txtDb (x.sugerido), Cor::texto);
        const char* s[] { "", "", "Sem sinal", "Clipou na entrada", "Fora do alcance: ajuste na mesa", "Fora do AutoTrim" };
        t (520, 175, x.estado == AutoTrim::ok ? (bom ? U ("Certo") : U ("Mudar ") + txtDb (falta) + " dB") : U (s[x.estado]), bom ? Cor::verde : x.estado == AutoTrim::ok ? Cor::ambar.darker (.25f) : x.estado == AutoTrim::clipou || x.estado == AutoTrim::alcance ? Cor::verm : Cor::fraco);
    }
    void paint (J::Graphics& g) override
    {
        g.fillAll (Cor::fundo); g.setColour (Cor::fraco); g.setFont (J::FontOptions (12.f)); int x[] { 28, 198, 288, 368, 448, 528 }; const char* n[] { "Canal", "Pico entrada", "Alvo", "Trim atual", "Sugerido", "Resultado" };
        for (int i = 0; i < 6; ++i) g.drawText (n[i], x[i], 82, 110, 20, J::Justification::centredLeft);
    }
    void resized() override { auto r = getLocalBounds().reduced (8); auto t = r.removeFromTop (34); medir.setBounds (t.removeFromLeft (140)); t.removeFromLeft (6); aplicar.setBounds (t.removeFromLeft (130)); t.removeFromLeft (6); desfaz.setBounds (t.removeFromLeft (100)); r.removeFromTop (4); msg.setBounds (r.removeFromTop (28)); r.removeFromTop (28); lista.setBounds (r); }
};

struct Marcas : J::Component                         // lista de marcar (DCA, canais da pagina)
{
    struct Item { J::String nome; J::Colour cor; bool on; std::function<void (bool)> f; };
    J::OwnedArray<J::TextButton> bs; std::vector<Item> itens; int col;
    Marcas (std::vector<Item> v, int colunas) : itens (std::move (v)), col (colunas)
    {
        for (auto& i : itens)
        {
            auto* b = bs.add (new J::TextButton (i.nome)); addAndMakeVisible (b); b->setClickingTogglesState (true); b->setToggleState (i.on, J::dontSendNotification);
            b->setColour (J::TextButton::buttonOnColourId, i.cor); b->onClick = [b, f = i.f] { f (b->getToggleState()); };
        }
        setSize (col * 98 + 8, ((int) itens.size() + col - 1) / col * 30 + 8);
    }
    void resized() override { for (int i = 0; i < bs.size(); ++i) bs[i]->setBounds (6 + i % col * 98, 6 + i / col * 30, 94, 26); }
};

struct PainelEnvios : J::Component                   // envios de uma faixa para grupos, FX e matrizes
{
    struct Linha : J::Component
    {
        Mesa& m; FaixaPtr de, para; J::Slider s; J::TextButton pre { "POS" }; J::Label v;
        Linha (Mesa& x, FaixaPtr a, FaixaPtr b) : m (x), de (std::move (a)), para (std::move (b))
        {
            for (J::Component* c : { (J::Component*) &s, (J::Component*) &pre, (J::Component*) &v }) addAndMakeVisible (c);
            auto e = m.motor.envio (de->id, para->id, false); s.setSliderStyle (J::Slider::LinearHorizontal); s.setTextBoxStyle (J::Slider::NoTextBox, true, 0, 0); s.setSliderSnapsToMousePosition (false); s.setScrollWheelEnabled (false);
            s.setNormalisableRange ({ -90, 10, [] (double, double, double p) { return faderParaDb (p); }, [] (double, double, double d) { return dbParaFader (d); } });
            s.setValue (e ? emDb (e->nivel) : -90, J::dontSendNotification); s.setColour (J::Slider::thumbColourId, m.cores[para->id]); s.setDoubleClickReturnValue (true, 0); s.getProperties().set ("cheio", true);
            s.onValueChange = [this] { if (auto q = m.motor.envio (de->id, para->id, s.getValue() > -89.9)) q->nivel = ganho (s.getValue()); m.sujo = true; textos(); };
            s.onDragEnd = [this] { if (s.getValue() <= -89.9) m.motor.tirarEnvio (de->id, para->id); };
            pre.onClick = [this] { if (auto q = m.motor.envio (de->id, para->id, true)) q->pre = ! q->pre; m.sujo = true; textos(); }; pre.setColour (J::TextButton::buttonOnColourId, Cor::ambar); textos();
        }
        void textos() { auto e = m.motor.envio (de->id, para->id, false); const bool p = e && e->pre; pre.setToggleState (p, J::dontSendNotification); pre.setButtonText (p ? "PRE" : "POS"); v.setText (txtDb (s.getValue()), J::dontSendNotification); }
        void paint (J::Graphics& g) override { g.setColour (m.cores[para->id]); g.fillRoundedRectangle (4, 5, 96, (float) getHeight() - 10, 4); g.setColour (J::Colours::white); g.setFont (J::FontOptions (12.f)); g.drawText (U (para->nome.c_str()), 8, 5, 88, getHeight() - 10, J::Justification::centred, true); }
        void resized() override { auto r = getLocalBounds().withTrimmedLeft (106); pre.setBounds (r.removeFromRight (46).reduced (2, 5)); v.setBounds (r.removeFromRight (48)); s.setBounds (r); }
    };
    J::Viewport vp; J::Component c; J::OwnedArray<Linha> ls;
    PainelEnvios (Mesa& m, FaixaPtr de)
    {
        for (auto t : { Tipo::fx, Tipo::bus, Tipo::matriz }) for (auto& f : m.motor.faixas)
            if (f->tipo == t && (m.motor.envio (de->id, f->id, false) || m.motor.podeEnviar (de->id, f->id))) { auto* l = ls.add (new Linha (m, de, f)); c.addAndMakeVisible (l); l->setBounds (0, (ls.size() - 1) * 34, 396, 34); }
        c.setSize (396, ls.size() * 34); vp.setViewedComponent (&c, false); addAndMakeVisible (vp); setSize (412, std::min (ls.size() * 34, 480));
    }
    void resized() override { vp.setBounds (getLocalBounds()); }
};

struct FaixaUI : J::Component
{
    Mesa& m; FaixaPtr f; Tela& tela; J::Slider trim, pan, fader; J::TextButton ent, sai, mudo { "MUTE" }, alvo, fase { U ("Ø") }, env { "Envios" }, bdca { "DCA" }; int luz = 0, luzAntes = -1; Regua mE, mS; BotaoInsert ins[kInserts]; J::Label valor; J::Rectangle<int> cab;
    FaixaUI (Mesa&, FaixaPtr, Tela&);
    J::Colour cor() const { auto i = m.cores.find (f->id); return i == m.cores.end() ? Cor::fraco : i->second; }
    bool e (Tipo t) const { return f->tipo == t; }
    void textos(); void medir(); void resized() override; void paint (J::Graphics&) override; void paintOverChildren (J::Graphics&) override; void mouseUp (const J::MouseEvent&) override;
    void menuNome(); void menuAlvo(); void menuEntrada(); void menuSaida(); void menuDca(); void menuInsert (int); void menuPlugins();
};

struct Aba : J::Component                            // botao de pagina com mini medidores
{
    Mesa& m; J::String nome; std::vector<FaixaPtr> fs; bool sel = false, minha = false; std::function<void()> clique, menu;
    Aba (Mesa& x) : m (x) {}
    void paint (J::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1); g.setColour (sel ? J::Colour (0xff36404d) : Cor::cartao); g.fillRoundedRectangle (r, 7); if (! sel) { g.setColour (Cor::linha); g.drawRoundedRectangle (r, 7, 1); }
        g.setColour (sel ? J::Colours::white : Cor::texto); g.setFont (J::FontOptions (13.f, sel ? J::Font::bold : J::Font::plain)); g.drawText (nome, r.withHeight (24).reduced (4, 0), J::Justification::centred, true);
        const int q = std::min (16, (int) fs.size()); if (! q) return; const float w = (r.getWidth() - 14) / (float) q;
        for (int i = 0; i < q; ++i) { auto& f = *fs[(size_t) i]; const float p = J::jlimit (0.f, 1.f, ((float) emDb (std::max (f.vis[2], f.vis[3])) + 60) / 60), h = 14; g.setColour (sel ? J::Colour (0xff59646f) : J::Colour (0xffdde2e8)); g.fillRect (r.getX() + 7 + (float) i * w, r.getBottom() - 5 - h, w - 1.5f, h); g.setColour (m.cores[f.id].brighter (sel ? .25f : 0.f)); g.fillRect (r.getX() + 7 + (float) i * w, r.getBottom() - 5 - h * p, w - 1.5f, h * p); }
    }
    void mouseUp (const J::MouseEvent& e) override { if (! getLocalBounds().contains (e.getPosition())) return; if (menu && (e.mods.isPopupMenu() || e.getLengthOfMousePress() > 500)) menu(); else clique(); }
};

class Tela : public J::Component, private J::Timer
{
public:
    static constexpr int kFixas = 8;
    Tela (Mesa& x) : m (x)
    {
        for (auto* b : { &bPlug, &bPlaca, &bSalvar, &bAbrir, &bAuto, &bAtual, &bMais }) addAndMakeVisible (b);
        vista.setViewedComponent (&pista, false); vista.setScrollBarsShown (false, true); vista.setScrollBarThickness (12); addAndMakeVisible (vista);
        for (auto* l : { &info, &aviso }) addAndMakeVisible (l);
        info.setJustificationType (J::Justification::centredRight); info.setMinimumHorizontalScale (.75f); aviso.setColour (J::Label::backgroundColourId, J::Colour (0xfffbe6b3)); aviso.setVisible (false); aviso.addMouseListener (this, false);
        bPlug.onClick = [this] { if (! varre) varre = std::make_unique<Varredura> (m); };
        bPlaca.onClick = [this] { placa(); };
        bSalvar.onClick = [this] { avisar (m.salvar (true) ? U ("Sessão salva.") : U ("NÃO consegui salvar a sessão. Confira o espaço em disco."), 2500); };
        bAbrir.onClick = [this] { J::PopupMenu p, n; p.addItem (U ("Abrir sessão…"), [this] { escolher (false); }); p.addItem (U ("Salvar cópia como…"), [this] { escolher (true); });
            n.addSectionHeader (U ("A sessão atual vai para um arquivo .anterior")); n.addItem ("Modelo banda", [this] { nova (true); }); n.addItem ("Vazia", [this] { nova (false); }); p.addSubMenu (U ("Nova sessão"), n); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (bAbrir)); };
        bAuto.onClick = [this] { if (jAuto) { jAuto->toFront (true); return; } J::DialogWindow::LaunchOptions o; o.dialogTitle = "AutoTrim"; o.content.setOwned (new PainelAuto (m, [this] { textos(); })); o.dialogBackgroundColour = Cor::fundo; o.useNativeTitleBar = true; o.resizable = true; jAuto = o.create(); jAuto->setVisible (true); jAuto->enterModalState (false, nullptr, true); };
        bAtual.onClick = [this] { menuAtualizar(); };
        bMais.onClick = [this] { m.paginas.push_back ({ U ("Página ") + J::String (m.paginas.size() + 1), {} }); m.sujo = true; abas(); irPara (kFixas + (int) m.paginas.size() - 1); escolherCanais ((int) m.paginas.size() - 1); };
        m.aoMudar = [this] { if (mestre) mestre->textos(); }; setSize (1400, 840); if (m.paginas.size() && m.pagina == 0) m.pagina = kFixas; refazer(); startTimerHz (30);
    }
    ~Tela() override { m.aoMudar = nullptr; varre.reset(); jAuto.deleteAndZero(); jPlaca.deleteAndZero(); janelas.clear(); }

    std::vector<FaixaPtr> daPagina (int p) const
    {
        std::vector<FaixaPtr> v; if (p >= kFixas) { if (p - kFixas < (int) m.paginas.size()) for (int i : m.paginas[(size_t) (p - kFixas)].ids) if (auto f = m.motor.achar (i)) v.push_back (f); return v; }
        if (p == 7) return { m.motor.dca.begin(), m.motor.dca.end() };
        for (auto& f : m.motor.faixas) if (p < 4 ? f->tipo == Tipo::canal && (f->id - 1) / 16 == p : f->tipo == (p == 4 ? Tipo::fx : p == 5 ? Tipo::bus : Tipo::matriz)) v.push_back (f);
        return v;
    }
    void irPara (int p) { m.pagina = p; m.sujo = true; refazerDepois(); }
    bool paginaMinha() const { return m.pagina >= kFixas && m.pagina - kFixas < (int) m.paginas.size(); }
    void mover (int id, int dir) { if (! paginaMinha()) return; auto& v = m.paginas[(size_t) (m.pagina - kFixas)].ids; auto i = std::find (v.begin(), v.end(), id); if (i == v.end()) return; auto j = i + dir; if (j < v.begin() || j >= v.end()) return; std::iter_swap (i, j); m.sujo = true; refazerDepois(); }
    void refazer()
    {
        if (m.pagina < 0 || m.pagina >= kFixas + (int) m.paginas.size()) m.pagina = 0;
        cartoes.clear(); pista.removeAllChildren(); for (auto& f : daPagina (m.pagina)) { cartoes.push_back (std::make_unique<FaixaUI> (m, f, *this)); pista.addAndMakeVisible (*cartoes.back()); }
        mestre = std::make_unique<FaixaUI> (m, m.motor.master, *this); addAndMakeVisible (*mestre); abas(); resized();
    }
    void refazerDepois() { J::Component::SafePointer<Tela> s (this); J::MessageManager::callAsync ([s] { if (s) s->refazer(); }); }
    void textos() { for (auto& c : cartoes) c->textos(); if (mestre) mestre->textos(); for (auto* a : botoes) a->repaint(); }
    void avisar (const J::String& t, int ms = 0) { aviso.setText ("  " + t, J::dontSendNotification); aviso.setVisible (true); some = ms ? J::Time::getMillisecondCounter() + (J::uint32) ms : 0; resized(); }
    void atualizar() { timerCallback(); }

    void abrirPlugin (const std::shared_ptr<Insert>& i, const J::String& t, J::Colour c)
    {
        if (! plug (i)->inst) { avisar (U ("Este plugin não está instalado neste Mac. Os ajustes dele continuam guardados."), 5000); return; }
        for (auto& j : janelas) if (j->ins == i) { j->toFront (true); return; }
        auto j = std::make_unique<JanelaPlugin> (m, i, t, c); auto* b = j.get();
        b->fechou = [this, b] { J::MessageManager::callAsync ([this, b] { fecharSe ([b] (auto& x) { return x.get() == b; }); }); }; janelas.push_back (std::move (j));
    }
    void fecharJanela (const Insert* i) { fecharSe ([i] (auto& x) { return x->ins.get() == i; }); }
    void paint (J::Graphics& g) override { g.fillAll (Cor::fundo); g.setColour (Cor::cartao); g.fillRect (0, 0, getWidth(), 48); g.setColour (Cor::linha); g.fillRect (0, 48, getWidth(), 1); }
    void mouseUp (const J::MouseEvent& e) override { if (e.eventComponent == &aviso) { aviso.setVisible (false); resized(); } }
    void resized() override
    {
        auto r = getLocalBounds(); auto t = r.removeFromTop (48).reduced (8, 8);
        for (auto [b, w] : { std::pair<J::Component*, int> { &bAbrir, 80 }, { &bSalvar, 70 }, { &bAuto, 84 }, { &bPlug, 112 }, { &bPlaca, 108 }, { &bAtual, 108 } }) { b->setBounds (t.removeFromLeft (w)); t.removeFromLeft (6); }
        info.setBounds (t); if (aviso.isVisible()) aviso.setBounds (r.removeFromTop (30)); r.reduce (8, 8);
        auto b = r.removeFromBottom (48); bMais.setBounds (b.removeFromRight (40).reduced (1, 1)); b.removeFromRight (4); const int q = std::max (1, botoes.size()); const float w = (float) (b.getWidth() - 14) / (float) q;
        for (int i = 0; i < botoes.size(); ++i) { const int x = b.getX() + (int) ((float) i * w) + (botoes[i]->minha ? 0 : 14); botoes[i]->setBounds (x, b.getY(), (int) w - 3, b.getHeight()); }
        r.removeFromBottom (8); const int larg = std::max (74, (r.getWidth() - 8) / 17 - 5);
        if (mestre) mestre->setBounds (r.removeFromRight (larg + 6)); r.removeFromRight (8); vista.setBounds (r);
        const int n = (int) cartoes.size(), tot = n * (larg + 5), h = r.getHeight() - (tot - 5 > r.getWidth() ? 14 : 0); int x = 0; for (auto& c : cartoes) { c->setBounds (x, 0, larg, h); x += larg + 5; }
        pista.setSize (std::max (tot, 1), h);
    }
private:
    void limparCartoes() { cartoes.clear(); mestre.reset(); botoes.clear(); }
    template <class F> void fecharSe (F q) { janelas.erase (std::remove_if (janelas.begin(), janelas.end(), q), janelas.end()); }
    void nova (bool modelo) { janelas.clear(); if (! m.salvar (true)) { avisar (U ("Não consegui salvar a sessão atual, então não criei outra.")); return; } limparCartoes(); m.consoleNovo (modelo); m.salvar (true); m.pagina = m.paginas.empty() ? 0 : kFixas; refazer(); }
    void abas()
    {
        botoes.clear(); const char* n[] { "1-16", "17-32", "33-48", "49-64", "FX", "Grupos", "Matrizes", "DCA" };
        auto cria = [&] (int p, const J::String& nome, bool minha) { auto* a = botoes.add (new Aba (m)); a->nome = nome; a->fs = daPagina (p); a->sel = p == m.pagina; a->minha = minha; a->clique = [this, p] { irPara (p); }; if (minha) a->menu = [this, p] { menuPagina (p - kFixas); }; addAndMakeVisible (a); };
        for (int i = 0; i < (int) m.paginas.size(); ++i) cria (kFixas + i, m.paginas[(size_t) i].nome, true);
        for (int i = 0; i < kFixas; ++i) cria (i, n[i], false);
        resized();
    }
    void menuPagina (int i)
    {
        J::PopupMenu p, ap; p.addItem (U ("Escolher canais…"), [this, i] { if (m.pagina != kFixas + i) { m.pagina = kFixas + i; refazer(); } escolherCanais (i); });
        p.addItem (U ("Renomear…"), [this, i] { J::Component::SafePointer<Tela> s (this); auto* w = new J::AlertWindow (U ("Nome da página"), {}, J::MessageBoxIconType::NoIcon); w->addTextEditor ("n", m.paginas[(size_t) i].nome); w->addButton ("OK", 1, J::KeyPress (J::KeyPress::returnKey)); w->addButton ("Cancelar", 0, J::KeyPress (J::KeyPress::escapeKey));
            w->enterModalState (true, J::ModalCallbackFunction::create ([s, w, i] (int r) { auto n = w->getTextEditorContents ("n").trim(); if (r && s && n.isNotEmpty() && i < (int) s->m.paginas.size()) { s->m.paginas[(size_t) i].nome = n; s->m.sujo = true; s->refazerDepois(); } }), true); });
        for (int d : { -1, 1 }) if (i + d >= 0 && i + d < (int) m.paginas.size()) p.addItem (d < 0 ? "Mover para a esquerda" : "Mover para a direita", [this, i, d] { std::swap (m.paginas[(size_t) i], m.paginas[(size_t) (i + d)]); m.sujo = true; refazerDepois(); });
        ap.addItem (U ("Confirmar (os canais continuam existindo)"), [this, i] { m.paginas.erase (m.paginas.begin() + i); m.pagina = 0; m.sujo = true; refazerDepois(); }); p.addSubMenu (U ("Apagar página"), ap); p.showMenuAsync (J::PopupMenu::Options());
    }
    void escolherCanais (int i)
    {
        std::vector<Marcas::Item> v; J::Component::SafePointer<Tela> s (this);
        for (auto& f : m.todas()) if (f != m.motor.master)
        { auto& ids = m.paginas[(size_t) i].ids; v.push_back ({ U (f->nome.c_str()), m.cores[f->id], std::find (ids.begin(), ids.end(), f->id) != ids.end(), [s, i, id = f->id] (bool on) { if (! s || i >= (int) s->m.paginas.size()) return; auto& x = s->m.paginas[(size_t) i].ids; if (on) x.push_back (id); else x.erase (std::remove (x.begin(), x.end(), id), x.end()); s->m.sujo = true; s->refazerDepois(); } }); }
        J::CallOutBox::launchAsynchronously (std::make_unique<Marcas> (std::move (v), 8), J::Rectangle<int> (getWidth() / 2, getHeight() - 56, 4, 4), this);
    }
    void escolher (bool salvar)
    {
        sel = std::make_unique<J::FileChooser> (salvar ? U ("Salvar cópia da sessão") : U ("Abrir sessão"), J::File::getSpecialLocation (J::File::userDocumentsDirectory).getChildFile (U ("Sessão.mesapa")), "*.mesapa;*.xml");
        const int fl = salvar ? (J::FileBrowserComponent::saveMode | J::FileBrowserComponent::canSelectFiles | J::FileBrowserComponent::warnAboutOverwriting) : (J::FileBrowserComponent::openMode | J::FileBrowserComponent::canSelectFiles);
        sel->launchAsync (fl, [this, salvar] (const J::FileChooser& c)
        {
            auto a = c.getResult(); if (a == J::File()) return;
            if (salvar) { const bool ok = m.salvar (true) && gravarSeguro (*m.paraXml(), a.withFileExtension ("mesapa")); avisar (ok ? U ("Cópia salva.") : U ("NÃO consegui salvar a cópia."), 3000); return; }
            if (! Mesa::valida (a)) { avisar (U ("Esse arquivo não é uma sessão desta versão da Mesa PA. Nada foi mudado."), 5000); return; }
            janelas.clear(); m.salvar (true); limparCartoes(); auto faltam = m.abrir (a); m.sujo = true; refazer();
            if (faltam.size()) avisar (U ("Não carregou: ") + faltam.joinIntoString (", "));
        });
    }
    void menuAtualizar()
    {
        J::PopupMenu p; p.addSectionHeader (U ("Versão instalada: ") + VERSAO_APP); const int fs = atual.fase;
        if (fs == Atualizador::disponivel) p.addItem (U ("Baixar versão ") + atual.versao() + U (" (o som continua)"), [this] { atual.baixar(); });
        else if (fs == Atualizador::pronto) p.addItem (U ("Instalar versão ") + atual.versao() + U (" agora…"), [this] { trocar (Atualizador::novo(), atual.versao()); });
        else p.addItem (U ("Procurar atualização"), fs != Atualizador::procurando && fs != Atualizador::baixando, false, [this] { atual.procurar (true); });
        if ((fs == Atualizador::disponivel || fs == Atualizador::pronto) && atual.notas().isNotEmpty()) p.addItem (U ("O que mudou…"), [this] { J::AlertWindow::showMessageBoxAsync (J::MessageBoxIconType::NoIcon, U ("Versão ") + atual.versao(), atual.notas()); });
        p.addSeparator(); p.addItem (U ("Voltar para a versão anterior…"), Atualizador::anterior().exists(), false, [this] { trocar (Atualizador::anterior(), "anterior"); });
        p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (bAtual));
    }
    void trocar (J::File app, J::String v)
    {
        J::Component::SafePointer<Tela> s (this);
        J::AlertWindow::showOkCancelBox (J::MessageBoxIconType::WarningIcon, U ("Trocar para a versão ") + v + "?", U ("O SOM DO P.A. VAI PARAR enquanto o programa fecha e abre de novo. Não faça isso durante o culto."), "Trocar agora", "Cancelar", this, J::ModalCallbackFunction::create ([s, app] (int r)
        {
            if (! r || ! s) return;
            if (! s->m.modoSeguro && ! s->m.salvar (true)) { s->avisar (U ("Não consegui salvar a sessão, então não atualizei.")); return; }
            auto e = Atualizador::instalarAoFechar (app); if (e.isNotEmpty()) s->avisar (e); else J::JUCEApplication::quit();
        }));
    }
    void verAtualizacao()
    {
        const int fs = atual.fase; if (fs == Atualizador::baixando) bAtual.setButtonText ("Baixando " + J::String (J::roundToInt (atual.quanto * 100)) + "%"); if (fs == faseVista) return; faseVista = fs;
        const bool novidade = fs == Atualizador::disponivel || fs == Atualizador::pronto; bAtual.setColour (J::TextButton::buttonColourId, novidade ? Cor::verde : Cor::campo); bAtual.setColour (J::TextButton::textColourOffId, novidade ? J::Colours::white : Cor::texto);
        if (fs != Atualizador::baixando) bAtual.setButtonText (fs == Atualizador::disponivel ? U ("Nova versão") : fs == Atualizador::pronto ? U ("Instalar") : fs == Atualizador::procurando ? U ("Procurando…") : U ("Atualizar"));
        if (fs == Atualizador::emDia && atual.manual) avisar (U ("Você já está na versão mais nova (") + VERSAO_APP + ").", 4000);
        if (fs == Atualizador::pronto) avisar (U ("Versão ") + atual.versao() + U (" baixada e conferida. Instale quando o P.A. puder ficar mudo."), 8000);
        if (fs == Atualizador::erro && atual.manual) avisar (atual.motivo(), 8000);
    }
    void placa()
    {
        struct Caixa : J::Component
        {
            Mesa& m; J::AudioDeviceSelectorComponent s; Caixa (Mesa& x) : m (x), s (x.placa, 0, 256, 0, 256, false, false, false, false) { m.ajustandoPlaca = true; addAndMakeVisible (s); setSize (560, 600); }
            ~Caixa() override { m.ajustandoPlaca = false; } void resized() override { s.setBounds (getLocalBounds().reduced (10)); }
        };
        J::DialogWindow::LaunchOptions o; o.dialogTitle = U ("Placa de som"); o.content.setOwned (new Caixa (m)); o.dialogBackgroundColour = Cor::fundo; o.useNativeTitleBar = true; o.resizable = false; jPlaca = o.launchAsync();
    }
    void timerCallback() override
    {
        m.lerNiveis(); for (auto& c : cartoes) c->medir(); if (mestre) mestre->medir();
        if (conta % 3 == 0) for (auto* a : botoes) a->repaint();
        if (some && J::Time::getMillisecondCounter() > some) { some = 0; aviso.setVisible (false); resized(); }
        if (++conta % 10) return;
        verAtualizacao(); if (conta == 150 && isShowing()) atual.procurar (false);
        for (auto& f : m.todas()) for (auto& i : f->inserts) { if (! i->falhou) avisados.erase (i.get()); else if (avisados.insert (i.get()).second) { avisar (plug (i)->desc.name + U (" falhou em ") + U (f->nome.c_str()) + U (" e foi isolado. O som continua sem ele.")); textos(); } }
        if (varre) { bPlug.setButtonText ("Procurando..."); avisar (U ("Procurando plugins: ") + varre->ler()); if (varre->acabou) { varre.reset(); bPlug.setButtonText (U ("Buscar plugins")); avisar (J::String (m.lista.getNumTypes()) + U (" plugins prontos para usar."), 5000); } }
        auto p = m.placaAtual(); auto* d = m.placa.getCurrentAudioDevice();
        const bool ok = p.isNotEmpty() && m.placaCerta(); info.setColour (J::Label::textColourId, ok ? Cor::texto : Cor::verm);
        info.setText (! ok ? U ("SEM ÁUDIO: escolha ou reconecte a placa") : p + "   |   " + J::String (d->getCurrentSampleRate() / 1000, 1) + " kHz / " + J::String (d->getCurrentBufferSizeSamples())
            + U ("   |   Latência ") + J::String (m.latenciaMs(), 1) + " ms   |   CPU " + J::String (m.placa.getCpuUsage() * 100, 0) + "%   |   Falhas " + J::String (m.falhasDeAudio()), J::dontSendNotification);
    }
    Mesa& m; J::TextButton bPlug { "Buscar plugins" }, bPlaca { "Placa de som" }, bSalvar { "Salvar" }, bAbrir { U ("Sessão") }, bAuto { "AutoTrim" }, bAtual { "Atualizar" }, bMais { "+" }; Atualizador atual; int faseVista = 0;
    J::Component::SafePointer<J::DialogWindow> jAuto, jPlaca; std::set<const Insert*> avisados; J::OwnedArray<Aba> botoes;
    J::Label info, aviso; J::Viewport vista; J::Component pista; std::vector<std::unique_ptr<FaixaUI>> cartoes; std::unique_ptr<FaixaUI> mestre;
    std::vector<std::unique_ptr<JanelaPlugin>> janelas; std::unique_ptr<Varredura> varre; std::unique_ptr<J::FileChooser> sel; J::uint32 some = 0; int conta = 0;
};

inline FaixaUI::FaixaUI (Mesa& me, FaixaPtr x, Tela& t) : m (me), f (std::move (x)), tela (t)
{
    const bool d = e (Tipo::dca);
    for (auto* s : { &trim, &pan, &fader }) { if (s == &fader || ! d) addAndMakeVisible (s); s->setTextBoxStyle (J::Slider::NoTextBox, true, 0, 0); s->setSliderSnapsToMousePosition (false); s->setScrollWheelEnabled (false); }
    trim.setSliderStyle (J::Slider::LinearHorizontal); trim.setRange (-24, 24, .1); trim.setValue (emDb (f->trim), J::dontSendNotification); trim.setDoubleClickReturnValue (true, 0); trim.onValueChange = [this] { f->trim = ganho (trim.getValue()); m.sujo = true; repaint(); };
    pan.setSliderStyle (J::Slider::LinearHorizontal); pan.setRange (-1, 1, .02); pan.setValue (f->pan, J::dontSendNotification); pan.setDoubleClickReturnValue (true, 0); pan.onValueChange = [this] { f->pan = (float) pan.getValue(); m.sujo = true; repaint(); };
    fader.setSliderStyle (J::Slider::LinearVertical);
    fader.setNormalisableRange ({ -90, 10, [] (double, double, double p) { return faderParaDb (p); }, [] (double, double, double v) { return dbParaFader (v); } });
    fader.setValue (emDb (f->fader), J::dontSendNotification); fader.setDoubleClickReturnValue (true, 0); fader.onValueChange = [this] { f->fader = ganho (fader.getValue()); valor.setText (txtDb (fader.getValue()), J::dontSendNotification); m.sujo = true; };
    addAndMakeVisible (valor); valor.setJustificationType (J::Justification::centred); valor.setText (txtDb (fader.getValue()), J::dontSendNotification); valor.setFont (J::FontOptions (13.f));
    addAndMakeVisible (mudo); mudo.setColour (J::TextButton::buttonOnColourId, Cor::verm); mudo.onClick = [this] { f->mudo = ! f->mudo; mudo.setToggleState (f->mudo, J::dontSendNotification); m.sujo = true; }; mudo.setToggleState (f->mudo, J::dontSendNotification);
    if (! d) { addAndMakeVisible (mE); addAndMakeVisible (mS); addAndMakeVisible (sai); if (! e (Tipo::matriz)) addAndMakeVisible (env); } if (! e (Tipo::master) && ! e (Tipo::matriz)) addAndMakeVisible (bdca);
    if (e (Tipo::canal)) for (auto* b : { &ent, &alvo, &fase }) addAndMakeVisible (b);
    alvo.onClick = [this] { menuAlvo(); }; fase.setColour (J::TextButton::buttonOnColourId, Cor::ambar); fase.setToggleState (f->fase, J::dontSendNotification); fase.onClick = [this] { f->fase = ! f->fase; fase.setToggleState (f->fase, J::dontSendNotification); m.sujo = true; };
    ent.onClick = [this] { menuEntrada(); }; sai.onClick = [this] { menuSaida(); }; bdca.onClick = [this] { menuDca(); };
    env.onClick = [this] { J::CallOutBox::launchAsynchronously (std::make_unique<PainelEnvios> (m, f), tela.getLocalArea (&env, env.getLocalBounds()), &tela); };
    if (! d) for (int i = 0; i < kInserts; ++i)
    {
        addAndMakeVisible (ins[i]); ins[i].menu = [this, i] { menuInsert (i); };
        ins[i].ligar = [this, i] { auto& p = f->inserts[(size_t) i]; if (p->falhou) p->falhou = false; else p->ligado = ! p->ligado; m.sujo = true; textos(); };
        ins[i].abrir = [this, i] { if (i < (int) f->inserts.size()) tela.abrirPlugin (f->inserts[(size_t) i], U (f->nome.c_str()) + "  |  " + plug (f->inserts[(size_t) i])->desc.name, cor()); else menuPlugins(); };
    }
    textos();
}
inline void FaixaUI::textos()
{
    for (auto* s : { &trim, &pan, &fader }) s->setColour (J::Slider::thumbColourId, cor());
    const int a = f->entradaL, b = f->entradaR; ent.setButtonText (a < 0 ? "sem ent." : b < 0 ? "Ent " + J::String (a + 1) : "E " + J::String (a + 1) + "/" + J::String (b + 1));
    alvo.setButtonText (f->usarAuto ? "   " + J::String (f->alvoDb.load(), 0) : U ("—")); trim.setValue (emDb (f->trim), J::dontSendNotification);
    if (e (Tipo::master) || e (Tipo::matriz)) sai.setButtonText (f->saidaFis < 0 ? U ("sem saída") : U ("Saí ") + J::String (f->saidaFis + 1) + "/" + J::String (f->saidaFis + 2));
    else if (auto d = m.motor.achar (f->saida)) { auto c = m.cores.count (d->id) ? m.cores[d->id] : Cor::fraco; sai.setButtonText (U ("› ") + U (d->nome.c_str())); sai.setColour (J::TextButton::buttonColourId, c); sai.setColour (J::TextButton::textColourOffId, J::Colours::white); }
    else { sai.setButtonText (U ("só envios")); sai.setColour (J::TextButton::buttonColourId, Cor::campo); sai.setColour (J::TextButton::textColourOffId, Cor::fraco); }
    int n = 0; for (auto& v : f->envios) n += v->nivel > 0.f; env.setButtonText (n ? "E " + J::String (n) : J::String ("Env"));
    J::StringArray ds; if (e (Tipo::dca)) { int q = 0; for (auto& x : m.motor.faixas) q += (x->dcas >> (f->id - 401)) & 1u; ds.add (J::String (q) + " canais"); } else for (int i = 0; i < kDcas; ++i) if (f->dcas >> i & 1u) ds.add (J::String (i + 1));
    bdca.setButtonText (e (Tipo::dca) ? ds[0] : ds.isEmpty() ? J::String ("DCA") : "D " + ds.joinIntoString (","));
    for (int i = 0; i < kInserts; ++i)
    {
        auto& b2 = ins[i]; b2.cor = cor(); if (i >= (int) f->inserts.size()) { b2.estado = 0; b2.repaint(); continue; }
        auto& p = f->inserts[(size_t) i]; b2.nome = plug (p)->desc.name; b2.estado = p->falhou || ! plug (p)->inst ? 3 : p->ligado ? 1 : 2; b2.repaint();
    }
    repaint();
}
inline void FaixaUI::medir()
{
    if (e (Tipo::dca)) return;
    const double dif = emDb (f->seg) - f->alvoDb; luz = ! f->usarAuto || emDb (f->seg) < AutoTrim::mudoDb ? 0 : dif > 3 ? 3 : dif < -6 ? 2 : 1; if (luz != luzAntes) { luzAntes = luz; repaint(); }
    mE.por (f->vis[0], f->vis[1]); mS.por (f->vis[2], f->vis[3]);
}
inline void FaixaUI::resized()
{
    auto r = getLocalBounds().reduced (4, 0); cab = r.removeFromTop (38); r.removeFromTop (5); auto meio = [] (J::Rectangle<int> a, J::Component& x, J::Component& y) { x.setBounds (a.removeFromLeft (a.getWidth() / 2 - 1)); a.removeFromLeft (2); y.setBounds (a); };
    if (e (Tipo::dca)) bdca.setBounds (r.removeFromTop (30));
    else
    {
        ent.setBounds (r.removeFromTop (22)); r.removeFromTop (13); trim.setBounds (r.removeFromTop (16)); r.removeFromTop (3); { auto a = r.removeFromTop (21); fase.setBounds (a.removeFromRight (22)); a.removeFromRight (2); alvo.setBounds (a); } r.removeFromTop (5);
        for (auto& i : ins) i.setBounds (r.removeFromTop (22));
        r.removeFromTop (4); { auto a = r.removeFromTop (21); if (bdca.isVisible()) meio (a, env, bdca); else env.setBounds (a); } r.removeFromTop (3); sai.setBounds (r.removeFromTop (22)); r.removeFromTop (13); pan.setBounds (r.removeFromTop (16));
    }
    r.removeFromBottom (5); mudo.setBounds (r.removeFromBottom (28)); valor.setBounds (r.removeFromBottom (20)); r.removeFromTop (6);
    if (! e (Tipo::dca)) { mE.setBounds (r.removeFromLeft (10)); mS.setBounds (r.removeFromRight (14)); } fader.setBounds (r);
}
inline void FaixaUI::paint (J::Graphics& g)
{
    auto r = getLocalBounds().toFloat(); g.setColour (Cor::cartao.interpolatedWith (cor(), .07f)); g.fillRoundedRectangle (r, 8); { J::Graphics::ScopedSaveState s (g); g.reduceClipRegion (0, 0, getWidth(), 38); g.setColour (e (Tipo::canal) && f->entradaL < 0 ? J::Colour (0xffaab3bf) : cor()); g.fillRoundedRectangle (r, 8); }
    const bool grupo = ! e (Tipo::canal) && ! e (Tipo::master); if (grupo) { g.setColour (cor()); g.drawRoundedRectangle (r.reduced (1), 8, 2); }     // grupo, FX e DCA tem contorno
    g.setColour (J::Colours::white); g.setFont (J::FontOptions (13.5f, J::Font::bold)); g.drawFittedText (U (f->nome.c_str()), cab, J::Justification::centred, 2, .75f); if (e (Tipo::dca)) return;
    g.setColour (Cor::fraco); g.setFont (J::FontOptions (10.f)); g.drawText ("Trim " + txtDb (trim.getValue()), trim.getBounds().translated (0, -13).withHeight (13), J::Justification::centred);
    const int p = J::roundToInt (pan.getValue() * 100); g.drawText (p == 0 ? "Pan C" : p < 0 ? "Pan E" + J::String (-p) : "Pan D" + J::String (p), pan.getBounds().translated (0, -13).withHeight (13), J::Justification::centred);
}
inline void FaixaUI::paintOverChildren (J::Graphics& g)
{
    if (f->tipo != Tipo::canal || ! f->usarAuto) return; const J::Colour c[] { J::Colour (0xffb4bcc7), Cor::verde, Cor::ambar, Cor::verm };
    g.setColour (c[luz]); g.fillEllipse (alvo.getBounds().toFloat().withWidth (8).withSizeKeepingCentre (8, 8).translated (4, 0));
}
inline void FaixaUI::menuAlvo()
{
    J::Component::SafePointer<FaixaUI> s (this); J::PopupMenu p; p.addSectionHeader (U ("Alvo do pico (AutoTrim)"));
    for (int d : { -3, -6, -9, -10, -12, -14, -15, -18, -20, -24 }) p.addItem (J::String (d) + " dBFS", true, f->usarAuto && J::roundToInt (f->alvoDb.load()) == d, [s, d] { if (s) { s->f->alvoDb = (float) d; s->f->usarAuto = true; s->m.autotrim.calcular (*s->f); s->m.sujo = true; s->textos(); } });
    p.addSeparator(); p.addItem (U ("Deixar fora do AutoTrim"), true, ! f->usarAuto, [s] { if (s) { s->f->usarAuto = ! s->f->usarAuto; s->m.autotrim.calcular (*s->f); s->m.sujo = true; s->textos(); } });
    p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (alvo));
}
inline void FaixaUI::mouseUp (const J::MouseEvent& e) { if (cab.contains (e.getPosition()) && f->tipo != Tipo::master) menuNome(); }
inline void FaixaUI::menuNome()
{
    J::Component::SafePointer<FaixaUI> s (this); J::PopupMenu p, cs;
    for (auto& x : paleta()) { J::PopupMenu::Item it (x.nome); it.colour = J::Colour (x.cor); it.isTicked = J::Colour (x.cor) == cor(); it.action = [s, k = J::Colour (x.cor)] { if (s) { s->m.cores[s->f->id] = k; s->m.sujo = true; s->tela.textos(); } }; cs.addItem (it); }
    p.addItem (U ("Renomear…"), [s]
    {
        if (! s) return; auto* w = new J::AlertWindow (U ("Nome"), {}, J::MessageBoxIconType::NoIcon); w->addTextEditor ("n", U (s->f->nome.c_str())); w->addButton ("OK", 1, J::KeyPress (J::KeyPress::returnKey)); w->addButton ("Cancelar", 0, J::KeyPress (J::KeyPress::escapeKey));
        w->enterModalState (true, J::ModalCallbackFunction::create ([s, w] (int r) { auto n = w->getTextEditorContents ("n").trim(); if (r && s && n.isNotEmpty()) { auto velha = corPeloNome (U (s->f->nome.c_str()), s->f->tipo); if (s->cor() == velha) s->m.cores[s->f->id] = corPeloNome (n, s->f->tipo); s->f->nome = n.toStdString(); s->m.sujo = true; s->tela.textos(); } }), true);
    });
    p.addSubMenu ("Cor", cs);
    if (tela.paginaMinha()) for (int d : { -1, 1 }) p.addItem (d < 0 ? "Mover para a esquerda" : "Mover para a direita", [s, d] { if (s) s->tela.mover (s->f->id, d); });
    p.showMenuAsync (J::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cab)));
}
inline void FaixaUI::menuDca()
{
    std::vector<Marcas::Item> v; J::Component::SafePointer<Tela> t (&tela); auto& me = m;
    auto muda = [t, &me] (FaixaPtr x, int i) { return [t, &me, x, i] (bool on) { if (! t) return; if (on) x->dcas |= 1u << i; else x->dcas &= ~(1u << i); me.sujo = true; t->textos(); }; };
    if (e (Tipo::dca)) { const int i = f->id - 401; for (auto& x : m.motor.faixas) if (x->tipo != Tipo::matriz) v.push_back ({ U (x->nome.c_str()), m.cores[x->id], (x->dcas >> i & 1u) != 0, muda (x, i) }); }
    else for (int i = 0; i < kDcas; ++i) v.push_back ({ U (m.motor.dca[(size_t) i]->nome.c_str()), m.cores[401 + i], (f->dcas >> i & 1u) != 0, muda (f, i) });
    J::CallOutBox::launchAsynchronously (std::make_unique<Marcas> (std::move (v), e (Tipo::dca) ? 8 : 2), tela.getLocalArea (&bdca, bdca.getLocalBounds()), &tela);
}
inline void FaixaUI::menuEntrada()
{
    J::Component::SafePointer<FaixaUI> s (this); auto por = [s] (int a, int b) { return [s, a, b] { if (s) { s->m.motor.definirEntrada (*s->f, a, b); s->m.sujo = true; s->textos(); } }; };
    J::StringArray n; if (auto* d = m.placa.getCurrentAudioDevice()) n = d->getInputChannelNames(); const int q = n.size() ? n.size() : 64; J::PopupMenu p, mono, est; p.addItem ("Sem entrada", por (-1, -1));
    for (int i = 0; i < q; ++i) { mono.addItem (J::String (i + 1) + (n[i].isNotEmpty() ? "   " + n[i] : J::String()), true, f->entradaL == i && f->entradaR < 0, por (i, -1)); if (i % 2 == 0 && i + 1 < q) est.addItem (J::String (i + 1) + " / " + J::String (i + 2), true, f->entradaL == i && f->entradaR == i + 1, por (i, i + 1)); }
    p.addSubMenu ("Mono", mono); p.addSubMenu (U ("Estéreo"), est); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (ent));
}
inline void FaixaUI::menuSaida()
{
    J::Component::SafePointer<FaixaUI> s (this); J::PopupMenu p;
    if (e (Tipo::master) || e (Tipo::matriz))
    {
        J::StringArray n; if (auto* d = m.placa.getCurrentAudioDevice()) n = d->getOutputChannelNames(); const int q = n.size() ? n.size() : 64; p.addSectionHeader (U ("Sai por este par da placa"));
        p.addItem (U ("Sem saída"), true, f->saidaFis < 0, [s] { if (s) { s->f->saidaFis = -1; s->m.sujo = true; s->textos(); } });
        for (int i = 0; i + 1 < q; i += 2) p.addItem (J::String (i + 1) + " / " + J::String (i + 2) + (n[i].isNotEmpty() ? "   " + n[i] : J::String()), true, f->saidaFis == i, [s, i] { if (s) { s->f->saidaFis = i; s->m.sujo = true; s->textos(); } });
        p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (sai)); return;
    }
    auto um = [&] (const FaixaPtr& d) { J::PopupMenu::Item it (U (d->nome.c_str())); it.colour = m.cores[d->id]; it.isTicked = f->saida == d->id; it.isEnabled = m.motor.podeSair (f->id, d->id); it.action = [s, id = d->id] { if (s && s->m.motor.definirSaida (s->f->id, id)) { s->m.sujo = true; s->textos(); } }; p.addItem (it); };
    um (m.motor.master); p.addItem (U ("Nenhuma: só pelos envios"), true, f->saida == -1, [s] { if (s) { s->m.motor.definirSaida (s->f->id, -1); s->m.sujo = true; s->textos(); } }); p.addSeparator(); for (auto& d : m.motor.faixas) if (d->tipo == Tipo::bus && d != f) um (d); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (sai));
}
inline void FaixaUI::menuPlugins()
{
    if (m.lista.getNumTypes() == 0) { tela.avisar (U ("Clique em \"Buscar plugins\" primeiro."), 4000); return; }
    J::Component::SafePointer<FaixaUI> s (this); auto tipos = m.lista.getTypes(); std::map<J::String, J::PopupMenu> por;
    std::sort (tipos.begin(), tipos.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    for (auto& d : tipos) if (! d.isInstrument) por[d.manufacturerName].addItem (d.name + "   (" + (d.pluginFormatName == "AudioUnit" ? "AU" : d.pluginFormatName) + ")", [s, d]
    { if (! s) return; J::String e; auto i = s->m.inserir (*s->f, d, nullptr, e); if (! i) s->tela.avisar (U ("Não abriu ") + d.name + ": " + e, 6000); s->textos(); if (i) s->tela.abrirPlugin (i, U (s->f->nome.c_str()) + "  |  " + d.name, s->cor()); });
    J::PopupMenu p; for (auto& [k, v] : por) p.addSubMenu (k, v); p.showMenuAsync (J::PopupMenu::Options());
}
inline void FaixaUI::menuInsert (int n)
{
    J::Component::SafePointer<FaixaUI> s (this); auto i = f->inserts[(size_t) n]; J::PopupMenu p; p.addItem (i->ligado ? "Desligar" : "Ligar", [s, n] { if (s) s->ins[n].ligar(); });
    for (int d : { -1, 1 }) if (n + d >= 0 && n + d < (int) f->inserts.size()) p.addItem (d < 0 ? "Mover para cima" : "Mover para baixo", [s, n, d] { if (s) { std::swap (s->f->inserts[(size_t) n], s->f->inserts[(size_t) (n + d)]); s->m.motor.publicar(); s->m.sujo = true; s->textos(); } });
    p.addItem ("Tirar plugin", [s, i] { if (s) { s->tela.fecharJanela (i.get()); s->m.motor.tirarInsert (*s->f, i); s->m.sujo = true; s->textos(); } }); p.showMenuAsync (J::PopupMenu::Options());
}
