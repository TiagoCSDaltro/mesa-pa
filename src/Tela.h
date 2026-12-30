// Tela da mesa: visual claro, cor por instrumento.
#pragma once
#include "BinaryData.h"
#include "Encaixe.h"
#include "Atualizador.h"
#include <set>
inline J::String U (const char* s) { return J::String::fromUTF8 (s); }
#define U8(x) x

constexpr int kInserts = 8, kLarg = 104;

inline J::String txtDb (double d) { return d <= -89.9 ? U ("-∞") : (d > 0.05 ? "+" : "") + J::String (d, 1); }

struct Visu : J::LookAndFeel_V4
{
    Visu()
    {
       #if JUCE_MAC
        setDefaultSansSerifTypefaceName ("Avenir Next");
       #endif
        cores();
    }
    void cores()
    {
        setColour (J::ColourSelector::backgroundColourId, Cor::cartao); setColour (J::ColourSelector::labelTextColourId, Cor::texto); setColour (J::TextEditor::outlineColourId, Cor::linha); setColour (J::TextButton::buttonOnColourId, Cor::ambar);
        setColour (J::TextButton::buttonColourId, Cor::campo); setColour (J::TextButton::textColourOffId, Cor::texto); setColour (J::TextButton::textColourOnId, J::Colours::white);
        setColour (J::ResizableWindow::backgroundColourId, Cor::fundo); setColour (J::Label::textColourId, Cor::texto); setColour (J::ScrollBar::thumbColourId, Cor::fosco);
        setColour (J::PopupMenu::backgroundColourId, Cor::cartao); setColour (J::PopupMenu::textColourId, Cor::texto); setColour (J::PopupMenu::headerTextColourId, Cor::fraco);
        setColour (J::PopupMenu::highlightedBackgroundColourId, Cor::menuSel); setColour (J::PopupMenu::highlightedTextColourId, Cor::texto);
        setColour (J::ComboBox::backgroundColourId, Cor::cartao); setColour (J::ComboBox::textColourId, Cor::texto); setColour (J::ComboBox::outlineColourId, Cor::linha); setColour (J::ComboBox::arrowColourId, Cor::fraco);
        setColour (J::ListBox::backgroundColourId, Cor::cartao); setColour (J::ListBox::textColourId, Cor::texto);
        setColour (J::AlertWindow::backgroundColourId, Cor::cartao); setColour (J::AlertWindow::textColourId, Cor::texto); setColour (J::TextEditor::backgroundColourId, Cor::campo); setColour (J::TextEditor::textColourId, Cor::texto);
        setColour (J::ToggleButton::textColourId, Cor::texto); setColour (J::ToggleButton::tickColourId, Cor::texto);
    }
    void drawButtonText (J::Graphics& g, J::TextButton& b, bool s, bool x) override      // botao estreito: texto inteiro, sem reticencias
    { if (b.getWidth() >= 46) { LookAndFeel_V4::drawButtonText (g, b, s, x); return; } g.setColour (b.findColour (b.getToggleState() ? J::TextButton::textColourOnId : J::TextButton::textColourOffId).withMultipliedAlpha (b.isEnabled() ? 1.f : .5f)); g.setFont (J::FontOptions (11.5f)); g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (2, 1), J::Justification::centred, 1, .8f); }
    void drawButtonBackground (J::Graphics& g, J::Button& b, const J::Colour& c0, bool sobre, bool baixo) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (.5f); auto c = ! b.isEnabled() ? c0.withMultipliedAlpha (.5f) : baixo ? c0.darker (.2f) : sobre ? c0.brighter (.12f) : c0; const bool cheio = c0 != Cor::campo;
        if (cheio && Cor::escuro && b.getToggleState()) { g.setColour (c.withAlpha (.25f)); g.fillRoundedRectangle (r.expanded (.5f), 5); r = r.reduced (1); }
        g.setGradientFill (J::ColourGradient::vertical (c.brighter (Cor::escuro ? .10f : .03f), r.getY(), c.darker (Cor::escuro ? .22f : .06f), r.getBottom())); g.fillRoundedRectangle (r, 4);
        g.setColour (J::Colours::white.withAlpha (Cor::escuro ? .10f : .5f)); g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 4, r.getRight() - 4);
        g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.55f) : Cor::linha.darker (.08f)); g.drawRoundedRectangle (r, 4, 1);
    }
    J::Font getTextButtonFont (J::TextButton&, int h) override { return J::FontOptions (J::jmin (13.f, (float) h * .6f)); }
    void drawLinearSlider (J::Graphics& g, int x, int y, int w, int h, float pos, float, float, J::Slider::SliderStyle st, J::Slider& s) override
    {
        const auto cor = s.findColour (J::Slider::thumbColourId);
        if (st == J::Slider::LinearVertical)
        {
            const float cx = (float) x + (float) w * .5f, topo = (float) y, alt = (float) h;
            J::Rectangle<float> f (cx - 3, topo - 6, 6, alt + 12); g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.75f) : Cor::trilho); g.fillRoundedRectangle (f, 3); g.setColour (J::Colours::white.withAlpha (Cor::escuro ? .08f : .8f)); g.drawVerticalLine ((int) f.getRight(), f.getY() + 3, f.getBottom() - 3);
            if (s.getValue() > -89.9) { g.setColour (cor.withAlpha (Cor::escuro ? .55f : .4f)); g.fillRoundedRectangle (cx - 1, pos, 2, topo + alt - pos, 1); }
            // tampa: aluminio escovado escuro com linha acesa na cor do canal
            const float lc = std::min (28.f, (float) w - 2); J::Rectangle<float> c (cx - lc / 2, pos - 18, lc, 36); for (int i = 3; i > 0; --i) { g.setColour (J::Colours::black.withAlpha (.13f)); g.fillRoundedRectangle (c.translated (0, (float) i * 1.6f).expanded ((float) i * .5f), 5); }
            const J::Colour a (Cor::escuro ? 0xff6d7886 : 0xffffffff), b (Cor::escuro ? 0xff2c333d : 0xffc6ced8), m (Cor::escuro ? 0xff485361 : 0xffe6eaef);
            J::ColourGradient gr (a, cx, c.getY(), b, cx, c.getBottom(), false); gr.addColour (.12, m); gr.addColour (.46, b.interpolatedWith (m, .3f)); gr.addColour (.54, m.brighter (.12f)); gr.addColour (.9, m); g.setGradientFill (gr); g.fillRoundedRectangle (c, 4);
            g.setColour (J::Colours::black.withAlpha (Cor::escuro ? .7f : .25f)); g.drawRoundedRectangle (c, 4, 1); g.setColour (J::Colours::white.withAlpha (.25f)); g.drawHorizontalLine ((int) c.getY() + 1, c.getX() + 4, c.getRight() - 4);
            const auto luz = Cor::escuro ? cor.brighter (.35f) : cor; g.setColour (luz.withAlpha (.28f)); g.fillRoundedRectangle (c.withSizeKeepingCentre (lc - 4, 7), 3); g.setColour (luz); g.fillRoundedRectangle (c.withSizeKeepingCentre (lc - 6, 2.6f), 1.2f);
        }
        else
        {
            auto r = J::Rectangle<int> (x, y, w, h).toFloat().withSizeKeepingCentre ((float) w, 5); g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.7f) : Cor::trilho); g.fillRoundedRectangle (r, 2.5f);
            const float zero = s.getProperties().contains ("cheio") ? r.getX() : r.getX() + r.getWidth() * (float) s.valueToProportionOfLength (0); g.setColour (cor); g.fillRoundedRectangle (J::Rectangle<float>::leftTopRightBottom (std::min (zero, pos), r.getY() + 1, std::max (zero, pos), r.getBottom() - 1), 1.5f);
            g.setGradientFill (J::ColourGradient::vertical (J::Colour (Cor::escuro ? 0xff7b8796 : 0xffffffff), r.getCentreY() - 7, J::Colour (Cor::escuro ? 0xff39424e : 0xffcfd6de), r.getCentreY() + 7)); g.fillEllipse (pos - 7, r.getCentreY() - 7, 14, 14); g.setColour (cor); g.fillEllipse (pos - 2.5f, r.getCentreY() - 2.5f, 5, 5);
        }
    }
    void drawRotarySlider (J::Graphics& g, int x, int y, int w, int h, float prop, float a0, float a1, J::Slider& s) override
    {
        auto q = J::Rectangle<int> (x, y, w, h).toFloat(); q = q.withSizeKeepingCentre (std::min (q.getWidth(), q.getHeight()), std::min (q.getWidth(), q.getHeight())).reduced (2); const auto c = q.getCentre(); const float R = q.getWidth() / 2;
        const float ang = a0 + prop * (a1 - a0), meio = a0 + (float) s.valueToProportionOfLength (0) * (a1 - a0); const auto cor = s.findColour (J::Slider::thumbColourId); J::PathStrokeType tr (2.4f, J::PathStrokeType::curved, J::PathStrokeType::rounded);
        J::Path p; p.addCentredArc (c.x, c.y, R - 1, R - 1, 0, a0, a1, true); g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.65f) : Cor::trilho); g.strokePath (p, tr);
        if (std::abs (ang - meio) > .03f) { J::Path v; v.addCentredArc (c.x, c.y, R - 1, R - 1, 0, std::min (ang, meio), std::max (ang, meio), true); g.setColour (Cor::escuro ? cor.brighter (.3f) : cor); g.strokePath (v, tr); }
        const float k = R - 4.5f; g.setColour (J::Colours::black.withAlpha (.25f)); g.fillEllipse (c.x - k, c.y - k + 1.5f, k * 2, k * 2);
        g.setGradientFill (J::ColourGradient::vertical (J::Colour (Cor::escuro ? 0xff5b6573 : 0xffffffff), c.y - k, J::Colour (Cor::escuro ? 0xff232932 : 0xffcdd4dc), c.y + k)); g.fillEllipse (c.x - k, c.y - k, k * 2, k * 2);
        g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.6f) : Cor::linha.darker (.15f)); g.drawEllipse (c.x - k, c.y - k, k * 2, k * 2, 1);
        J::Path m; m.addRoundedRectangle (-1.1f, -k + 1.5f, 2.2f, k * .55f, 1); g.setColour (Cor::escuro ? J::Colours::white : Cor::texto); g.fillPath (m, J::AffineTransform::rotation (ang).translated (c));
    }
    int getSliderThumbRadius (J::Slider& s) override { return s.isVertical() ? 18 : 7; }
};

struct EscolherCor : J::ColourSelector, J::ChangeListener
{
    std::function<void (J::Colour)> f;
    EscolherCor (J::Colour c, std::function<void (J::Colour)> x) : ColourSelector (showColourAtTop | editableColour | showColourspace), f (std::move (x)) { setCurrentColour (c, J::dontSendNotification); setSize (280, 300); addChangeListener (this); }
    ~EscolherCor() override { removeChangeListener (this); }
    void changeListenerCallback (J::ChangeBroadcaster*) override { f (getCurrentColour()); }
};
inline void pedirTexto (const J::String& titulo, const J::String& atual, std::function<void (J::String)> f)
{
    auto* w = new J::AlertWindow (titulo, {}, J::MessageBoxIconType::NoIcon); w->addTextEditor ("n", atual); w->addButton ("OK", 1, J::KeyPress (J::KeyPress::returnKey)); w->addButton ("Cancelar", 0, J::KeyPress (J::KeyPress::escapeKey));
    w->enterModalState (true, J::ModalCallbackFunction::create ([w, f = std::move (f)] (int r) { auto n = w->getTextEditorContents ("n").trim(); if (r) f (n); }), true);
}
inline bool lerDb (J::String t, double& v) { t = t.replaceCharacter (',', '.').retainCharacters ("0123456789.+-"); if (! t.containsAnyOf ("0123456789")) return false; v = t.getDoubleValue(); return true; }
inline J::String txtAlvo (float a) { return J::String (a, std::abs (a - std::round (a)) < .05f ? 0 : 1); }

struct JanelaSolta : J::DocumentWindow               // janela que nao trava a mesa enquanto esta aberta
{
    JanelaSolta (const J::String& t, J::Component* c, bool estica) : DocumentWindow (t, Cor::fundo, closeButton)
    { setUsingNativeTitleBar (true); setContentOwned (c, true); setResizable (estica, false); setAlwaysOnTop (true); centreWithSize (getWidth(), getHeight()); setVisible (true); }
    void closeButtonPressed() override { J::Component::SafePointer<JanelaSolta> s (this); J::MessageManager::callAsync ([s] { delete s.getComponent(); }); }
};

inline void balao (std::unique_ptr<J::Component> c, J::Rectangle<int> naTela) { J::CallOutBox::launchAsynchronously (std::move (c), naTela, nullptr); }

struct Regua : J::Component                        // medidor estereo com pico segurado; so redesenha quando muda
{
    float v[2] { -90, -90 }, seg[2] { -90, -90 }; J::uint32 tSeg[2] {}, tClip = 0; bool clip = false; int ant[5] { -1, -1, -1, -1, -1 };
    void por (float a, float b)
    {
        const auto t = J::Time::getMillisecondCounter(); const float n[2] { a, b };
        for (int i = 0; i < 2; ++i) { const float d = (float) emDb (n[i]); v[i] = std::max (d, v[i] - 1.2f); if (d >= seg[i] || t - tSeg[i] > 1500) { seg[i] = std::max (d, t - tSeg[i] > 1500 ? v[i] : seg[i]); tSeg[i] = t; } if (d >= -0.1f) { clip = true; tClip = t; } }
        if (clip && t - tClip > 2000) clip = false;
        const int novo[5] { px (v[0]), px (v[1]), px (seg[0]), px (seg[1]), clip }; if (! std::equal (novo, novo + 5, ant)) { std::copy (novo, novo + 5, ant); repaint(); }
    }
    int px (float d) const { return (int) ((float) (getHeight() - 7) * J::jlimit (0.f, 1.f, (d + 60) / 60)); }
    void paint (J::Graphics& g) override
    {
        const float w = ((float) getWidth() - 1.5f) / 2, h = (float) getHeight() - 7; J::ColourGradient gr (J::Colour (0xff1fae8c), 0, (float) getHeight(), J::Colour (0xffe0483f), 0, 7, false); gr.addColour (.70, J::Colour (0xff3ed39a)); gr.addColour (.80, J::Colour (0xffe9c046)); gr.addColour (.93, J::Colour (0xffee8a3a));
        for (int i = 0; i < 2; ++i)
        {
            J::Rectangle<float> c ((float) i * (w + 1.5f), 7, w, h); g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.7f) : Cor::medidor.darker (.06f)); g.fillRect (c);
            g.setGradientFill (gr); g.fillRect (c.withTop (c.getBottom() - (float) px (v[i]))); if (seg[i] > -60) g.fillRect (c.withTop (c.getBottom() - (float) px (seg[i])).withHeight (1.6f));
        }
        g.setColour (clip ? J::Colour (0xffff4438) : Cor::escuro ? J::Colours::black.withAlpha (.6f) : Cor::trilho); g.fillRoundedRectangle (0, 0, (float) getWidth(), 4, 1.5f);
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

// ---------- fotos dos plugins ----------
struct Fotos                                         // foto de cada plugin, tirada na primeira vez que ele abre
{
    static constexpr bool ligado = true;
    static J::File arq (const J::PluginDescription& d) { return pastaDados().getChildFile ("fotos").getChildFile (J::File::createLegalFileName (d.name + " - " + d.manufacturerName) + ".png"); }
    static std::map<J::String, J::Image>& cache() { static std::map<J::String, J::Image> c; return c; }
    static J::Image pegar (const J::PluginDescription& d)
    { auto f = arq (d); auto& c = cache(); auto i = c.find (f.getFileName()); if (i != c.end()) return i->second; if (c.size() > 400) c.clear(); return c[f.getFileName()] = f.existsAsFile() ? J::ImageFileFormat::loadFrom (f) : J::Image(); }
    static bool guardar (const J::PluginDescription& d, J::Image im)
    {
        if (! im.isValid() || im.getWidth() < 20 || im.getHeight() < 20) return false;
        const float e = std::min (1.f, 900.f / (float) im.getWidth()); im = im.rescaled (J::roundToInt ((float) im.getWidth() * e), J::roundToInt ((float) im.getHeight() * e), J::Graphics::highResamplingQuality);
        auto f = arq (d); f.getParentDirectory().createDirectory(); J::TemporaryFile t (f); { J::FileOutputStream o (t.getFile()); if (o.failedToOpen() || ! J::PNGImageFormat().writeImageToStream (im, o)) return false; }
        if (! t.overwriteTargetFileWithTemporary()) return false; cache()[f.getFileName()] = im; return true;
    }
    static bool vazia (const J::Image& im)            // captura toda de uma cor so nao serve
    {
        if (! im.isValid()) return true; const auto a = im.getPixelAt (im.getWidth() / 2, im.getHeight() / 2); int dif = 0;
        for (int y = 1; y < 24; ++y) for (int x = 1; x < 24; ++x) { const auto b = im.getPixelAt (im.getWidth() * x / 24, im.getHeight() * y / 24); dif += std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue()) > 24; } return dif < 8;
    }
    static void apagar (const J::PluginDescription& d) { arq (d).deleteFile(); cache().erase (arq (d).getFileName()); }
};

struct JanelaPlugin : J::DocumentWindow, J::Timer
{
    std::shared_ptr<Insert> ins; Mesa& m; std::function<void()> fechou;
    JanelaPlugin (Mesa& me, std::shared_ptr<Insert> i, const J::String& t, J::Colour c, bool escondida = false) : DocumentWindow (t, c, closeButton), ins (std::move (i)), m (me)
    {
        auto* p = plug (ins)->inst.get(); J::AudioProcessorEditor* e = nullptr;
       #if JUCE_LINUX
        if (J::SystemStats::getEnvironmentVariable ("MESA_GENERICO", {}).isEmpty())      // nos testes: tela simples, que da para fotografar
       #endif
        e = p->createEditorIfNeeded();
        if (! e) e = new J::GenericAudioProcessorEditor (*p);
        setUsingNativeTitleBar (true); setContentOwned (e, true); setResizable (e->isResizable(), false); if (escondida) { setTopLeftPosition (-6000, 100); setVisible (true); startTimer (1800); return; } setAlwaysOnTop (true); centreWithSize (getWidth(), getHeight()); setVisible (true);
        if (Fotos::ligado && ! Fotos::arq (plug (ins)->desc).existsAsFile()) startTimer (1800);      // primeira vez: tira a foto do plugin sozinho
    }
    ~JanelaPlugin() override { clearContentComponent(); }
    std::function<void()> tirou; const J::uint32 abriu = J::Time::getMillisecondCounter(); void timerCallback() override { stopTimer(); fotografar(); if (auto f = tirou) f(); }
    bool fotografar()
    {
        J::Image im; auto* c = getContentComponent(); if (! c) return false;
       #if JUCE_MAC
        if (auto* pe = getPeer()) { im = Encaixe::fotoDaJanela (pe->getNativeHandle()); if (im.isValid()) { const int h = std::min (im.getHeight(), J::roundToInt (c->getHeight() * (double) im.getWidth() / std::max (1, c->getWidth()))); im = im.getClippedImage ({ 0, im.getHeight() - h, im.getWidth(), h }); } }
       #else
        im = c->createComponentSnapshot (c->getLocalBounds());
       #endif
        return ! Fotos::vazia (im) && Fotos::guardar (plug (ins)->desc, im);
    }
    Encaixe::Alvo alvo() { auto* c = getContentComponent(); auto* pe = getPeer(); if (! c || ! pe) return {}; return { pe->getNativeHandle(), { 0, std::max (0, getHeight() - c->getHeight()), c->getWidth(), c->getHeight() }, c }; }
    void closeButtonPressed() override { plug (ins)->lerEstado(); m.sujo = true; auto f = fechou; if (f) f(); }
};

class Tela;
inline void desenharElo (J::Graphics& g, float x, float y)      // duas argolas: plugin vinculado
{ g.setColour (Cor::escuro ? Cor::destaque.brighter (.5f) : Cor::destaque); g.drawRoundedRectangle (x, y, 7, 5, 2.5f, 1.3f); g.drawRoundedRectangle (x + 5, y, 7, 5, 2.5f, 1.3f); }
struct BotaoInsert : J::Component
{
    BotaoInsert() { setRepaintsOnMouseActivity (true); }
    std::function<void (J::Point<int>)> pegar; std::function<void (J::Point<int>, bool)> levar; std::function<void (bool)> soltar; bool levando = false;
    void mouseDrag (const J::MouseEvent& e) override { if (! estado || ! pegar || e.mods.isPopupMenu()) return; if (! levando) { if (e.getDistanceFromDragStart() < 7) return; levando = true; pegar (e.getScreenPosition()); } levar (e.getScreenPosition(), e.mods.isAltDown()); }
    std::function<void()> abrir, ligar, menu; J::String nome; bool elo = false; int estado = 0;   // 0 vazio 1 ligado 2 desligado 3 falhou/ausente
    J::Colour cor;
    void paint (J::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0, 1); const bool sobre = isMouseOver();
        if (! estado) { g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.28f) : Cor::medidor.withAlpha (.55f)); g.fillRoundedRectangle (r, 3); if (sobre) { g.setColour (Cor::fraco); g.setFont (J::FontOptions (14.f)); g.drawText ("+", r, J::Justification::centred); } return; }
        const auto base = estado == 3 ? Cor::verm : cor; auto c = estado == 2 ? Cor::campo : Cor::cartao.interpolatedWith (base, Cor::escuro ? .42f : .24f); if (sobre) c = c.brighter (.12f);
        g.setGradientFill (J::ColourGradient::vertical (c.brighter (.10f), r.getY(), c.darker (.12f), r.getBottom())); g.fillRoundedRectangle (r, 3); g.setColour (J::Colours::white.withAlpha (Cor::escuro ? .10f : .6f)); g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 3, r.getRight() - 3); g.setColour (J::Colours::black.withAlpha (Cor::escuro ? .5f : .12f)); g.drawRoundedRectangle (r.reduced (.5f), 3, 1);
        J::Rectangle<float> led (r.getX() + 5, r.getCentreY() - 3.5f, 7, 7); if (estado != 2) { const auto l = estado == 3 ? J::Colour (0xffff5a4d) : J::Colour (0xff5ff0b8); g.setColour (l.withAlpha (.3f)); g.fillEllipse (led.expanded (2)); g.setColour (l); g.fillEllipse (led); } else { g.setColour (Cor::fosco); g.drawEllipse (led.reduced (.5f), 1.2f); }
        g.setColour (estado == 2 ? Cor::fraco : Cor::texto); g.setFont (J::FontOptions (11.5f)); g.drawText (nome, r.withTrimmedLeft (17).withTrimmedRight (elo ? 15 : 3), J::Justification::centredLeft, true); if (elo) desenharElo (g, r.getRight() - 14, r.getCentreY() - 2.5f);
    }
    void mouseUp (const J::MouseEvent& e) override
    { if (levando) { levando = false; soltar (e.mods.isAltDown()); return; } if (! getLocalBounds().contains (e.getPosition())) return; if (estado && (e.mods.isPopupMenu() || e.getLengthOfMousePress() > 500)) menu(); else if (estado && e.x < 17) ligar(); else abrir(); }
};

struct PainelAuto : J::Component, J::ListBoxModel, J::Timer   // AutoTrim geral, no master
{
    Mesa& m; std::function<void()> mudou; J::TextButton medir, aplicar { "Aplicar trims" }, desfaz { "Desfazer" }, todos { "Alvo de todos..." }; J::ListBox lista { {}, this }; J::Label msg; std::vector<FaixaPtr> fs;
    PainelAuto (Mesa& x, std::function<void()> f) : m (x), mudou (std::move (f))
    {
        for (J::Component* c : { (J::Component*) &medir, (J::Component*) &aplicar, (J::Component*) &desfaz, (J::Component*) &todos, (J::Component*) &lista, (J::Component*) &msg }) addAndMakeVisible (c);
        lista.setRowHeight (30); medir.onClick = [this] { if (m.autotrim.medindo) m.autotrim.terminar (m.motor); else m.autotrim.comecar(); timerCallback(); };
        aplicar.onClick = [this] { const int n = m.autotrim.aplicar (m.motor); m.sujo = true; mudou(); msg.setText (J::String (n) + U (" canais ajustados. Meça de novo para conferir."), J::dontSendNotification); };
        desfaz.onClick = [this] { m.autotrim.voltar (m.motor); m.sujo = true; mudou(); }; msg.setText (U ("Peça para a banda tocar forte e clique em Medir. Nada muda no som até você aplicar."), J::dontSendNotification);
        todos.onClick = [this] { J::Component::SafePointer<PainelAuto> s (this); pedirTexto (U ("Alvo para todos os canais (dBFS)"), "-12", [s] (J::String x) { double v; if (s && lerDb (x, v)) { for (auto& f : s->m.motor.faixas) if (f->tipo == Tipo::canal) s->mudarAlvo (*f, v); s->mudou(); } }); };
        startTimerHz (10); setSize (700, 560); timerCallback();
    }
    void timerCallback() override
    {
        auto& a = m.autotrim; if (a.medindo && a.progresso() >= 1.f) { a.terminar (m.motor); msg.setText (U ("Medição pronta. Confira e aplique se quiser."), J::dontSendNotification); }
        fs.clear(); for (auto& f : m.motor.faixas) if (f->tipo == Tipo::canal && f->entradaL >= 0) fs.push_back (f);
        medir.setButtonText (a.medindo ? "Parar (" + J::String (J::roundToInt (a.progresso() * 100)) + "%)" : "Medir (30 s)"); aplicar.setEnabled (! a.medindo && ! a.med.empty()); desfaz.setEnabled (! a.desfazer.empty()); lista.updateContent(); lista.repaint();
    }
    void mudarAlvo (Faixa& f, double v) { f.alvoDb = (float) J::jlimit (-40.0, 0.0, v); f.usarAuto = true; if (! m.autotrim.medindo) m.autotrim.calcular (f); m.sujo = true; }
    void listBoxItemClicked (int i, const J::MouseEvent& e) override
    {
        if (i >= (int) fs.size()) return; auto f = fs[(size_t) i]; J::Component::SafePointer<PainelAuto> s (this);
        if (e.x >= 268 && e.x < 294) mudarAlvo (*f, f->alvoDb - 1); else if (e.x >= 336 && e.x < 362) mudarAlvo (*f, f->alvoDb + 1);
        else if (e.x >= 294 && e.x < 336) pedirTexto (U ("Alvo de ") + U (rotulo (*f).c_str()) + " (dBFS)", txtAlvo (f->alvoDb), [s, f] (J::String x) { double v; if (s && lerDb (x, v)) { s->mudarAlvo (*f, v); s->mudou(); } });
        else return; mudou(); lista.repaint();
    }
    int getNumRows() override { return (int) fs.size(); }
    void paintListBoxItem (int i, J::Graphics& g, int w, int h, bool) override
    {
        if (i >= (int) fs.size()) return; auto& f = *fs[(size_t) i]; auto it = m.autotrim.med.find (f.id); const bool tem = it != m.autotrim.med.end();
        g.setColour (i % 2 ? Cor::campo : Cor::cartao); g.fillRect (0, 0, w, h); g.setColour (m.cor (f.id)); g.fillRoundedRectangle (6, 6, 6, (float) h - 12, 3);
        auto t = [&] (int x, int l, const J::String& s, J::Colour c) { g.setColour (c); g.setFont (J::FontOptions (13.f)); g.drawText (s, x, 0, l, h, J::Justification::centredLeft, true); };
        t (20, 160, U (rotulo (f).c_str()), Cor::texto); t (190, 80, tem && it->second.pico > 0 ? txtDb (emDb (it->second.pico)) : U ("—"), Cor::texto); for (int k : { 0, 1 }) { J::Rectangle<float> b (k ? 338.f : 270.f, 5, 22, (float) h - 10); g.setColour (Cor::medidor); g.fillRoundedRectangle (b, 4); g.setColour (Cor::texto); g.setFont (J::FontOptions (15.f)); g.drawText (k ? "+" : U ("−"), b, J::Justification::centred); }
        g.setFont (J::FontOptions (13.f)); g.drawText (txtAlvo (f.alvoDb), 294, 0, 42, h, J::Justification::centred); t (380, 60, txtDb (emDb (f.trim)), Cor::texto);
        if (! tem || m.autotrim.medindo) return; const auto& x = it->second; const double falta = x.sugerido - emDb (f.trim); const bool bom = x.estado == AutoTrim::ok && std::abs (falta) <= 1;
        if (x.estado == AutoTrim::ok || x.estado == AutoTrim::clipou) t (440, 80, txtDb (x.sugerido), Cor::texto);
        const char* s[] { "", "", "Sem sinal", "Clipou na entrada", "Fora do alcance: ajuste na mesa", "Fora do AutoTrim" };
        t (520, 175, x.estado == AutoTrim::ok ? (bom ? U ("Certo") : U ("Mudar ") + txtDb (falta) + " dB") : U (s[x.estado]), bom ? Cor::verde : x.estado == AutoTrim::ok ? Cor::ambar.darker (.25f) : x.estado == AutoTrim::clipou || x.estado == AutoTrim::alcance ? Cor::verm : Cor::fraco);
    }
    void paint (J::Graphics& g) override
    {
        g.fillAll (Cor::fundo); g.setColour (Cor::fraco); g.setFont (J::FontOptions (12.f)); int x[] { 28, 198, 306, 388, 448, 528 }; const char* n[] { "Canal", "Pico entrada", "Alvo", "Trim atual", "Sugerido", "Resultado" };
        for (int i = 0; i < 6; ++i) g.drawText (n[i], x[i], 82, 110, 20, J::Justification::centredLeft);
    }
    void resized() override { auto r = getLocalBounds().reduced (8); auto t = r.removeFromTop (34); medir.setBounds (t.removeFromLeft (140)); t.removeFromLeft (6); aplicar.setBounds (t.removeFromLeft (130)); t.removeFromLeft (6); desfaz.setBounds (t.removeFromLeft (100)); t.removeFromLeft (6); todos.setBounds (t.removeFromLeft (140)); r.removeFromTop (4); msg.setBounds (r.removeFromTop (28)); r.removeFromTop (28); lista.setBounds (r); }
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
            s.setValue (e ? emDb (e->nivel) : -90, J::dontSendNotification); s.setColour (J::Slider::thumbColourId, m.cor (para->id)); s.setDoubleClickReturnValue (true, 0); s.getProperties().set ("cheio", true);
            s.onValueChange = [this] { if (auto q = m.motor.envio (de->id, para->id, s.getValue() > -89.9)) q->nivel = ganho (s.getValue()); m.sujo = true; textos(); };
            pre.onClick = [this] { if (auto q = m.motor.envio (de->id, para->id, true)) q->pre = ! q->pre; m.sujo = true; textos(); }; pre.setColour (J::TextButton::buttonOnColourId, Cor::ambar); textos();
        }
        void textos() { auto e = m.motor.envio (de->id, para->id, false); const bool p = e && e->pre; pre.setToggleState (p, J::dontSendNotification); pre.setButtonText (p ? "PRE" : "POS"); v.setText (txtDb (s.getValue()), J::dontSendNotification); }
        void paint (J::Graphics& g) override { g.setColour (m.cor (para->id)); g.fillRoundedRectangle (4, 5, 96, (float) getHeight() - 10, 4); g.setColour (J::Colours::white); g.setFont (J::FontOptions (12.f)); g.drawText (U (rotulo (*para).c_str()), 8, 5, 88, getHeight() - 10, J::Justification::centred, true); }
        void resized() override { auto r = getLocalBounds().withTrimmedLeft (106); pre.setBounds (r.removeFromRight (46).reduced (2, 5)); v.setBounds (r.removeFromRight (48)); s.setBounds (r); s.setMouseDragSensitivity (std::max (40, r.getWidth() - 14)); }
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

#include "PainelBasico.h"

// ---------- busca de plugins ----------
inline J::String soLetras (const J::String& s)
{
    J::String o; const auto com = U ("áàâãäéêèëíìîïóòôõöúùûüçñÁÀÂÃÄÉÊÈËÍÌÎÏÓÒÔÕÖÚÙÛÜÇÑ"), sem = J::String ("aaaaaeeeeiiiiooooouuuucnaaaaaeeeeiiiiooooouuuucn");
    for (auto c : s.toLowerCase()) { const int i = com.indexOfChar (c); if (i >= 0) c = sem[i]; if (J::CharacterFunctions::isLetterOrDigit (c)) o += J::String::charToString (c); } return o;
}
struct BuscaPlugins : J::Component, J::ListBoxModel, J::TextEditor::Listener, J::FileDragAndDropTarget
{
    Mesa& m; std::function<void (J::PluginDescription)> escolheu; J::Array<J::PluginDescription> todos, achados; J::TextEditor campo; J::ComboBox marca; J::ListBox lista { {}, this }; J::TextButton por { "Colocar no canal" }, foto { "Escolher foto..." }, tirar { "Tirar foto" }; std::unique_ptr<J::FileChooser> sel; J::Rectangle<int> quadro;
    BuscaPlugins (Mesa& x, std::function<void (J::PluginDescription)> f) : m (x), escolheu (std::move (f))
    {
        for (auto& d : m.lista.getTypes()) if (! d.isInstrument) todos.add (d);
        std::sort (todos.begin(), todos.end(), [] (auto& a, auto& b) { return a.name.compareNatural (b.name) < 0; });
        for (J::Component* c : { (J::Component*) &campo, (J::Component*) &marca, (J::Component*) &lista, (J::Component*) &por, (J::Component*) &foto, (J::Component*) &tirar }) addAndMakeVisible (c);
        campo.setFont (J::FontOptions (18.f)); campo.setTextToShowWhenEmpty (U ("Digite o nome: 4k b, cla, ssl…"), Cor::fraco); campo.setIndents (10, 8); campo.addListener (this); campo.setSelectAllWhenFocused (true);
        marca.addItem ("Todas as marcas", 1); J::StringArray ms; for (auto& d : todos) ms.addIfNotAlreadyThere (d.manufacturerName); ms.sortNatural(); ms.removeEmptyStrings(); for (int i = 0; i < ms.size(); ++i) marca.addItem (ms[i], i + 2); marca.setSelectedId (1, J::dontSendNotification); marca.onChange = [this] { filtrar(); };
        lista.setRowHeight (Fotos::ligado ? 58 : 44); por.onClick = [this] { usar(); }; por.setColour (J::TextButton::buttonColourId, Cor::destaque); por.setColour (J::TextButton::textColourOffId, J::Colours::white);
        foto.onClick = [this] { if (! atual()) return; auto d = *atual(); sel = std::make_unique<J::FileChooser> ("Foto de " + d.name, J::File::getSpecialLocation (J::File::userPicturesDirectory), "*.png;*.jpg;*.jpeg"); J::Component::SafePointer<BuscaPlugins> s (this);
            sel->launchAsync (J::FileBrowserComponent::openMode | J::FileBrowserComponent::canSelectFiles, [s, d] (const J::FileChooser& c) { if (s && c.getResult().existsAsFile()) { Fotos::guardar (d, J::ImageFileFormat::loadFrom (c.getResult())); s->mudou(); } }); };
        tirar.onClick = [this] { if (auto* d = atual()) { Fotos::apagar (*d); mudou(); } }; setSize (Fotos::ligado ? 860 : 600, 580); foto.setVisible (Fotos::ligado); filtrar();
    }
    const J::PluginDescription* atual() const { const int i = lista.getSelectedRow(); return J::isPositiveAndBelow (i, achados.size()) ? &achados.getReference (i) : nullptr; }
    void filtrar()
    {
        auto ps = J::StringArray::fromTokens (campo.getText(), false); const auto junto = soLetras (campo.getText()); const auto mk = marca.getSelectedId() > 1 ? marca.getText() : J::String(); achados.clear(); std::vector<std::pair<int, J::PluginDescription>> v;
        for (auto& d : todos)
        {
            if (mk.isNotEmpty() && d.manufacturerName != mk) continue; const auto n = soLetras (d.name), tudo = n + soLetras (d.manufacturerName); bool ok = true; for (auto& q : ps) { const auto z = soLetras (q); ok &= z.isEmpty() || tudo.contains (z); } if (! ok) continue;
            v.push_back ({ junto.isEmpty() ? 2 : n.startsWith (junto) ? 0 : n.contains (junto) ? 1 : 2, d });
        }
        std::stable_sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first < b.first; }); for (auto& x : v) achados.add (x.second);
        lista.updateContent(); lista.selectRow (0); lista.scrollToEnsureRowIsOnscreen (0); mudou();
    }
    void mudou() { const bool tem = atual() != nullptr; por.setEnabled (tem); foto.setEnabled (tem); tirar.setVisible (Fotos::ligado && tem && Fotos::arq (*atual()).existsAsFile()); lista.repaint(); repaint(); }
    void usar() { if (auto* d = atual()) { auto c = *d; auto f = escolheu; f (c); } }
    void textEditorTextChanged (J::TextEditor&) override { filtrar(); }
    void textEditorReturnKeyPressed (J::TextEditor&) override { usar(); }
    void textEditorEscapeKeyPressed (J::TextEditor&) override { if (campo.isEmpty()) { if (auto* w = findParentComponentOfClass<JanelaSolta>()) w->closeButtonPressed(); } else campo.clear(); }
    bool keyPressed (const J::KeyPress& k) override { const int d = k == J::KeyPress::downKey ? 1 : k == J::KeyPress::upKey ? -1 : 0; if (! d) return false; lista.selectRow (J::jlimit (0, std::max (0, achados.size() - 1), lista.getSelectedRow() + d)); return true; }
    void parentHierarchyChanged() override { J::Component::SafePointer<BuscaPlugins> s (this); J::MessageManager::callAsync ([s] { if (s && s->isShowing()) s->campo.grabKeyboardFocus(); }); }
    bool isInterestedInFileDrag (const J::StringArray& f) override { return Fotos::ligado && f.size() == 1 && J::File (f[0]).hasFileExtension ("png;jpg;jpeg"); }
    void filesDropped (const J::StringArray& f, int, int) override { if (auto* d = atual()) { Fotos::guardar (*d, J::ImageFileFormat::loadFrom (J::File (f[0]))); mudou(); } }
    int getNumRows() override { return achados.size(); }
    void selectedRowsChanged (int) override { mudou(); }
    void listBoxItemDoubleClicked (int, const J::MouseEvent&) override { usar(); }
    static void semFoto (J::Graphics& g, J::Rectangle<float> q, const J::PluginDescription& d, float t)
    { const auto c = J::Colour::fromHSV ((float) (std::abs (d.manufacturerName.hashCode()) % 360) / 360.f, .45f, .5f, 1.f); g.setGradientFill (J::ColourGradient::vertical (c, q.getY(), c.darker (.5f), q.getBottom())); g.fillRoundedRectangle (q, 4); g.setColour (J::Colours::white); g.setFont (J::FontOptions (t, J::Font::bold)); g.drawText (d.name.substring (0, 2).toUpperCase(), q, J::Justification::centred); }
    void paintOverChildren (J::Graphics& g) override { if (Fotos::ligado || ! achados.isEmpty()) return; g.setColour (Cor::fraco); g.setFont (J::FontOptions (14.f)); g.drawText (U ("Nenhum plugin com esse nome."), quadro, J::Justification::centred); }
    void paintListBoxItem (int i, J::Graphics& g, int w, int h, bool on) override
    {
        if (! J::isPositiveAndBelow (i, achados.size())) return; auto& d = achados.getReference (i); if (on) { g.setColour (Cor::destaque.withAlpha (.35f)); g.fillRoundedRectangle (3, 2, (float) w - 6, (float) h - 4, 5); }
        const int x0 = Fotos::ligado ? 92 : 14, y0 = (h - 38) / 2; J::Rectangle<float> q (9, 7, 72, (float) h - 14); if (Fotos::ligado) { auto im = Fotos::pegar (d); g.setOpacity (1.f); if (im.isValid()) g.drawImage (im, q, J::RectanglePlacement::centred); else semFoto (g, q, d, 15.f); }
        g.setColour (Cor::texto); g.setFont (J::FontOptions (15.f, J::Font::bold)); g.drawText (d.name, x0, y0, w - x0 - 58, 21, J::Justification::centredLeft, true); g.setColour (Cor::fraco); g.setFont (J::FontOptions (12.f)); g.drawText (d.manufacturerName, x0, y0 + 21, w - x0 - 58, 17, J::Justification::centredLeft, true); g.drawText (d.pluginFormatName == "AudioUnit" ? "AU" : d.pluginFormatName, w - 54, 0, 44, h, J::Justification::centredRight);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (12); auto t = r.removeFromTop (38); marca.setBounds (t.removeFromRight (200)); t.removeFromRight (8); campo.setBounds (t); r.removeFromTop (10); if (! Fotos::ligado) { por.setBounds (r.removeFromBottom (40)); r.removeFromBottom (8); lista.setBounds (r); quadro = r; return; } auto d = r.removeFromRight (390); r.removeFromRight (12); lista.setBounds (r);
        por.setBounds (d.removeFromBottom (40)); d.removeFromBottom (8); auto b = d.removeFromBottom (28); tirar.setBounds (b.removeFromRight (100)); b.removeFromRight (6); foto.setBounds (b.removeFromRight (130)); d.removeFromBottom (8); quadro = d;
    }
    void paint (J::Graphics& g) override
    {
        g.fillAll (Cor::fundo); if (! Fotos::ligado) return; auto q = quadro.toFloat(); g.setColour (Cor::cartao); g.fillRoundedRectangle (q, 6); auto* d = atual(); g.setColour (Cor::fraco); g.setFont (J::FontOptions (14.f));
        if (! d) { g.drawText (todos.isEmpty() ? U ("Clique em \"Buscar plugins\" na barra de cima.") : U ("Nenhum plugin com esse nome."), q, J::Justification::centred); return; }
        auto base = q.reduced (12); auto tx = base.removeFromBottom (74); auto im = Fotos::pegar (*d); g.setOpacity (1.f); if (im.isValid()) g.drawImage (im, base, J::RectanglePlacement::centred); else semFoto (g, base.withSizeKeepingCentre (base.getWidth() * .7f, base.getHeight() * .6f), *d, 64.f);
        g.setColour (Cor::texto); g.setFont (J::FontOptions (20.f, J::Font::bold)); g.drawText (d->name, tx.removeFromTop (28), J::Justification::centred, true); g.setColour (Cor::fraco); g.setFont (J::FontOptions (13.f)); g.drawText (d->manufacturerName + "   |   " + (d->pluginFormatName == "AudioUnit" ? "AU" : d->pluginFormatName) + "   |   " + d->version, tx.removeFromTop (20), J::Justification::centred, true);
        if (! im.isValid()) g.drawText (U ("A foto entra sozinha na primeira vez que você abrir."), tx, J::Justification::centred, true);
    }
};

struct BotaoMais : J::Component, J::SettableTooltipClient
{
    std::function<void()> f; J::String txt; BotaoMais() { setRepaintsOnMouseActivity (true); }
    void paint (J::Graphics& g) override { auto r = getLocalBounds().toFloat().reduced (2); g.setColour (isMouseOver() ? Cor::destaque : Cor::fosco); const float d[] { 5, 4 }; J::Path p, q; p.addRoundedRectangle (r, 6); J::PathStrokeType (1.2f).createDashedStroke (q, p, d, 2); g.fillPath (q); g.setFont (J::FontOptions (30.f)); g.drawText ("+", r.withSizeKeepingCentre (40, 40).translated (0, -14), J::Justification::centred); g.setFont (J::FontOptions (11.f)); g.drawFittedText (txt, r.withSizeKeepingCentre (r.getWidth() - 6, 30).translated (0, 18).toNearestInt(), J::Justification::centred, 2); }
    void mouseUp (const J::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) f(); }
};

struct EnvioUI : J::Component                        // um envio na faixa: clique cria ou abre, arrastar muda o nivel
{
    static constexpr int kVis = 4; Mesa& m; FaixaPtr f; int k; std::function<void()> mudou; double p0 = 0; bool mexeu = false; J::String ant;
    EnvioUI (Mesa& x, FaixaPtr y, int n) : m (x), f (std::move (y)), k (n) { setRepaintsOnMouseActivity (true); }
    std::shared_ptr<Envio> e() const { return k < (int) f->envios.size() ? f->envios[(size_t) k] : nullptr; }
    bool resto() const { return k == kVis - 1 && (int) f->envios.size() > kVis; }
    J::String chave() const { auto v = e(); return v ? J::String (v->destino) + ":" + J::String (v->nivel.load(), 4) + (v->pre ? "p" : "") + J::String ((int) f->envios.size()) : J::String(); }
    void medir() { auto c = chave(); if (c != ant) { ant = c; repaint(); } }
    void paint (J::Graphics& g) override
    {
        auto q = getLocalBounds().toFloat().reduced (0, .5f); auto v = e(); const bool so = isMouseOverOrDragging(); g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.32f) : Cor::medidor.withAlpha (.7f)); g.fillRoundedRectangle (q, 3); g.setFont (J::FontOptions (10.5f));
        if (! v) { g.setColour (so ? Cor::texto : Cor::risco); g.drawText (so ? "+ envio" : "+", q, J::Justification::centred); return; } if (resto()) { g.setColour (Cor::texto); g.drawText ("+ " + J::String ((int) f->envios.size() - kVis + 1) + " envios", q, J::Justification::centred); return; }
        const auto c = m.cores.count (v->destino) ? m.cor (v->destino) : Cor::destaque; const double d = emDb (v->nivel); const float w = q.getWidth() * (float) dbParaFader (d); { J::Graphics::ScopedSaveState s (g); J::Path cl; cl.addRoundedRectangle (q, 3); g.reduceClipRegion (cl); g.setColour (c.withAlpha (.62f)); g.fillRect (q.withWidth (w)); g.setColour (c.brighter (.5f)); if (w > 1) g.fillRect (q.getX() + w - 1.5f, q.getY(), 1.5f, q.getHeight()); }
        auto o = m.motor.achar (v->destino); g.setColour (Cor::texto); g.drawText (so || getWidth() > 110 ? (getWidth() > 110 && o ? U (rotulo (*o).c_str()) + "  " : J::String()) + txtDb (d) + (v->pre ? " PRE" : "") : (o ? U (rotulo (*o).c_str()) : J::String ("?")) + (v->pre ? U (" ·P") : J::String()), q.reduced (4, 0), J::Justification::centredLeft, true);
    }
    void criar (bool troca = false)
    {
        J::PopupMenu p; J::Component::SafePointer<EnvioUI> s (this); const int velho = troca && e() ? e()->destino : 0;
        for (auto [t, n] : { std::pair<Tipo, const char*> { Tipo::fx, "Efeitos (FX)" }, { Tipo::bus, "Grupos" }, { Tipo::matriz, "Matrizes" } }) { bool cab = false; for (auto& d : m.motor.faixas) if (d->tipo == t && ! m.motor.envio (f->id, d->id, false) && m.motor.podeEnviar (f->id, d->id)) { if (! cab) p.addSectionHeader (n); cab = true; J::PopupMenu::Item i (U (rotulo (*d).c_str())); if (m.cores.count (d->id)) i.colour = m.cor (d->id); i.action = [s, id = d->id, velho] { if (! s) return; if (velho) { auto a = s->m.motor.envio (s->f->id, velho, false), b = s->m.motor.envio (s->f->id, id, true); if (a && b) { b->nivel = a->nivel.load(); b->pre = a->pre.load(); s->m.motor.tirarEnvio (s->f->id, velho); } } else s->m.motor.envio (s->f->id, id, true); s->m.sujo = true; if (s->mudou) s->mudou(); }; p.addItem (i); } }
        if (p.getNumItems() == 0) p.addItem ("Nenhum destino livre", false, false, nullptr); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (this));
    }
    void mouseDown (const J::MouseEvent&) override { mexeu = false; if (auto v = e()) p0 = dbParaFader (emDb (v->nivel)); }
    void mouseDrag (const J::MouseEvent& ev) override { auto v = e(); if (! v || resto() || ev.mods.isPopupMenu() || (! mexeu && std::abs (ev.getDistanceFromDragStartX()) < 4)) return; mexeu = true; v->nivel = ganho (faderParaDb (J::jlimit (0.0, 1.0, p0 + ev.getDistanceFromDragStartX() / (double) std::max (150, getWidth())))); m.sujo = true; repaint(); }
    void mouseUp (const J::MouseEvent& ev) override;
};

struct CampoNome : J::TextEditor                     // nome escrito na propria plaqueta; Tab vai para a proxima
{
    std::function<void (int)> fim; bool acabou = false;  // 0 confirma, 1 proxima, -1 anterior, 9 cancela
    void acabar (int c) { if (acabou) return; acabou = true; auto f = fim; J::MessageManager::callAsync ([f, c] { f (c); }); }
    bool keyPressed (const J::KeyPress& k) override { if (k.getKeyCode() == J::KeyPress::tabKey) { acabar (k.getModifiers().isShiftDown() ? -1 : 1); return true; } if (k == J::KeyPress::returnKey) { acabar (0); return true; } if (k == J::KeyPress::escapeKey) { acabar (9); return true; } return TextEditor::keyPressed (k); }
    void focusLost (FocusChangeType t2) override { TextEditor::focusLost (t2); acabar (0); }
};

struct BotaoSolo : J::TextButton                     // botao direito abre a escolha de onde o solo sai
{
    std::function<void()> menu; explicit BotaoSolo (const J::String& s) : J::TextButton (s) { setColour (buttonOnColourId, J::Colour (0xfff2c230)); setColour (textColourOnId, J::Colours::black); }
    void mouseDown (const J::MouseEvent& e) override { if (! e.mods.isPopupMenu()) J::TextButton::mouseDown (e); } void mouseUp (const J::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (menu) menu(); } else J::TextButton::mouseUp (e); }
};
struct BotaoFita : BotaoSolo                           // REC e PLAY do alto: desenho em cima, tempo embaixo
{
    bool rec, aceso = false; J::String tempo; explicit BotaoFita (bool r) : BotaoSolo (r ? "REC" : "PLAY"), rec (r) {}
    void por (bool a, const J::String& s) { if (a != aceso || s != tempo) { aceso = a; tempo = s; repaint(); } }
    void paintButton (J::Graphics& g, bool sobre, bool baixo) override
    {
        getLookAndFeel().drawButtonBackground (g, *this, aceso ? (rec ? J::Colour (0xffa82a23) : Cor::ambar.darker (.35f)) : findColour (buttonColourId), sobre, baixo); auto r = getLocalBounds().toFloat(); auto i = r.withHeight (r.getHeight() * .62f).withSizeKeepingCentre (15, 15).translated (0, 1); J::Path p;
        if (aceso) p.addRoundedRectangle (i.reduced (1.5f), 1.5f); else if (rec) p.addEllipse (i); else p.addTriangle (i.getX() + 1.5f, i.getY(), i.getX() + 1.5f, i.getBottom(), i.getRight() + 1, i.getCentreY()); g.setColour (aceso ? J::Colours::white : rec ? Cor::verm : Cor::verde); g.fillPath (p);
        g.setColour (aceso ? J::Colours::white : Cor::fraco); g.setFont (J::FontOptions (aceso ? 11.5f : 9.5f, J::Font::bold)); g.drawText (aceso ? tempo : getButtonText(), r.withTrimmedTop (r.getHeight() * .60f).withTrimmedBottom (2), J::Justification::centred, false);
    }
};
struct FaixaUI : J::Component
{
    Mesa& m; FaixaPtr f; Tela& tela; J::Slider trim, pan, fader; J::TextButton ent, sai, mudo { "MUTE" }, alvo, fase { U ("Ø") }, bdca { "DCA" }; BotaoSolo solo { "S" }; J::OwnedArray<EnvioUI> envs; bool linha = false; int luz = 0, luzAntes = -1; Regua mE, mS; BotaoInsert ins[kInserts]; LuzBasico basico; std::unique_ptr<MiniPA> mini; BotaoSolo bLado { U ("+ à parte") }; void menuLado(); J::TextButton bLim; float limVis = 1.f; J::Label valor; J::Rectangle<int> cab, caixa, rot;
    FaixaUI (Mesa&, FaixaPtr, Tela&);
    J::Colour cor() const { return m.cor (f->id); }
    bool e (Tipo t) const { return f->tipo == t; }
    static std::array<J::Rectangle<int>, 5> colunas (int w) { std::array<J::Rectangle<int>, 5> c; const int l[] { 130, 100, 130, std::max (200, w - 130 - 100 - 130 - 130 - 40), 130 }; int x = 6; for (int i = 0; i < 5; ++i) { c[(size_t) i] = { x, 0, l[i], 40 }; x += l[i] + 7; } return c; }
    void porEmLinha() { linha = true; for (J::Component* c : { (J::Component*) &trim, (J::Component*) &pan, (J::Component*) &fader, (J::Component*) &mudo, (J::Component*) &solo, (J::Component*) &valor, (J::Component*) &mE, (J::Component*) &mS, (J::Component*) &alvo, (J::Component*) &fase }) c->setVisible (false); for (auto& i : ins) i.setVisible (false); basico.setVisible (false); bLim.setVisible (false); if (mini) { mini->setVisible (false); bLado.setVisible (false); for (auto* v : envs) v->setVisible (true); } }
    void valores(); std::shared_ptr<Envio> envioNoFader (bool criar) const; void menuLim(); std::unique_ptr<CampoNome> campo; int cliques = 0; void editarNome(); void mouseDoubleClick (const J::MouseEvent& ev) override { if (cab.contains (ev.getPosition())) { ++cliques; editarNome(); } }
    void textos(); void medir(); void resized() override; void paint (J::Graphics&) override; void paintOverChildren (J::Graphics&) override; void mouseUp (const J::MouseEvent&) override; void mouseDrag (const J::MouseEvent&) override; void mouseMove (const J::MouseEvent& ev) override { setMouseCursor (cab.contains (ev.getPosition()) ? J::MouseCursor::PointingHandCursor : J::MouseCursor::NormalCursor); } bool levando = false;
    void menuNome(); void menuAlvo(); void menuEntrada(); void menuSaida(); void menuDca(); void menuInsert (int); void menuPlugins();
};

inline J::Colour corLat (double ms) { return ms < 1 ? J::Colour (0xff5ff0b8) : ms < 5 ? J::Colour (0xffffc857) : J::Colour (0xffff6a5c); }
inline J::String txtMs (double v) { return J::String (v, 1) + " ms"; }

struct PainelCanal;
struct LinhaRack : J::Component                      // um plugin no rack
{
    PainelCanal& pa; Mesa& m; std::shared_ptr<Insert> i; J::Colour cor; int n; bool aberto = false; float uso = -1, ve = -90, vs = -90; int px = -1, yIni = 0; bool arrasta = false;
    LinhaRack (PainelCanal& q, Mesa& x, std::shared_ptr<Insert> p, J::Colour c, int k) : pa (q), m (x), i (std::move (p)), cor (c), n (k) { setRepaintsOnMouseActivity (true); }
    bool baixa() const { return getHeight() < 58; } int xf() const { return baixa() ? 0 : 68; } J::Rectangle<int> bLiga() const { return { 12 + xf(), baixa() ? (getHeight() - 22) / 2 : getHeight() - 31, 58, 22 }; }
    void medir (float e, float s)
    { if (! i) return; ve = std::max ((float) emDb (e), ve - 1.2f); vs = std::max ((float) emDb (s), vs - 1.2f); const int q = (int) (ve * 2) * 1000 + (int) (vs * 2); const float u = i->uso * 100; if (q != px || std::abs (u - uso) > .1f) { px = q; uso = u; repaint(); } }
    void paint (J::Graphics& g) override
    {
        auto q = getLocalBounds().toFloat().reduced (1, 2); const bool sobre = isMouseOver();
        if (! i) { g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.3f) : Cor::medidor); g.fillRoundedRectangle (q, 5); g.setColour (sobre ? Cor::texto : Cor::risco); g.setFont (J::FontOptions (13.f)); g.drawText (sobre ? U ("+  Colocar plugin") : J::String (n + 1), q, J::Justification::centred); return; }
        auto& d = plug (i)->desc; const bool ruim = i->falhou || ! plug (i)->inst, on = i->ativo && i->ligado && ! ruim; auto c = Cor::cartao.interpolatedWith (cor, on && m.cores.count (idFaixa()) ? (Cor::escuro ? .22f : .12f) : 0.f); if (! on) c = c.darker (Cor::escuro ? .25f : .04f); if (sobre || aberto) c = c.brighter (.08f);
        g.setGradientFill (J::ColourGradient::vertical (c.brighter (.08f), q.getY(), c.darker (.2f), q.getBottom())); g.fillRoundedRectangle (q, 5); g.setColour (aberto ? Cor::destaque : J::Colours::black.withAlpha (Cor::escuro ? .55f : .15f)); g.drawRoundedRectangle (q.reduced (aberto ? 1.f : .5f), 5, aberto ? 2.f : 1.f);
        if (aberto) { J::Path s; s.addTriangle (q.getRight() - 1, q.getCentreY() - 7, q.getRight() - 1, q.getCentreY() + 7, q.getRight() - 9, q.getCentreY()); g.setColour (Cor::destaque); g.fillPath (s); }
        g.setColour (Cor::fraco); g.setFont (J::FontOptions (11.f)); { const int xo = xf(); if (xo) { J::Rectangle<float> z (7, 8, 66, (float) getHeight() - 16); g.setColour (J::Colours::black.withAlpha (Cor::escuro ? .45f : .12f)); g.fillRoundedRectangle (z, 4); auto im = Fotos::pegar (d); g.setOpacity (on ? 1.f : .4f); if (im.isValid()) g.drawImage (im, z.reduced (2), J::RectanglePlacement::centred); else BuscaPlugins::semFoto (g, z.reduced (2), d, 17.f); g.setOpacity (1.f); } }
        const int xn = 80; const float yb = baixa() ? (float) getHeight() - 22 : (float) bLiga().getY(); g.setColour (on ? Cor::texto : Cor::fraco); g.setFont (J::FontOptions (15.f, J::Font::bold)); g.drawFittedText (d.name, xn, baixa() ? 2 : 6, getWidth() - xn - (i->elo ? 78 : 60), 22, J::Justification::centredLeft, 1, .75f); if (i->elo) desenharElo (g, (float) getWidth() - 73, 15);
        if (getHeight() > 68) { g.setColour (Cor::fraco); g.setFont (J::FontOptions (11.f)); g.drawText (d.manufacturerName, xn, 26, getWidth() - xn - 60, 15, J::Justification::centredLeft, true); }
        g.setColour (Cor::fraco); g.setFont (J::FontOptions (17.f, J::Font::bold)); g.drawText (U ("⋯"), getWidth() - 56, 4, 26, 22, J::Justification::centred);
        // liga/desliga
        auto b = bLiga().toFloat(); const auto cb = ruim ? J::Colour (0xffd8403a) : on ? J::Colour (0xff1f9d76) : Cor::campo; if (on) { g.setColour (cb.withAlpha (.25f)); g.fillRoundedRectangle (b.expanded (1.5f), 5); } g.setGradientFill (J::ColourGradient::vertical (cb.brighter (.2f), b.getY(), cb.darker (.15f), b.getBottom())); g.fillRoundedRectangle (b, 4); g.setColour (on || ruim ? J::Colours::white : Cor::fraco); g.setFont (J::FontOptions (11.f, J::Font::bold)); g.drawText (ruim ? "FALHOU" : ! i->ativo ? "INATIVO" : on ? "LIGADO" : "BYPASS", b, J::Justification::centred);
        // latencia e CPU
        const double v = i->ativo ? m.ms (plug (i)->latencia()) : 0; const float x0 = b.getRight() + 8; g.setColour (Cor::escuro ? corLat (v) : corLat (v).darker (.6f)); g.setFont (J::FontOptions (13.f, J::Font::bold)); g.drawText (txtMs (v) + (i->compensar || v < .01 ? "" : " *"), J::Rectangle<float> (x0, yb, 50, baixa() ? 18.f : 22.f), J::Justification::centredLeft);
        const float u = i->ativo ? std::max (0.f, i->uso.load() * 100) : 0, xc = x0 + 52, lc = (float) getWidth() - 34 - xc; if (lc > 30) { g.setColour (Cor::fraco); g.setFont (J::FontOptions (10.5f)); g.drawText ("CPU " + J::String (u, 1) + "%", J::Rectangle<float> (xc, yb, lc, 12), J::Justification::centredLeft); J::Rectangle<float> k (xc, yb + 13, lc, 4); g.setColour (J::Colours::black.withAlpha (Cor::escuro ? .55f : .15f)); g.fillRoundedRectangle (k, 2.5f); g.setColour (u > 40 ? Cor::verm : u > 20 ? Cor::ambar : Cor::verde); g.fillRoundedRectangle (k.withWidth (std::max (2.f, lc * std::min (1.f, u / 50))), 2.5f); }
        // nivel na entrada e na saida do plugin
        for (int k = 0; k < 2; ++k) { J::Rectangle<float> z ((float) getWidth() - 25 + (float) k * 6, 9, 4, (float) getHeight() - 18); g.setColour (J::Colours::black.withAlpha (Cor::escuro ? .6f : .15f)); g.fillRect (z); const float w = k ? vs : ve, pr = J::jlimit (0.f, 1.f, (w + 60) / 60); g.setColour (w > -1 ? Cor::verm : w > -9 ? Cor::ambar : Cor::verde); g.fillRect (z.removeFromBottom (z.getHeight() * pr)); }
    }
    int idFaixa() const; void mouseDown (const J::MouseEvent&) override { yIni = getY(); arrasta = false; } void mouseDrag (const J::MouseEvent&) override; void mouseUp (const J::MouseEvent&) override;
};

struct PainelCanal : J::Component                    // pagina de um canal: faixa, rack e o plugin aberto dentro da mesa
{
    Mesa& m; FaixaPtr f; Tela& tela; FaixaUI faixa; J::OwnedArray<LinhaRack> ls; J::TextButton bBas { U ("Básico: graves, gate, EQ, compressor") }; std::unique_ptr<PainelBasico> bas; void abrirBasico (bool); J::TextButton volta { U ("‹ Mesa") }, ant { U ("‹") }, prox { U ("›") }, op { U ("Opções") };
    J::TextButton pAnt { U ("▲") }, pProx { U ("▼") }, bAB { "A" }, bCop { "Copiar ajuste" }, bCol { "Colar ajuste" }, bSep { "Abrir externo" }; J::Rectangle<int> topo, area, rodape; J::String resumo, txtNivel; float ne = -90, ns = -90;
    std::shared_ptr<Insert> sel; std::unique_ptr<Encaixe> ed; bool grande = false; J::uint32 abriu = 0;
    PainelCanal (Mesa&, FaixaPtr, Tela&); ~PainelCanal() override; void montar(); void medir(); void botoes();
    void escolher (std::shared_ptr<Insert>); void largar(); void soltar(); void encaixar(); void mover (int de, int para); void passar (int d); void menuVazio(); int alturaCelula() const { return ls.isEmpty() ? 80 : ls[0]->getHeight(); } int topoLista() const { return topo.getBottom() + 30; }
    void childBoundsChanged (J::Component*) override; void resized() override; void paint (J::Graphics&) override;
};

struct PainelLatencia : J::Component, J::ListBoxModel, J::Timer      // quem esta atrasando a mesa
{
    struct L { FaixaPtr f; std::shared_ptr<Insert> i; int s; bool conta; }; Mesa& m; std::function<void (int)> ir; std::vector<L> v; J::ListBox lista { {}, this }; J::TextButton busca { U ("Procurar onde dá para baixar") }; std::vector<std::shared_ptr<Insert>> fila; size_t vez = 0; std::map<Insert*, int> ganho; bool mediu = false;
    PainelLatencia (Mesa& x, std::function<void (int)> f) : m (x), ir (std::move (f)) { addAndMakeVisible (lista); lista.setRowHeight (34); setSize (700, 520); addAndMakeVisible (busca); busca.setColour (J::TextButton::buttonColourId, Cor::destaque); busca.setColour (J::TextButton::textColourOffId, J::Colours::white); busca.onClick = [this] { procurar(); }; timerCallback(); startTimer (500); }
    void procurar()
    {
        if (vez < fila.size()) { fila.clear(); vez = 0; botao(); startTimer (500); return; }
        if (mediu && ganho.size()) { for (auto& f : m.todas()) for (auto& i : f->inserts) if (ganho.count (i.get())) m.porDobro (i, true); ganho.clear(); mediu = false; timerCallback(); botao(); return; }
        fila.clear(); vez = 0; ganho.clear(); mediu = false; for (auto& x : v) if (! plug (x.i)->querDobro) fila.push_back (x.i); if (fila.empty()) mediu = true; botao(); startTimer (30);
    }
    void botao() { busca.setButtonText (vez < fila.size() ? "Parar   (medindo " + J::String ((int) vez + 1) + " de " + J::String ((int) fila.size()) + ")" : ! mediu ? U ("Procurar onde dá para baixar") : ganho.empty() ? U ("Nenhum outro plugin ganha com isso") : "Baixar em " + J::String ((int) ganho.size()) + (ganho.size() == 1 ? " plugin" : " plugins")); }
    void timerCallback() override
    { if (vez < fila.size()) { auto i = fila[vez]; const int d = m.latenciaEmDobro (i); if (d >= 0 && d < plug (i)->latencia()) ganho[i.get()] = d; if (++vez >= fila.size()) { mediu = true; startTimer (500); } botao(); }
      v.clear(); for (auto& f : m.todas()) for (auto& i : f->inserts) if (i->ativo && plug (i)->latencia() > 0) v.push_back ({ f, i, plug (i)->latencia(), m.motor.noCaminhoMaisLento (f->id) }); std::stable_sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.s > b.s; }); lista.updateContent(); lista.repaint(); repaint(); }
    int getNumRows() override { return (int) v.size(); }
    void listBoxItemClicked (int i, const J::MouseEvent&) override { if (i < (int) v.size()) { const int id = v[(size_t) i].f->id; ir (id); } }
    void paintListBoxItem (int i, J::Graphics& g, int w, int h, bool) override
    {
        if (i >= (int) v.size()) return; auto& x = v[(size_t) i]; g.setColour (i % 2 ? Cor::campo : Cor::cartao); g.fillRect (0, 0, w, h); g.setColour (m.cor (x.f->id)); g.fillRoundedRectangle (6, 7, 6, (float) h - 14, 3); g.setFont (J::FontOptions (14.f));
        g.setColour (Cor::texto); g.drawText (plug (x.i)->desc.name, 22, 0, 210, h, J::Justification::centredLeft, true); g.setColour (Cor::fraco); g.drawText (U (rotulo (*x.f).c_str()), 238, 0, 110, h, J::Justification::centredLeft, true); g.setColour (Cor::escuro ? corLat (m.ms (x.s)) : Cor::texto); g.drawText (txtMs (m.ms (x.s)), 352, 0, 80, h, J::Justification::centredRight);
        g.setColour (x.conta ? J::Colour (0xffff6a5c) : Cor::fraco); g.setFont (J::FontOptions (12.f)); g.drawText (x.conta ? "no caminho mais lento" : ! x.i->compensar ? U ("sem compensação") : U ("não soma no total"), 448, 0, 128, h, J::Justification::centredLeft); if (auto z = ganho.find (x.i.get()); z != ganho.end()) { g.setColour (Cor::verde); g.drawText ("pode ir a " + txtMs (m.ms (z->second)), 576, 0, w - 580, h, J::Justification::centredLeft); } else if (plug (x.i)->querDobro) { g.setColour (Cor::verde); g.drawText (U ("já reduzido"), 576, 0, w - 580, h, J::Justification::centredLeft); }
    }
    void paint (J::Graphics& g) override
    {
        g.fillAll (Cor::fundo); auto r = getLocalBounds().reduced (12); g.setColour (Cor::texto); g.setFont (J::FontOptions (16.f, J::Font::bold)); const double pl = m.latenciaPlacaMs(), a = m.ms (m.motor.latenciaPlugins()), p = m.ms (m.motor.latenciaMaisLento());
        g.drawText ("Placa e buffer " + txtMs (pl) + "  +  plugins " + txtMs (a) + "  =  " + txtMs (pl + a), r.removeFromTop (24), J::Justification::centredLeft); g.setColour (Cor::fraco); g.setFont (J::FontOptions (12.5f));
        if (p > a + .05) { g.setColour (J::Colour (0xffffc857)); g.drawText (U ("Há canal sem compensação chegando ") + txtMs (p - a) + " depois dos outros.", r.removeFromTop (18), J::Justification::centredLeft); g.setColour (Cor::fraco); }
        g.drawFittedText (U ("Alguns plugins atrasam menos quando gastam mais processador: aperte o botão para medir. Nos outros o atraso é do próprio efeito, e só sai trocando ou deixando inativo. Buffer menor na placa também baixa. Clique num plugin para ir ao canal."), getLocalBounds().reduced (12).removeFromBottom (40).withTrimmedRight (270), J::Justification::centredLeft, 3);
        if (v.empty()) g.drawText (U ("Nenhum plugin está atrasando o som."), getLocalBounds(), J::Justification::centred);
    }
    void resized() override { lista.setBounds (getLocalBounds().reduced (12).withTrimmedTop (50).withTrimmedBottom (48)); busca.setBounds (getLocalBounds().reduced (12).removeFromBottom (36).removeFromRight (260)); }
};

struct Aba : J::Component                            // botao de pagina com mini medidores
{
    Mesa& m; J::String nome; std::vector<FaixaPtr> fs; bool sel = false, minha = false, alvo = false; int pag = 0; std::function<void()> clique, menu;
    Aba (Mesa& x) : m (x) {}
    void paint (J::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1); const auto base = sel ? Cor::destaque.darker (Cor::escuro ? .55f : .1f) : Cor::cartao;
        g.setGradientFill (J::ColourGradient::vertical (base.brighter (.08f), r.getY(), base.darker (.15f), r.getBottom())); g.fillRoundedRectangle (r, 6); g.setColour (sel ? Cor::destaque : Cor::escuro ? J::Colours::black.withAlpha (.6f) : Cor::linha); g.drawRoundedRectangle (r, 6, sel ? 1.4f : 1.f); if (alvo) { g.setColour (Cor::destaque.withAlpha (.35f)); g.fillRoundedRectangle (r, 6); }
        g.setColour (sel ? J::Colours::white : Cor::texto); g.setFont (J::FontOptions (13.f, sel ? J::Font::bold : J::Font::plain)); g.drawText (nome, r.withHeight (24).reduced (4, 0), J::Justification::centred, true);
        const int q = std::min (16, (int) fs.size()); if (! q) return; const float w = (r.getWidth() - 16) / (float) q, h = 13, y = r.getBottom() - 6;
        for (int i = 0; i < q; ++i) { auto& f = *fs[(size_t) i]; const float p = J::jlimit (0.f, 1.f, ((float) emDb (std::max (f.vis[2], f.vis[3])) + 60) / 60), x = r.getX() + 8 + (float) i * w; g.setColour (Cor::escuro || sel ? J::Colours::black.withAlpha (.45f) : Cor::medidor); g.fillRect (x, y - h, w - 1.5f, h); g.setColour (p > .97f ? Cor::verm : m.cores.count (f.id) ? m.cor (f.id).brighter (.2f) : Cor::verde); g.fillRect (x, y - h * p, w - 1.5f, h * p); }
    }
    void mouseUp (const J::MouseEvent& e) override { if (! getLocalBounds().contains (e.getPosition())) return; if (menu && (e.mods.isPopupMenu() || e.getLengthOfMousePress() > 500)) menu(); else clique(); }
};

#include "Paginas.h"
#include "Teste.h"

inline std::unique_ptr<J::Component> criarCenas (Mesa&, Tela&, int&, std::function<std::unique_ptr<J::Component>()>);
struct FolhaViva : J::Component { virtual void textos() = 0; virtual void medir() = 0; }; inline std::unique_ptr<J::Component> criarPatch (Mesa&, Tela&, int& aba, const std::vector<FaixaPtr>&);
class Tela : public J::Component, private J::Timer
{
public:
    friend struct App;
    static constexpr int kFixas = 8;
    Tela (Mesa& x) : m (x)
    {
        for (auto* b : { &bPlug, &bPlaca, &bSalvar, &bAbrir, &bAuto, &bTema, &bAtual, &bIpad, &bMais, &bDes, &bRef, &bFad, &bNuc, &bMidi, &bGrav, &bTeste, &bSinal, &bConf }) addAndMakeVisible (b); m.lerProntos(); bConf.onClick = [this] { abrirConf(); }; ligarSuperficie(); bTeste.onClick = [this] { abrirTeste(); }; bSinal.onClick = [this] { abrirSinal(); }; bDes.setTooltip (U ("Desfazer (Cmd+Z)")); bRef.setTooltip (U ("Refazer (Cmd+Shift+Z)")); bDes.onClick = [this] { desfazer (false); }; bRef.onClick = [this] { desfazer (true); }; bFad.onClick = [this] { menuEnvio(); }; bNuc.onClick = [this] { menuNucleos(); }; bMidi.onClick = [this] { menuMidi(); }; bGrav.onClick = [this] { abrirGravador(); }; m.midi.aoReceber = [this] (const Midi::Msg& x) { midiChegou (x); }; bIpad.onClick = [this] { if (jIpad) jIpad->toFront (true); else if (abrirIpad) jIpad = abrirIpad(); };
        addAndMakeVisible (bRec); addAndMakeVisible (bToca); bRec.setTooltip (U ("Gravar todas as entradas. Botão direito: opções da gravação")); bToca.setTooltip (U ("Tocar a gravação. Botão direito: escolher a gravação e o ponto")); bRec.menu = bToca.menu = [this] { abrirGravador(); }; bRec.onClick = [this] { apertarRec(); }; bToca.onClick = [this] { tocarFita (! m.gravador.tocando()); };
        addAndMakeVisible (bSolo); bSolo.setTooltip (U ("Tira todos os solos. Botão direito: onde o solo sai")); bSolo.onClick = [this] { m.motor.limparSolo(); verSolo(); textos(); }; bSolo.menu = [this] { menuSolo(); };
        vista.setViewedComponent (&pista, false); vista.setScrollBarsShown (false, true); vista.setScrollBarThickness (12); addAndMakeVisible (vista);
        addAndMakeVisible (aviso);
        aviso.setColour (J::Label::backgroundColourId, J::Colour (0xfffbe6b3)); aviso.setColour (J::Label::textColourId, J::Colour (0xff222b36)); aviso.setVisible (false); aviso.addMouseListener (this, false);
        bPlug.onClick = [this] { if (! varre) varre = std::make_unique<Varredura> (m); };
        bPlaca.onClick = [this] { placa(); };
        bSalvar.onClick = [this] { avisar (m.salvar (true) ? U ("Sessão salva.") : U ("NÃO consegui salvar a sessão. Confira o espaço em disco."), 2500); };
        bAbrir.onClick = [this] { J::PopupMenu p, n, en; p.addItem (U ("Abrir sessão…"), [this] { escolher (false); }); p.addItem (U ("Salvar cópia como…"), [this] { escolher (true); }); p.addSeparator(); p.addItem (U ("Conferir antes do culto"), [this] { abrirConf(); });
            n.addSectionHeader (U ("A sessão atual vai para um arquivo .anterior")); n.addItem (U ("Criar mesa vazia"), [this] { nova(); });
            if (Mesa::antiga().existsAsFile()) p.addItem (U ("Abrir a sessão que eu usava antes"), [this] { carregar (Mesa::antiga()); });
            { J::PopupMenu h; int nh = 0; for (auto& c : Mesa::copias()) { if (++nh > 20) break; h.addItem (c.getLastModificationTime().formatted ("%d/%m  %H:%M:%S"), [this, c] { carregar (c); }); } p.addSubMenu (U ("Voltar para uma cópia de antes"), h, nh > 0); } p.addItem ("Desfazer", ! m.hist.empty(), false, [this] { desfazer (false); }); p.addItem ("Refazer", ! m.refaz.empty(), false, [this] { desfazer (true); });
            en.addItem (U ("Ligar em sequência (canal 1 = entrada 1…)"), [this] { m.entradasEmSequencia (true); textos(); }); en.addItem ("Desligar todas", [this] { m.entradasEmSequencia (false); textos(); }); p.addSubMenu ("Entradas dos canais", en); p.addSubMenu (U ("Nova sessão"), n); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (bAbrir)); };
        bAuto.onClick = [this] { if (jAuto) { jAuto->toFront (true); return; } jAuto = new JanelaSolta ("AutoTrim", new PainelAuto (m, [this] { textos(); }), true); };
        bAtual.onClick = [this] { menuAtualizar(); };
        bTema.onClick = [this] { J::PopupMenu p; p.addItem ("Claro", true, Cor::fundo == Cor::baseClaro, [this] { tema (Cor::baseClaro); }); p.addItem ("Escuro", true, Cor::fundo == Cor::baseEscuro, [this] { tema (Cor::baseEscuro); });
            p.addItem (U ("Escolher cor de fundo…"), [this] { balao (std::make_unique<EscolherCor> (Cor::fundo, [this] (J::Colour c) { tema (c); }), bTema.getScreenBounds()); }); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (bTema)); };
        bMais.onClick = [this] { m.paginas.push_back ({ U ("Página ") + J::String (m.paginas.size() + 1), {} }); m.sujo = true; abas(); irPara (kFixas + (int) m.paginas.size() - 1); escolherCanais ((int) m.paginas.size() - 1); };
        m.aoMudar = [this] { if (mestre) mestre->textos(); }; lado.ir = [this] (int i) { irVista (i); }; lado.usar = [this] (int i) { executar (i); }; lado.editar = [this] (int i) { editarAtalho (i); }; addAndMakeVisible (lado); addAndMakeVisible (mudos); mudos.mudou = [this] { textos(); }; mudos.verDcas = [this] { modo = 0; irPara (7); }; setWantsKeyboardFocus (true);
       #if JUCE_MAC
        Teclas::ligar ([this] (const Tecla& t, bool rep) { return tecla (t, rep); });
       #endif
        setSize (1440, 880); refazer(); startTimerHz (30);
    }
    ~Tela() override {
       #if JUCE_MAC
        Teclas::desligar();
       #endif
        { auto& q = m.superficie; q.lista = nullptr; q.achar = nullptr; q.aoMexer = q.aoSelecionar = q.aoAtalho = nullptr; q.aoSolo = nullptr; q.qualAberta = nullptr; } jSup.deleteAndZero(); m.midi.aoReceber = nullptr; m.midi.aprender.reset(); jPdf.deleteAndZero(); jSinal.deleteAndZero(); jPA.deleteAndZero(); jConf.deleteAndZero(); jTeste.deleteAndZero(); jGrav.deleteAndZero(); jQueda.deleteAndZero(); jAtalho.deleteAndZero(); jFal.deleteAndZero(); jElo.deleteAndZero(); jIpad.deleteAndZero(); jDest.deleteAndZero(); escondida.reset(); espelho.reset(); folha.reset(); m.aoMudar = nullptr; varre.reset(); jAuto.deleteAndZero(); jPlaca.deleteAndZero(); jBusca.deleteAndZero(); jLat.deleteAndZero(); painel.reset(); janelas.clear(); }

    std::vector<FaixaPtr> daPagina (int p) const
    {
        std::vector<FaixaPtr> v; if (p >= kFixas) { if (p - kFixas < (int) m.paginas.size()) for (int i : m.paginas[(size_t) (p - kFixas)].ids) if (m.existe (i)) v.push_back (m.motor.achar (i)); return v; }
        for (int i : m.fixas[(size_t) p]) if (m.existe (i)) v.push_back (m.motor.achar (i));
        return v;
    }
    void abrirCanal (int id) { canal = ultimoCanal = id; refazerDepois(); }
    void fecharCanal() { canal = -1; refazerDepois(); }
    int canalAberto() const { return canal; }
    void abrirBasico (int id) { if (canal != id) { canal = ultimoCanal = id; refazer(); } if (painel) painel->abrirBasico (true); }
    int envioPara() const { return destinoFader; }
    void porEnvio (int id) { auto f = m.motor.achar (id); destinoFader = id > 0 && f && ! f->oculta ? id : -1; textos(); verEnvio(); }
    void verEnvio() { auto f = destinoFader > 0 ? m.motor.achar (destinoFader) : nullptr; if (destinoFader > 0 && (! f || f->oculta)) destinoFader = -1; const bool on = destinoFader > 0; const auto n = on ? U ("Faders: envio › ") + U (rotulo (*f).c_str()) : U ("Faders: volume"); if (bFad.getButtonText() != n) bFad.setButtonText (n); bFad.setColour (J::TextButton::buttonColourId, on ? (m.cores.count (destinoFader) ? m.cor (destinoFader) : Cor::ambar) : Cor::campo); bFad.setColour (J::TextButton::textColourOffId, on ? J::Colours::white : Cor::texto); }
    void menuEnvio()
    {
        J::PopupMenu p; J::Component::SafePointer<Tela> s (this); auto ir = [s] (int i) { return [s, i] { if (s) s->porEnvio (i); }; }; p.addSectionHeader (U ("O que os faders mexem")); p.addItem ("Volume dos canais", true, destinoFader < 0, ir (-1));
        for (auto [t2, nm] : { std::pair<Tipo, const char*> { Tipo::fx, "Envio para efeitos (FX)" }, { Tipo::bus, "Envio para grupos" }, { Tipo::matriz, "Envio para matrizes" } }) { J::PopupMenu q; for (auto& f : m.motor.faixas) if (f->tipo == t2 && ! f->oculta) q.addItem (U (rotulo (*f).c_str()), true, destinoFader == f->id, ir (f->id)); if (q.getNumItems()) p.addSubMenu (nm, q); }
        p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (bFad));
    }
    void aprenderMidi (int alvo, int id, const J::String& nome) { if (! m.midi.ligado) m.midi.por (true); auto a = std::make_unique<Midi::Mapa>(); a->alvo = alvo; a->id = id; m.midi.aprender = std::move (a); m.sujo = true; avisar (U ("Mexa agora no controle MIDI que vai mandar no ") + nome + ". " + (m.midi.nomes().isEmpty() ? U ("Nenhum aparelho MIDI encontrado ainda.") : m.midi.nomes().joinIntoString (", ")), 15000); }
    void esquecerMidi (int id) { for (int a : { Midi::fader, Midi::mudo, Midi::solo, Midi::pan }) m.midi.esquecer (a, id); m.sujo = true; }
    void midiChegou (const Midi::Msg& x)
    {
        if (x.tipo == Midi::programa && m.midi.cenaPorPrograma) { if (x.num < (int) m.cenas.size()) carregarCena (x.num); return; }
        for (auto& q : m.midi.mapas)
        {
            if (q.tipo != x.tipo || q.canal != x.canal || q.num != x.num) continue; if (q.alvo == Midi::atalho) { if (x.v > .5f || (x.tipo == Midi::nota && x.v > 0)) if (q.id >= 0 && q.id < 16 && m.atalhos[(size_t) q.id].tipo != Atalho::nada) executar (q.id); return; } auto f = m.motor.achar (q.id); if (! f || f->oculta) return;
            if (q.alvo == Midi::fader) { if (Midi::cruzou (q, x.v, (float) dbParaFader (emDb (f->fader)))) { f->fader = ganho (faderParaDb (x.v)); q.ult = x.v; } } else if (q.alvo == Midi::pan) { if (Midi::cruzou (q, x.v, (f->pan + 1) / 2)) f->pan = std::abs (x.v - .5f) < .006f ? 0.f : x.v * 2 - 1; }
            else if (q.alvo == Midi::mudo) { if (x.tipo == Midi::cc) f->mudo = x.v > .5f; else if (x.v > 0) f->mudo = ! f->mudo; } else if (q.alvo == Midi::solo && x.v > 0) { solar (f, false); return; }
            m.sujo = true; mostrarValores (q.id); return;
        }
    }
    bool aberto (const Insert* i) const { for (auto& j : janelas) if (j->ins.get() == i) return true; return false; }
    PainelCanal* rack() { return painel.get(); }
    void vizinho (int d) { auto v = daPagina (m.pagina); if (v.empty()) return; int k = -1; for (int i = 0; i < (int) v.size(); ++i) if (v[(size_t) i]->id == canal) k = i; for (int n = 0; n < (int) v.size(); ++n) { k = (k + d + (int) v.size()) % (int) v.size(); if (v[(size_t) k]->tipo != Tipo::dca) { abrirCanal (v[(size_t) k]->id); return; } } }
    std::weak_ptr<Insert>& ultimo (int id) { return ultimos[id]; }
    void fecharSoJanela (const Insert* i) { fecharSe ([i] (auto& x) { if (x->ins.get() != i) return false; plug (x->ins)->lerEstado(); return true; }); }
    struct Copia { J::PluginDescription d; J::MemoryBlock e; bool tem = false; } copia;
    void irPara (int p) { canal = -1; if (modo != 3) modo = 0; m.pagina = p; m.sujo = true; refazerDepois(); }
    bool paginaMinha() const { return m.pagina >= kFixas && m.pagina - kFixas < (int) m.paginas.size(); }
    // -------- limpar e nomear --------
    void limparFaixa (int id, bool tudo) { auto f = m.motor.achar (id); if (! f) return; for (auto& i : f->inserts) fecharJanela (i.get()); if (tudo) m.resetar (*f); else m.tirarPlugins (*f); textos(); avisar (tudo ? U ("Canal resetado. Para voltar: botão direito no nome > Limpar > Desfazer.") : U ("Plugins apagados. Para voltar: botão direito no nome > Limpar > Desfazer."), 6000); }
    void desfazerLimpeza() { const int id = m.motor.achar (m.faixaLimpa ? m.faixaLimpa->getIntAttribute ("id") : -1) ? m.faixaLimpa->getIntAttribute ("id") : -1; if (id < 0) return; for (auto& i : m.motor.achar (id)->inserts) fecharJanela (i.get()); m.desfazerLimpeza(); textos(); avisar (U ("Canal de volta como estava."), 3000); }
    FaixaUI* faixaNaTela (int id) { if (painel) return painel->f->id == id ? &painel->faixa : nullptr; for (auto& c : cartoes) if (c->f->id == id) return c.get(); if (auto* q = rotas()) for (auto& l : q->ls) if (l->f->id == id) return l.get(); return nullptr; }
    void nomearVizinho (int id, int d)
    {
        auto v = daPagina (m.pagina); int k = -1; for (int i = 0; i < (int) v.size(); ++i) if (v[(size_t) i]->id == id) k = i; if (k < 0) return; k += d; int alvo = -1;
        if (k >= 0 && k < (int) v.size()) alvo = v[(size_t) k]->id; else { const int p = m.pagina + d; if (m.pagina > 3 || p < 0 || p > 3) return; auto w = daPagina (p); if (w.empty()) return; m.pagina = p; alvo = d > 0 ? w.front()->id : w.back()->id; if (canal < 0) refazer(); }      // fim da pagina: segue na proxima
        if (canal >= 0) { if (m.motor.achar (alvo)->tipo == Tipo::dca) return; canal = ultimoCanal = alvo; refazer(); }
        if (auto* f = faixaNaTela (alvo)) { if (! painel && modo == 0) { const int x = f->getX(); if (x < vista.getViewPositionX()) vista.setViewPosition (x, 0); else if (f->getRight() > vista.getViewPositionX() + vista.getViewWidth()) vista.setViewPosition (f->getRight() - vista.getViewWidth(), 0); } f->editarNome(); }
    }

    // -------- menu lateral, cenas e atalhos --------
    int vista2() const { return canal >= 0 ? 1 : modo; }
    void irVista (int i)
    {
        if (i == 1) { if (! m.existe (ultimoCanal) || m.motor.achar (ultimoCanal)->tipo == Tipo::dca) { ultimoCanal = 0; for (auto& f : daPagina (m.pagina)) if (f->tipo != Tipo::dca) { ultimoCanal = f->id; break; } } modo = 0; abrirCanal (ultimoCanal); return; }
        modo = i; canal = -1; refazerDepois();
    }
    int abaCenas = 0; void irMomento (int k) { if (k < 0 || k >= (int) m.roteiro.size()) { avisar (m.roteiro.empty() ? U ("O roteiro está vazio. Monte em Cenas > Roteiro do culto.") : U ("Fim do roteiro."), 3000); return; } const auto r = m.irMomento (k); textos(); verRoteiro(); avisar (m.nomeDoMomento (k) + (r.aviso.isEmpty() ? J::String() : ".  " + r.aviso), r.aviso.isEmpty() ? 2500 : 7000); }
    void salvarMomento (bool vai) { const int k = m.rotAtual, n = m.salvarVolumes (k); if (k < 0) return; if (n == 0) { avisar (U ("Esta música ainda não tem faders escolhidos. Clique nela com o botão direito e marque o que ela vai mexer."), 5000); if (! vai) return; } if (vai && k + 1 < (int) m.roteiro.size()) irMomento (k + 1); else { verRoteiro(); if (n) avisar ("Volume salvo em " + m.nomeDoMomento (k) + ".", 2500); } }
    std::unique_ptr<J::FileChooser> selPdf; void importarPdf(); void abrirPdf (const J::File&); void usarLido (const std::set<int>&, bool);
    void medirRoteiro(); void verRoteiro(); void abrirSinal(); void cacaNaPagina (bool on) { for (auto& f : daPagina (m.pagina)) if (f->tipo == Tipo::canal) f->caca = on && (Mesa::batizado (*f) || f->entradaL >= 0); m.caca.ver (m.todas()); m.sujo = true; textos(); }
    void carregarCena (int k) { m.fez ("carregar cena"); const int f = m.carregarCena (k); if (f < 0) { avisar (U ("Essa cena não existe."), 3000); return; } textos(); if (folha) folha->repaint(); avisar ("Cena: " + m.cenas[(size_t) k].nome + (f ? U ("   (") + J::String (f) + U (" plugins da cena não estão mais no canal)") : J::String()), 3000); }
    void executar (int i)
    {
        auto& a = m.atalhos[(size_t) i]; lado.piscar (i); const int n = (int) m.cenas.size();
        switch (a.tipo)
        {
            case Atalho::plugins: case Atalho::mutar: m.alternar (a); textos(); break;
            case Atalho::cena: carregarCena (a.valor); break;
            case Atalho::proxima: if (n) carregarCena (std::min (n - 1, m.cenaAtual + 1)); break;
            case Atalho::anterior: if (n) carregarCena (std::max (0, m.cenaAtual - 1)); break;
            case Atalho::momento: irMomento (m.rotAtual + 1); break;
            case Atalho::tap: m.tocarTempo(); break;
            case Atalho::pagina: modo = 0; irPara (a.valor); break;
            case Atalho::tom: if (! m.aplicarTom (a) && m.tomNaoFoi.empty()) avisar (U ("Nenhum afinador na mesa para mudar o tom."), 3000); break;
            default: editarAtalho (i);
        }
    }
    // Sem saida de fone escolhida, o primeiro solo pergunta: assim ninguem cala o P.A. sem querer.
    bool podeSolar() const { return m.motor.soloNoFone() || m.soloPA; }
    void solar (const FaixaPtr& f, bool sozinho) { if (! f->solo && ! podeSolar()) { textos(); avisar (U ("Escolha onde o solo vai sair. No fone, o P.A. não muda."), 6000); if (isShowing()) menuSolo(); return; } const bool on = ! f->solo || (sozinho && [&] { for (auto& o : m.todas()) if (o != f && o->solo) return true; return false; }()); if (sozinho) m.motor.limparSolo(); f->solo = on; m.motor.refazerSolo(); verSolo(); textos(); }
    void verSolo() { const bool s = m.motor.temSolo(), a = s && (J::Time::getMillisecondCounter() / 400 % 2 == 0); if (bSolo.getToggleState() != a) bSolo.setToggleState (a, J::dontSendNotification); const J::String n = ! s ? "SOLO" : m.motor.soloNoFone() ? "FONE" : "SOLO"; if (bSolo.getButtonText() != n) bSolo.setButtonText (n); }
    void menuSolo()
    {
        J::PopupMenu p; J::Component::SafePointer<Tela> s (this); auto poe = [s] (int v) { if (! s) return; s->m.motor.limparSolo(); s->m.motor.foneFis = v; s->m.soloPA = v < 0; s->m.motor.refazerSolo(); s->m.sujo = true; s->verSolo(); s->textos(); }; const int fo = m.motor.foneFis; J::StringArray n; if (auto* d = m.placa.getCurrentAudioDevice()) n = d->getOutputChannelNames(); const int q = n.size() ? n.size() : 64;
        p.addSectionHeader ("O solo sai"); p.addItem (U ("No P.A.: as outras faixas CALAM para a igreja"), true, m.soloPA && ! m.motor.soloNoFone(), [poe] { poe (-1); }); J::PopupMenu f; std::set<int> usadas; for (auto& x : m.todas()) if (x->tipo == Tipo::master || x->tipo == Tipo::matriz) usadas.insert (x->saidaFis);
        for (int i = 0; i + 1 < q; i += 2) { const bool u = usadas.count (i) > 0; f.addItem (J::String (i + 1) + " / " + J::String (i + 2) + (n[i].isNotEmpty() ? "   " + n[i] : J::String()) + (u ? U ("   (já em uso)") : J::String()), ! u, fo == i, [poe, i] { poe (i); }); }
        p.addSubMenu (U ("No fone, sem mexer no P.A.: escolher saída"), f, true, nullptr, m.motor.soloNoFone()); p.addSeparator(); p.addItem ("Tirar todos os solos", m.motor.temSolo(), false, [s] { if (s) s->bSolo.onClick(); }); p.showMenuAsync (J::PopupMenu::Options());
    }
    void escolherElo (std::shared_ptr<Insert> i)
    {
        std::vector<ListaMarcar::Item> v; for (auto& f : m.todas()) for (auto& o : f->inserts) if (Mesa::iguais (i, o)) v.push_back ({ U (rotulo (*f).c_str()), m.cor (f->id), o->uid, o == i || (i->elo && o->elo == i->elo) });
        J::Component::SafePointer<Tela> s (this); jElo.deleteAndZero(); jElo = new JanelaSolta ("Vincular " + plug (i)->desc.name, new ListaMarcar (std::move (v), {}, [s, i] (std::vector<int> x) { if (s) { s->m.vincular (i, x); s->textos(); } }), false);
    }
    void editarAtalho (int i) { jAtalho.deleteAndZero(); capturando = nullptr; J::Component::SafePointer<Tela> s (this); jAtalho = new JanelaSolta ("Atalho " + J::String (i + 1), new EditorAtalho (m, i, [s] { if (s) s->lado.repaint(); }, [s] (std::function<void (Tecla)> f) { if (s) { s->capturando = std::move (f); s->grabKeyboardFocus(); } }), false); }
    void desfazer (bool refaz) { if (arr.id >= 0 || arrP.i || jTeste) return; for (auto& j : janelas) plug (j->ins)->lerEstado(); if (painel && painel->sel) plug (painel->sel)->lerEstado(); if (! (refaz ? m.refazerPasso() : m.desfazer())) { avisar (refaz ? U ("Nada para refazer.") : U ("Nada para desfazer."), 2000); return; } std::set<const Insert*> vivos; m.paraTodos ([&] (auto& i) { vivos.insert (i.get()); }); fecharSe ([&] (auto& x) { return ! vivos.count (x->ins.get()); }); if (escondida && ! vivos.count (escondida->ins.get())) escondida.reset(); if (espelho && ! vivos.count (espelho->ins.get())) espelho.reset(); if (painel && painel->sel && ! vivos.count (painel->sel.get())) painel->largar(); if (jBusca) jBusca.deleteAndZero(); const int c = canal; painel.reset(); cartoes.clear(); botoes.clear(); canal = c; refazer(); textos(); avisar (refaz ? U ("Refeito.") : U ("Desfeito."), 1800); }
    static bool ehDesfazer (const Tecla& t, bool& r) { const auto n = t.nome.toLowerCase(); if (! n.endsWith ("z") || ! (n.contains (U ("⌘")) || n.contains ("cmd") || n.contains ("ctrl") || n.contains ("command"))) return false; r = n.contains (U ("⇧")) || n.contains ("shift"); return true; }
    bool tecla (const Tecla& t, bool repetida)
    {
        if (capturando) { auto f = std::move (capturando); capturando = nullptr; f (t.nome == "Esc" ? Tecla() : t); return true; }
        if (auto* c = J::Component::getCurrentlyFocusedComponent()) if (auto* e = dynamic_cast<J::TextInputTarget*> (c)) if (e->isTextInputActive()) return false;
        if (bool rf = false; ehDesfazer (t, rf)) { if (! repetida) desfazer (rf); return true; }
        for (int i = 0; i < 16; ++i) if (m.atalhos[(size_t) i].tipo != Atalho::nada && m.atalhos[(size_t) i].tecla.vale() && m.atalhos[(size_t) i].tecla == t) { if (! repetida) executar (i); return true; }
        return false;
    }
   #if ! JUCE_MAC
    bool keyPressed (const J::KeyPress& k) override { Tecla t; t.cod = k.getKeyCode(); t.mods = (k.getModifiers().isShiftDown() ? 1 : 0) | (k.getModifiers().isCtrlDown() ? 2 : 0) | (k.getModifiers().isAltDown() ? 4 : 0); t.nome = k == J::KeyPress::escapeKey ? J::String ("Esc") : k.getTextDescription(); return tecla (t, false); }
   #endif

    // -------- arrastar faixas pelo nome --------
    int indiceEm (J::Point<int> tela2) { auto q = pista.getLocalPoint (nullptr, tela2); return J::jlimit (0, (int) cartoes.size() + (emMao && emMaoAqui ? 1 : 0), J::roundToInt ((double) q.x / std::max (1, passoX))); }
    void pegarFaixa (FaixaUI& f, J::Point<int> p)
    {
        if (arr.id >= 0 || canal >= 0) return; arr = { f.f->id, m.pagina, p, J::Time::getMillisecondCounter(), -1 }; fantasma.im = f.createComponentSnapshot (f.getLocalBounds(), true, 1.f); fantasma.pega = f.getLocalPoint (nullptr, p); fantasma.setSize (f.getWidth(), f.getHeight()); addAndMakeVisible (fantasma); fantasma.toFront (false); f.setAlpha (.25f); arrastarFaixa (p);
    }
    void arrastarFaixa (J::Point<int> p)
    {
        if (arr.id < 0) return; arr.p = p; auto q = getLocalPoint (nullptr, p); fantasma.setTopLeftPosition (q - fantasma.pega); const bool dentro = vista.getBounds().expanded (0, 40).contains (q) && abaEm (p) < 0;
        marca.setVisible (dentro); if (dentro) { if (marca.getParentComponent() != &pista) pista.addChildComponent (marca); marca.setVisible (true); marca.setBounds (indiceEm (p) * passoX - 5, 0, 5, pista.getHeight()); marca.toFront (false); }
        for (int i = 0; i < botoes.size(); ++i) { const bool a = botoes[i]->getScreenBounds().contains (p); if (a != botoes[i]->alvo) { botoes[i]->alvo = a; botoes[i]->repaint(); } }
    }
    // -------- arrastar plugins entre faixas (Option copia) --------
    FaixaUI* faixaEm (J::Point<int> p) { auto dentro = [&] (FaixaUI& f) { return f.isShowing() && f.f->tipo != Tipo::dca && f.getScreenBounds().contains (p); }; if (vista.isVisible() && vista.getScreenBounds().contains (p)) for (auto& c : cartoes) if (dentro (*c)) return c.get(); if (mestre && dentro (*mestre)) return mestre.get(); if (painel && dentro (painel->faixa)) return &painel->faixa; return nullptr; }
    static int espacoEm (FaixaUI& f, J::Point<int> p) { const int n = (int) f.f->inserts.size(), y = f.getLocalPoint (nullptr, p).y; for (int i = 0; i < kInserts; ++i) if (y < f.ins[i].getBottom()) return std::min (i, n); return n; }
    void pegarPlugin (FaixaUI& f, int k, J::Point<int> p)
    {
        if (arr.id >= 0 || arrP.i) return; arrP = { f.f->inserts[(size_t) k], f.f->id, p, false }; arr.p = p; arr.aba = -1; arr.t = J::Time::getMillisecondCounter(); auto& b = f.ins[k]; fantasma.im = b.createComponentSnapshot (b.getLocalBounds(), true, 1.f); fantasma.pega = { b.getWidth() / 2, b.getHeight() / 2 }; fantasma.setSize (b.getWidth(), b.getHeight()); addAndMakeVisible (fantasma); fantasma.toFront (false); arrastarPlugin (p, false);
    }
    void arrastarPlugin (J::Point<int> p, bool copia)
    {
        if (! arrP.i) return; arr.p = p; arrP.copia = copia; fantasma.copia = copia; fantasma.setTopLeftPosition (getLocalPoint (nullptr, p) - fantasma.pega); fantasma.repaint();
        auto* f = faixaEm (p); const bool cheia = f && (int) f->f->inserts.size() >= kInserts && (copia || f->f->id != arrP.de); if (! f) alvoP.setVisible (false); else { const int k = std::min (espacoEm (*f, p), kInserts - 1); alvoP.ruim = cheia; alvoP.linhaSo = k < (int) f->f->inserts.size(); auto b = getLocalArea (f, f->ins[k].getBounds()); addChildComponent (alvoP); alvoP.setBounds (alvoP.linhaSo ? b.withHeight (4).translated (0, -2) : b); alvoP.setVisible (true); alvoP.toFront (false); fantasma.toFront (false); alvoP.repaint(); }
        for (auto* b : botoes) { const bool a = b->getScreenBounds().contains (p); if (a != b->alvo) { b->alvo = a; b->repaint(); } }
    }
    void soltarPlugin (bool copia)
    {
        if (! arrP.i) return; auto a = arrP; arrP = {}; fantasma.setVisible (false); fantasma.copia = false; alvoP.setVisible (false); auto* f = faixaEm (arr.p); const int k = f ? espacoEm (*f, arr.p) : 0; const int id = f ? f->f->id : -1;
        J::Component::SafePointer<Tela> s (this); J::MessageManager::callAsync ([s, a, k, id, copia] { if (s) s->concluirPlugin (a.i, a.de, id, k, copia); });      // o botao que recebeu o clique ainda existe: conclui depois
    }
    void concluirPlugin (std::shared_ptr<Insert> i, int de, int para, int k, bool copia)
    {
        auto a = m.motor.achar (de), b = para >= 0 ? m.motor.achar (para) : nullptr; emMao.reset(); for (auto* x : botoes) { x->alvo = false; x->repaint(); } if (! a || ! b) return;
        J::String erro; if (! copia && a != b) fecharJanela (i.get()); auto n = m.levarPlugin (i, *a, *b, k, copia, erro); if (! n) { avisar (erro.isNotEmpty() ? erro : U ("Não consegui levar o plugin."), 5000); return; }
        textos(); if (copia) avisar (plug (n)->desc.name + U (" copiado para ") + U (rotulo (*b).c_str()) + ".", 3000); else if (a != b) avisar (plug (n)->desc.name + U (" foi de ") + U (rotulo (*a).c_str()) + " para " + U (rotulo (*b).c_str()) + ".", 3000);
    }
    int abaEm (J::Point<int> p) const { for (auto* b : botoes) if (b->getScreenBounds().contains (p)) return b->pag; return -1; }
    void soltarFaixa()
    {
        if (arr.id < 0) return; auto a = arr; arr.id = -1; const auto q = getLocalPoint (nullptr, a.p); const int aba = abaEm (a.p); if (aba >= 0) m.colocar (a.id, a.de, aba, 1 << 20); else if (vista.getBounds().expanded (0, 40).contains (q)) m.colocar (a.id, a.de, m.pagina, indiceEm (a.p));
        fantasma.setVisible (false); marca.setVisible (false); J::Component::SafePointer<Tela> s (this); J::MessageManager::callAsync ([s] { if (s) { s->refazer(); s->emMao.reset(); s->fantasma.im = {}; } });      // a faixa que recebeu o clique so some depois
    }
    void passoArrasto()                                 // 30 vezes por segundo: troca de pagina ao parar em cima e rola nas pontas
    {
        if (arr.id < 0 && ! arrP.i) return; const int aba = abaEm (arr.p); const auto t = J::Time::getMillisecondCounter(); if (aba != arr.aba) { arr.aba = aba; arr.t = t; }
        if (aba >= 0 && aba != m.pagina && t - arr.t > 450) { if (canal >= 0) return; m.pagina = aba; refazer(); if (arrP.i) arrastarPlugin (arr.p, arrP.copia); else arrastarFaixa (arr.p); return; }
        if (arrP.i) { const bool c = J::ModifierKeys::getCurrentModifiersRealtime().isAltDown(); if (c != arrP.copia) arrastarPlugin (arr.p, c); }
        const auto q = vista.getLocalPoint (nullptr, arr.p); if (q.y > 0 && q.y < vista.getHeight()) { const int d = q.x > vista.getWidth() - 40 ? 14 : q.x < 40 ? -14 : 0; if (d) { vista.setViewPosition (std::max (0, vista.getViewPositionX() + d), 0); if (arrP.i) arrastarPlugin (arr.p, arrP.copia); else arrastarFaixa (arr.p); } }
    }
    void refazer()
    {
        if (m.pagina < 0 || m.pagina >= kFixas + (int) m.paginas.size()) m.pagina = 0;
        painel.reset(); if (canal >= 0 && ! m.existe (canal)) canal = -1;
        if ((arr.id >= 0 || arrP.i) && ! emMao) for (auto& c : cartoes) if (c && c->f->id == (arrP.i ? arrP.de : arr.id)) { emMao = std::move (c); addAndMakeVisible (*emMao); emMao->setAlpha (0.f); emMao->setBounds (-400, 0, emMao->getWidth(), emMao->getHeight()); break; }      // continua recebendo o mouse durante o arraste
        emMaoAqui = false; cartoes.erase (std::remove (cartoes.begin(), cartoes.end(), nullptr), cartoes.end()); cartoes.clear(); pista.removeAllChildren(); folha.reset(); vista.setVisible (canal < 0 && modo == 0); lado.sel = vista2(); lado.repaint(); for (auto* b : { &bPlug, &bPlaca, &bTema, &bIpad, &bAtual, &bNuc, &bMidi, &bGrav, &bTeste, &bSinal, &bConf }) b->setVisible (modo == 4 && canal < 0);
        if (canal < 0 && modo == 2) folha = criarCenas (m, *this, abaCenas, [this] { return std::make_unique<PainelCenas> (m, [this] (int k) { carregarCena (k); }, [this] (J::String s) { avisar (s, 3000); }, [this] { textos(); }); });
        if (canal < 0 && modo == 3) { auto fs = daPagina (m.pagina); fs.erase (std::remove_if (fs.begin(), fs.end(), [] (auto& f) { return f->tipo == Tipo::dca; }), fs.end()); if (fs.empty()) fs.push_back (m.motor.master); folha = criarPatch (m, *this, abaRotas, fs); } if (folha) addAndMakeVisible (*folha);
        if (canal >= 0) { painel = std::make_unique<PainelCanal> (m, m.motor.achar (canal), *this); addAndMakeVisible (*painel); }
        else if (modo == 0) for (auto& f : daPagina (m.pagina)) { cartoes.push_back (std::make_unique<FaixaUI> (m, f, *this)); pista.addAndMakeVisible (*cartoes.back()); if (arr.id == f->id) cartoes.back()->setAlpha (.25f); }
        const char* n[] { "canal", "canal", "canal", "canal", "FX", "grupo", "matriz", "DCA" }; const int vaga = m.pagina < kFixas ? m.livre (m.pagina) : 0;
        mais.txt = m.pagina < kFixas ? J::String ("Adicionar ") + n[m.pagina] : U ("Escolher canais"); pista.addChildComponent (mais); mais.setVisible (vaga || m.pagina >= kFixas);
        mais.f = [this, vaga] { if (vaga) { m.criar (vaga); refazerDepois(); } else if (paginaMinha()) escolherCanais (m.pagina - kFixas); };
        mestre = std::make_unique<FaixaUI> (m, m.motor.master, *this); addAndMakeVisible (*mestre); abas(); resized();
    }
    void refazerDepois() { J::Component::SafePointer<Tela> s (this); J::MessageManager::callAsync ([s] { if (s) s->refazer(); }); }
    void textos() { for (auto& c : cartoes) c->textos(); if (mestre) mestre->textos(); if (painel) painel->montar(); if (auto* q = dynamic_cast<FolhaViva*> (folha.get())) q->textos(); lado.repaint(); for (auto* a : botoes) a->repaint(); }
    void avisar (const J::String& t, int ms = 0) { aviso.setText ("  " + t, J::dontSendNotification); aviso.setVisible (true); some = ms ? J::Time::getMillisecondCounter() + (J::uint32) ms : 0; resized(); }
    void atualizar() { timerCallback(); }
    void tirarSolos() { bSolo.onClick(); } J::String nomeAtalho (const Atalho& a, int i) const { return lado.nome (a, i); }
    void mostrarValores (int id) { for (auto& c : cartoes) if (c->f->id == id) c->valores(); if (mestre && id == 0) mestre->valores(); if (painel && painel->f->id == id) painel->faixa.valores(); }
    void tema (J::Colour c)
    {
        Cor::guardar (c); if (auto* v = dynamic_cast<Visu*> (&J::LookAndFeel::getDefaultLookAndFeel())) v->cores();
        faseVista = -1; for (auto* w : { (J::DocumentWindow*) jAuto.getComponent(), (J::DocumentWindow*) jPlaca.getComponent(), (J::DocumentWindow*) jBusca.getComponent(), (J::DocumentWindow*) jLat.getComponent(), (J::DocumentWindow*) jAtalho.getComponent(), (J::DocumentWindow*) jFal.getComponent(), (J::DocumentWindow*) jSup.getComponent(), (J::DocumentWindow*) jPdf.getComponent(), (J::DocumentWindow*) jSinal.getComponent(), (J::DocumentWindow*) jPA.getComponent(), (J::DocumentWindow*) jElo.getComponent(), (J::DocumentWindow*) jIpad.getComponent(), (J::DocumentWindow*) jDest.getComponent(), findParentComponentOfClass<J::DocumentWindow>() }) if (w) { w->setBackgroundColour (Cor::fundo); w->sendLookAndFeelChange(); w->repaint(); }
        sendLookAndFeelChange(); refazer(); repaint();
    }

    void alternarPlugin (const FaixaPtr& f, const std::shared_ptr<Insert>& i)      // abre no rack do canal; se estiver aberto fora, fecha
    {
        for (auto& j : janelas) if (j->ins == i) { if (J::Time::getMillisecondCounter() - j->abriu > 450) { m.sujo = true; fecharSoJanela (i.get()); if (painel && painel->sel == i) { painel->largar(); painel->montar(); } } return; }
        if (painel && painel->f == f) { painel->escolher (i); return; } if (! plug (i)->inst) { avisar (U ("Este plugin não está instalado neste Mac. Os ajustes dele continuam guardados."), 5000); return; } ultimos[f->id] = i; abrirCanal (f->id);
    }
    void fotografarEscondido (const std::shared_ptr<Insert>& i)      // plugin posto pelo iPad: tira a foto sem aparecer na tela
    {
        if (! Fotos::ligado || ! plug (i)->inst || Fotos::arq (plug (i)->desc).existsAsFile() || plug (i)->inst->getActiveEditor() || escondida) return; escondida = std::make_unique<JanelaPlugin> (m, i, "foto", Cor::fundo, true);
        J::Component::SafePointer<Tela> s (this); escondida->tirou = [s] { J::MessageManager::callAsync ([s] { if (s) { s->escondida.reset(); s->textos(); } }); };
    }
    // Espelho do iPad: usa a tela que ja estiver aberta no Mac; se nenhuma estiver, abre uma fora da vista.
    bool espelhar (const std::shared_ptr<Insert>& i, Encaixe::Alvo& a)
    {
        if (! plug (i)->inst) return false; if (painel && painel->sel == i && painel->ed) { a = painel->ed->alvo(); return true; } for (auto& j : janelas) if (j->ins == i) { a = j->alvo(); return true; } if (escondida && escondida->ins == i) { a = escondida->alvo(); return true; }
        if (! espelho || espelho->ins != i) { fecharEspelho(); if (plug (i)->inst->getActiveEditor()) return false; espelho = std::make_unique<JanelaPlugin> (m, i, "espelho", Cor::fundo, true); } a = espelho->alvo(); return true;
    }
    void verCaca() { if (! m.caca.mudou.exchange (false)) return; m.sujo = true; decltype (m.caca.novos) v; { const J::ScopedLock g (m.caca.tr); v.swap (m.caca.novos); } if (v.empty()) return; auto& a = v.back(); if (auto f = m.motor.achar (a.id)) { avisoCaca = U ("Microfonia em ") + U (rotulo (*f).c_str()) + ": cortei " + txtHz (a.hz) + " (" + J::String (a.db, 0) + " dB)."; ++nAvisoCaca; avisar (avisoCaca, 5000); } } J::String avisoCaca; int nAvisoCaca = 0;
    int abaRotas = 0, rotasPag = -1, rotasY = 0; PainelRotas* rotas() const;
    std::vector<FaixaPtr> paraRotas() const      // a mesa inteira; numa pagina sua, os canais dela vem primeiro
    {
        std::vector<FaixaPtr> v; auto por = [&] (const FaixaPtr& f) { if (f && f->tipo != Tipo::dca && std::find (v.begin(), v.end(), f) == v.end()) v.push_back (f); };
        if (m.pagina >= kFixas) for (auto& f : daPagina (m.pagina)) if (f->tipo != Tipo::master) por (f); for (int p = 0; p < 7; ++p) for (auto& f : daPagina (p)) por (f); por (m.motor.master); return v;
    }
    void usarPatch (const J::String& n) { const auto r = m.porPatch (n); textos(); avisar (! r.ok ? U ("Não consegui abrir o patch ") + n + "." : r.aviso.isEmpty() ? "Patch " + n + U (": entradas e saídas trocadas. Cmd+Z volta.") : "Patch " + n + ". " + r.aviso, r.aviso.isEmpty() ? 4000 : 10000); }
    // -------- MASTER: janela do analisador e saida a parte --------
    void abrirPA() { if (jPA) { jPA->toFront (true); return; } jPA = new JanelaSolta (U ("P.A.: frequências e estéreo"), new PainelPA (m), true); }
    void alternarLado() { auto i = m.lado.i; if (! i) { buscarLado(); return; } if (! plug (i)->inst) { avisar (plug (i)->desc.name + U (" não abriu. Botão direito: tentar de novo."), 5000); return; } for (auto& j : janelas) if (j->ins == i) { if (J::Time::getMillisecondCounter() - j->abriu > 450) { m.sujo = true; fecharSoJanela (i.get()); } return; } abrirPlugin (i, U ("Saída à parte  |  ") + plug (i)->desc.name, Cor::fundo); }
    J::String porLado (const J::PluginDescription& d, const J::MemoryBlock* est = nullptr) { m.fez (U ("saída à parte: ") + d.name); if (m.lado.i) fecharJanela (m.lado.i.get()); J::String e; const bool ok = m.porLado (d, est, 0, e); textos(); return ok ? J::String() : U ("Não abriu ") + d.name + (e.isEmpty() ? J::String (".") : ": " + e); }
    void tirarLado() { if (! m.lado.i) return; m.fez (U ("tirar a saída à parte")); fecharJanela (m.lado.i.get()); if (! m.tirarLado()) avisar (U ("O plugin da saída à parte travou e não saiu. O P.A. continua normal."), 6000); textos(); }
    void ligarLado (bool on) { if (auto i = m.lado.i) { if (on && i->falhou) m.religar (i); i->ativo = on; m.sujo = true; textos(); } }
    void religarLado() { if (auto i = m.lado.i) { const auto d = plug (i)->desc; const auto est = plug (i)->estado; if (auto e = porLado (d, &est); e.isNotEmpty()) avisar (e, 6000); } }
    void buscarLado()
    {
        if (m.lista.getNumTypes() == 0) { avisar (U ("Clique em \"Buscar plugins\" primeiro."), 4000); return; } jBusca.deleteAndZero(); J::Component::SafePointer<Tela> s (this);
        jBusca = new JanelaSolta (U ("Escolher plugin para a saída à parte"), new BuscaPlugins (m, [s] (J::PluginDescription d) { if (! s) return; if (const auto e = s->porLado (d); e.isNotEmpty()) { s->avisar (e, 6000); return; } s->alternarLado(); if (s->jBusca) s->jBusca->closeButtonPressed(); }), true);
    }
    void fecharEspelho (const Insert* i = nullptr) { if (! espelho || (i && espelho->ins.get() != i)) return; if (plug (espelho->ins)->lerEstado()) m.sujo = true; espelho.reset(); }
    bool colocarPlugin (const FaixaPtr& f, const J::PluginDescription& d, J::String& erro, std::shared_ptr<Insert>& i)
    { if ((int) f->inserts.size() >= kInserts) { erro = U ("Este canal já tem 8 plugins."); return false; } J::String e; m.fez ("abrir " + d.name); i = m.inserir (*f, d, nullptr, e); if (! i) { erro = U ("Não abriu ") + d.name + ": " + e; return false; } ultimos[f->id] = i; if (painel && painel->f == f) painel->montar(); textos(); return true; }
    void tirarPlugin (const FaixaPtr& f, const std::shared_ptr<Insert>& i) { jTeste.deleteAndZero(); m.fez ("tirar plugin"); fecharJanela (i.get()); if (escondida && escondida->ins == i) escondida.reset(); m.motor.tirarInsert (*f, i); m.sujo = true; if (painel && painel->f == f) painel->montar(); textos(); }
    void abrirPlugin (const std::shared_ptr<Insert>& i, const J::String& t, J::Colour c)
    {
        if (! plug (i)->inst) { avisar (U ("Este plugin não está instalado neste Mac. Os ajustes dele continuam guardados."), 5000); return; }
        for (auto& j : janelas) if (j->ins == i) { j->toFront (true); return; }
        if (painel && painel->sel == i) { if (painel->ed) return; }
        fecharEspelho (i.get()); auto j = std::make_unique<JanelaPlugin> (m, i, t, c); auto* b = j.get();
        b->fechou = [this, b] { J::MessageManager::callAsync ([this, b] { fecharSe ([b] (auto& x) { return x.get() == b; }); }); }; janelas.push_back (std::move (j));
    }
    void buscarPlugin (FaixaPtr f)
    {
        if (m.lista.getNumTypes() == 0) { avisar (U ("Clique em \"Buscar plugins\" primeiro."), 4000); return; }
        jBusca.deleteAndZero(); J::Component::SafePointer<Tela> s (this);
        jBusca = new JanelaSolta (U ("Escolher plugin para: ") + U (rotulo (*f).c_str()), new BuscaPlugins (m, [s, f] (J::PluginDescription d)
        {
            if (! s || s->m.motor.achar (f->id) != f) return; if ((int) f->inserts.size() >= kInserts) { s->avisar (U ("Este canal já tem 8 plugins."), 4000); return; }
            J::String e; s->m.fez ("abrir " + d.name); auto i = s->m.inserir (*f, d, nullptr, e); if (! i) { s->avisar (U ("Não abriu ") + d.name + ": " + e, 6000); return; }
            s->ultimos[f->id] = i; s->textos(); if (s->painel && s->painel->f == f) s->painel->escolher (i); else s->alternarPlugin (f, i); if (s->jBusca) s->jBusca->closeButtonPressed();
        }), true);
    }
    J::Image logo { J::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize) };
    void refazerCanal (int id) { jTeste.deleteAndZero(); const bool ab = canal >= 0; painel.reset(); cartoes.clear(); botoes.clear(); if (ab) canal = id; refazer(); textos(); }
    void moverCanal (int a, int b) { if (a == b || ! m.motor.achar (a) || ! m.motor.achar (b)) return; if (jBusca) jBusca.deleteAndZero(); const auto n = U (rotulo (*m.motor.achar (a)).c_str()); const bool vazio = Mesa::livre (*m.motor.achar (b)); if (! m.moverCanal (a, b)) return; refazerCanal (b); avisar (vazio ? n + U (" agora é o canal ") + J::String (b) + ". O " + J::String (a) + U (" ficou livre.") : U ("Os canais ") + J::String (a) + " e " + J::String (b) + " trocaram de lugar.", 5000); }
    void copiarCanal (int a, int b)
    {
        if (a == b || ! m.motor.achar (a) || ! m.motor.achar (b)) return;
        if (jBusca) jBusca.deleteAndZero(); for (auto& i : m.motor.achar (b)->inserts) fecharJanela (i.get()); const auto f = m.copiarCanal (a, b); refazerCanal (b); const bool sem = m.motor.achar (b)->entradaL < 0;
        avisar (f.size() ? U ("Canal copiado, mas não abriu: ") + f.joinIntoString (", ") + "." : U ("Copiado para o canal ") + J::String (b) + (sem ? U (". Está mutado: escolha a entrada e abra o MUTE.") : U (". Está mutado: confira a entrada e abra o MUTE.")), 7000);
    }
    void escolherDestino (int a, bool copiar)
    {
        std::vector<EscolherCanal::Item> v; for (auto& f : m.motor.faixas) if (f->tipo == Tipo::canal && f->id != a) v.push_back ({ f->id, U (f->nome.c_str()), m.cor (f->id), Mesa::livre (*f) }); std::sort (v.begin(), v.end(), [] (auto& x, auto& y) { return x.id < y.id; });
        J::Component::SafePointer<Tela> s (this); jDest.deleteAndZero(); jDest = new JanelaSolta ((copiar ? "Copiar " : "Mover ") + U (rotulo (*m.motor.achar (a)).c_str()), new EscolherCanal (std::move (v), copiar, a, [s, a, copiar] (int b) { if (! s) return; s->jDest.deleteAndZero(); if (! s->m.motor.achar (a) || ! s->m.motor.achar (b)) return; if (copiar) s->copiarCanal (a, b); else s->moverCanal (a, b); }), false);
    }
    void excluirFaixa (int id) { jTeste.deleteAndZero(); auto f = m.motor.achar (id); if (! f) return; for (auto& i : f->inserts) fecharJanela (i.get()); if (jBusca) jBusca.deleteAndZero(); painel.reset(); cartoes.clear(); botoes.clear(); m.excluir (id); refazer(); }
    void tirarDaPagina (int id) { auto* l = m.listaDa (m.pagina); if (! l || ! m.podeTirar (id, m.pagina)) return; auto& v = *l; v.erase (std::remove (v.begin(), v.end(), id), v.end()); m.sujo = true; refazerDepois(); }
    void fecharJanela (const Insert* i) { fecharEspelho (i); if (escondida && escondida->ins.get() == i) escondida.reset(); if (painel && painel->sel.get() == i) painel->largar(); fecharSe ([i] (auto& x) { return x->ins.get() == i; }); }
    void paint (J::Graphics& g) override
    {
        g.setGradientFill (J::ColourGradient::vertical (Cor::fundo.brighter (Cor::escuro ? .04f : 0.f), 56, Cor::fundo.darker (Cor::escuro ? .35f : .04f), (float) getHeight())); g.fillAll();
        g.setGradientFill (J::ColourGradient::vertical (Cor::cartao.brighter (.07f), 0, Cor::cartao.darker (.15f), 56)); g.fillRect (0, 0, getWidth(), 56); g.setColour (J::Colours::black.withAlpha (Cor::escuro ? .7f : .12f)); g.fillRect (0, 56, getWidth(), 1);
        g.setImageResamplingQuality (J::Graphics::highResamplingQuality); g.drawImage (logo, J::Rectangle<float> (5, 9, 38, 38));
        g.setColour (Cor::texto); g.setFont (J::FontOptions (16.f, J::Font::bold)); g.drawText ("RACK LIVE", 46, 10, 96, 20, J::Justification::centredLeft); g.setColour (Cor::fraco); g.setFont (J::FontOptions (10.f)); g.drawText (J::String ("v") + VERSAO_APP, 46, 29, 90, 14, J::Justification::centredLeft);
        const char* n[] { "PLACA", "TAXA", "BUFFER", "LATÊNCIA TOTAL", "CPU", "FALHAS" };
        if (modo == 4 && canal < 0) { auto q = areaAjustes; g.setColour (Cor::texto); g.setFont (J::FontOptions (20.f, J::Font::bold)); g.drawText ("Ajustes", q.removeFromTop (56).withHeight (36), J::Justification::centredLeft); const char* d[] { "Confere placa, entradas, mutes, MASTER, bateria e disco antes de começar.", "Interface de áudio, taxa e buffer. Buffer menor = menos latência.", "Procura os plugins AU e VST3 instalados neste Mac.", "Quantos núcleos do processador dividem os plugins. Troque só com o P.A. mudo.", "Controle a mesa pela rede, com senha. O som continua todo neste Mac.", "Faders, mutes, atalhos e cenas por um controlador ou pela mesa digital.", "Grava as entradas em arquivos separados e toca de volta para passar o som sem a banda.", "Mede cada plugin e a mesa toda neste Mac. O P.A. fica mudo durante o teste.", "Ruído rosa, ruído branco e seno direto no MASTER, para conferir as caixas e as saídas.", "Claro, escuro ou a cor de fundo que você quiser.", "Baixa e instala versões novas. Nada é instalado sem você mandar." }; g.setColour (Cor::fraco); g.setFont (J::FontOptions (14.f)); for (auto* x : d) g.drawText (U (x), q.removeFromTop (54).withTrimmedLeft (210), J::Justification::centredLeft); }
        for (int i = 0; i < 6; ++i)
        {
            auto q = visor[i].toFloat(); if (q.getWidth() < 20) continue; g.setColour (Cor::escuro ? J::Colour (0xff080b0f) : J::Colour (0xff1d242d)); g.fillRoundedRectangle (q, 4); g.setColour (J::Colours::white.withAlpha (.08f)); g.drawRoundedRectangle (q.reduced (.5f), 4, 1);
            g.setColour (J::Colour (0xff7d8a99)); g.setFont (J::FontOptions (9.f)); g.drawText (U (n[i]), q.withHeight (15).translated (0, 2), J::Justification::centred); g.setColour (corVisor[i]); g.setFont (J::FontOptions (14.f, J::Font::bold));
            if (i != 4) { g.drawFittedText (txtVisor[i], q.withTrimmedTop (15).toNearestInt().reduced (5, 0), J::Justification::centred, 1, .7f); continue; }
            auto b = q.withTrimmedTop (16).reduced (8, 0); g.drawText (txtVisor[4], b.removeFromRight (38), J::Justification::centredRight, false); b = b.withSizeKeepingCentre (b.getWidth(), 11); g.setColour (J::Colour (0xff1c232c)); g.fillRoundedRectangle (b, 3);
            { J::Graphics::ScopedSaveState st (g); J::Path cl; cl.addRoundedRectangle (b.withWidth (std::max (3.f, b.getWidth() * J::jlimit (0.f, 1.f, cpuVis / 100.f))), 3); g.reduceClipRegion (cl); J::ColourGradient gr (J::Colour (0xff2fc08f), b.getX(), 0, J::Colour (0xffe0483f), b.getRight(), 0, false); gr.addColour (.55, J::Colour (0xff5ff0b8)); gr.addColour (.70, J::Colour (0xffffc857)); g.setGradientFill (gr); g.fillRect (b); }
            g.setColour (J::Colours::white.withAlpha (.8f)); g.fillRect (b.getX() + b.getWidth() * J::jlimit (0.f, 1.f, cpuPico / 100.f) - 1, b.getY(), 1.6f, b.getHeight());      // maior uso recente
        }
    }
    void mouseUp (const J::MouseEvent& e) override { if (e.eventComponent == &aviso) { aviso.setVisible (false); resized(); } else if (visor[3].contains (e.getPosition())) verLatencia(); else if (visor[5].contains (e.getPosition())) verFalhas(); else if (visor[0].contains (e.getPosition()) || visor[1].contains (e.getPosition()) || visor[2].contains (e.getPosition())) placa(); }
    void verLatencia() { if (jLat) { jLat->toFront (true); return; } J::Component::SafePointer<Tela> s (this); jLat = new JanelaSolta (U ("De onde vem a latência"), new PainelLatencia (m, [s] (int id) { if (s) s->abrirCanal (id); }), true); }
    void resized() override
    {
        auto r = getLocalBounds(); auto t = r.removeFromTop (56).reduced (8, 12); t.removeFromLeft (128); { auto v = t.withY (6).withHeight (44); const int l[] { 0, 62, 54, 92, 128, 52 }; for (int i = 5; i > 0; --i) { visor[i] = v.removeFromRight (l[i]); v.removeFromRight (4); } const int sobra = std::max (0, v.getWidth() - 318 - 122), nomeP = std::max (0, std::min (std::clamp (sobra - 442, 100, 200), sobra - 300)); visor[0] = v.removeFromRight (nomeP); t.setRight (v.getRight()); auto q = v.withTrimmedLeft (318).withWidth (std::min (442, sobra - nomeP)); { auto z = v.withX (q.getRight() + 6).withWidth (104); bRec.setBounds (z.removeFromLeft (50)); z.removeFromLeft (4); bToca.setBounds (z.removeFromLeft (50)); } bSolo.setBounds (q.removeFromRight (56).withTrimmedTop (13)); q.removeFromRight (6); mudos.setBounds (q); }
        for (auto [b, w] : { std::pair<J::Component*, int> { &bAbrir, 74 }, { &bSalvar, 66 }, { &bAuto, 82 }, { &bDes, 30 }, { &bRef, 30 } }) { b->setBounds (t.removeFromLeft (w)); t.removeFromLeft (6); }
        if (aviso.isVisible()) aviso.setBounds (r.removeFromTop (30)); r.reduce (8, 8); lado.setBounds (r.removeFromLeft (124)); r.removeFromLeft (8);
        auto b = r.removeFromBottom (48); bMais.setBounds (b.removeFromRight (40).reduced (1, 1)); b.removeFromRight (4); bFad.setBounds (b.removeFromRight (150).reduced (0, 1)); b.removeFromRight (8); const int q = std::max (1, botoes.size()); const float w = (float) (b.getWidth() - 14) / (float) q;
        for (int i = 0; i < botoes.size(); ++i) { const int x = b.getX() + (int) ((float) i * w) + (botoes[i]->minha ? 14 : 0); botoes[i]->setBounds (x, b.getY(), (int) w - 3, b.getHeight()); }
        r.removeFromBottom (8); const int larg = std::max (68, (r.getWidth() - 8) / 17 - 5);
        if (mestre) { mestre->setVisible (canal != 0); if (canal != 0) { mestre->setBounds (r.removeFromRight (larg + 6)); r.removeFromRight (8); } } vista.setBounds (r); if (painel) painel->setBounds (r); if (folha) folha->setBounds (r); areaAjustes = r; textosAjustes(); if (modo == 4) { auto q = r.withTrimmedTop (56); for (auto* x : { &bConf, &bPlaca, &bPlug, &bNuc, &bIpad, &bMidi, &bGrav, &bTeste, &bSinal, &bTema, &bAtual }) { x->setBounds (q.removeFromTop (54).reduced (0, 7).withWidth (190)); } }
        const int n = (int) cartoes.size() + (mais.isVisible() ? 1 : 0), tot = n * (larg + 5), h = r.getHeight() - (tot - 5 > r.getWidth() ? 14 : 0); passoX = larg + 5; int x = 0; for (auto& c : cartoes) { c->setBounds (x, 0, larg, h); x += larg + 5; } if (mais.isVisible()) mais.setBounds (x, 0, larg, h);
        pista.setSize (std::max (tot - 5, 1), h);
    }
    void mostrarCpu (float a, float b) { cpuVis = a; cpuPico = b; const char* n[] { "WING-USB", "48 kHz", "64", "6.4 ms", "", "0" }; for (int i = 0; i < 6; ++i) { txtVisor[i] = i == 4 ? J::String (J::roundToInt (a)) + "%" : J::String (n[i]); corVisor[i] = J::Colour (0xff5ff0b8); } }      // so para os testes
private:
    void limparCartoes() { jTeste.deleteAndZero(); arrP = {}; alvoP.setVisible (false); jAtalho.deleteAndZero(); folha.reset(); arr.id = -1; fantasma.setVisible (false); painel.reset(); canal = -1; cartoes.clear(); mestre.reset(); botoes.clear(); }
    template <class F> void fecharSe (F q) { janelas.erase (std::remove_if (janelas.begin(), janelas.end(), q), janelas.end()); }
    void nova() { espelho.reset(); escondida.reset(); janelas.clear(); if (! m.salvar (true)) { avisar (U ("Não consegui salvar a sessão atual, então não criei outra.")); return; } limparCartoes(); m.arqCenas().copyFileTo (m.arqCenas().withFileExtension ("anterior.xml")); m.consoleNovo(); m.salvarCenas(); m.salvar (true); refazer(); }
    void abas()
    {
        botoes.clear(); const char* n[] { "1-16", "17-32", "33-48", "49-64", "FX", "Grupos", "Matrizes", "DCA" };
        auto cria = [&] (int p, const J::String& nome, bool minha) { auto* a = botoes.add (new Aba (m)); a->nome = nome; a->pag = p; a->fs = daPagina (p); a->sel = p == m.pagina; a->minha = minha; a->clique = [this, p] { irPara (p); }; a->menu = [this, p, minha] { if (minha) menuPagina (p - kFixas); else menuFixa (p); }; addAndMakeVisible (a); };
        for (int i = 0; i < kFixas; ++i) cria (i, n[i], false);
        for (int i = 0; i < (int) m.paginas.size(); ++i) cria (kFixas + i, m.paginas[(size_t) i].nome, true);
        resized();
    }
    void menuFixa (int p)
    {
        auto [a, b] = Mesa::limites (p); J::PopupMenu q, ex; q.addItem (U ("Adicionar todos que faltam"), m.livre (p) != 0, false, [this, a = a, b = b] { m.motor.segurar (true); for (int i = a; i <= b; ++i) m.criar (i); m.motor.segurar (false); refazerDepois(); });
        ex.addItem (U ("Confirmar: excluir, com os plugins deles"), [this, p] { m.motor.segurar (true); for (auto& fx : daPagina (p)) if (const int i = fx->id; p < 4 ? i <= 64 : Mesa::casa (i) == p) { for (auto& x : m.motor.achar (i)->inserts) fecharJanela (x.get()); if (jBusca) jBusca.deleteAndZero(); m.excluir (i); } m.motor.segurar (false); refazer(); }); q.addSubMenu (U ("Excluir todos desta página"), ex, ! daPagina (p).empty()); q.showMenuAsync (J::PopupMenu::Options());
    }
    void menuNucleos()
    {
        J::PopupMenu p; J::Component::SafePointer<Tela> s (this); const int a = Equipe::automatico(); auto por = [s] (int n) { return [s, n] { if (s) { s->m.porNucleos (n); s->textosAjustes(); } }; }; p.addSectionHeader (U ("Núcleos para os plugins")); p.addItem (U ("Automático (") + J::String (a + 1) + ")", true, m.nucleos < 0, por (-1));
        for (int n = 0; n < std::min (kAjudantes + 1, J::SystemStats::getNumPhysicalCpus()); ++n) p.addItem (n == 0 ? U ("1 (como era antes)") : J::String (n + 1), true, m.nucleos == n, por (n)); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (bNuc));
    }
    void textosAjustes() { bNuc.setButtonText (U ("Núcleos: ") + (m.nucleos < 0 ? U ("automático (") + J::String (Equipe::automatico() + 1) + ")" : J::String (m.nucleos + 1))); bMidi.setButtonText (m.superficie.ligada ? "MIDI: faders" : m.midi.ligado ? "MIDI: ligado" : "MIDI"); }
    void verSuperficie(); void ligarSuperficie()
    {
        m.prepararFaders(); auto& q = m.superficie; q.lista = [this] (int f) { std::vector<int> v; for (auto& x : daPagina (f == Superficie::tela ? m.pagina : f)) v.push_back (x->id); return v; }; q.achar = [this] (int i) { return m.motor.achar (i); }; q.nomeDe = [] (const Faixa& f) { return U (rotulo (f).c_str()); }; q.aoMexer = [this] (int i) { m.sujo = true; mostrarValores (i); if (auto* c = faixaNaTela (i)) c->textos(); if (i == 0 && mestre) mestre->textos(); }; q.aoSolo = [this] (const FaixaPtr& f) { solar (f, false); }; q.aoSelecionar = [this] (int i) { auto f = m.motor.achar (i); if (f && f->tipo != Tipo::dca) { if (canal == i) fecharCanal(); else abrirCanal (i); } }; q.aoAtalho = [this] (int i) { if (m.atalhos[(size_t) i].tipo != Atalho::nada) executar (i); }; q.qualAberta = [this] { return canal; };
    }
    void menuMidi()
    {
        J::PopupMenu p, l; J::Component::SafePointer<Tela> s (this); p.addItem (U ("Faders da Wing ou de um controlador (modo DAW)…"), true, m.superficie.ligada, [s] { if (s) s->verSuperficie(); }); p.addSeparator(); p.addItem ("Usar controle MIDI", true, m.midi.ligado, [s] { if (s) { s->m.midi.por (! s->m.midi.ligado); s->m.sujo = true; s->textosAjustes(); } }); p.addItem (U ("Program Change carrega a cena de mesmo número"), m.midi.ligado, m.midi.cenaPorPrograma, [s] { if (s) { s->m.midi.cenaPorPrograma = ! s->m.midi.cenaPorPrograma; s->m.sujo = true; } });
        for (auto& q : m.midi.mapas) { J::String o; const char* an[] { "fader", "MUTE", "solo", "atalho", "pan" }; if (q.alvo == Midi::atalho) o = "Atalho " + J::String (q.id + 1); else if (auto f = m.motor.achar (q.id)) o = U (rotulo (*f).c_str()) + ", " + an[q.alvo]; l.addItem (Midi::texto (q.tipo, q.canal, q.num) + U ("  ›  ") + o, false, false, nullptr); } if (l.getNumItems()) p.addSubMenu ("Controles aprendidos", l); p.addItem ("Esquecer todos os controles", ! m.midi.mapas.empty(), false, [s] { if (s) { s->m.midi.mapas.clear(); s->m.sujo = true; } });
        p.addSeparator(); p.addItem (m.midi.ligado ? (m.midi.nomes().isEmpty() ? U ("Nenhum aparelho MIDI encontrado") : "Aparelhos: " + m.midi.nomes().joinIntoString (", ")) : U ("Para aprender: botão direito no nome da faixa, ou edite um atalho"), false, false, nullptr); if (m.midi.ultima.isNotEmpty()) p.addItem (U ("Última mensagem: ") + m.midi.ultima, false, false, nullptr); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (bMidi));
    }
public:
    void fecharConf() { jConf.deleteAndZero(); }
    void irPonto (int id) { if (id == Mesa::irPlaca) placa(); else if (id == Mesa::irFalhas) verFalhas(); else if (id == Mesa::irFaders) verSuperficie(); else if (id == Mesa::irEntradas) { abaRotas = 1; irVista (3); } else if (auto f = m.motor.achar (id); f && ! f->oculta) { if (f->tipo == Tipo::dca) { modo = 0; irPara (7); } else abrirCanal (id); } }
    void verFalhas() { if (jFal) jFal->toFront (true); else jFal = new JanelaSolta (U ("Falhas de áudio"), new PainelFalhas (m), false); }
    void abrirConf() { if (jConf) { jConf->toFront (true); return; } jConf = new JanelaSolta (U ("Conferir antes do culto"), new PainelConf (m, [this] (int id) { irPonto (id); }), true); }
    J::String porPronto (int id, const J::String& n)
    {
        auto f = m.motor.achar (id); if (! f || f->tipo == Tipo::dca) return {}; if (jBusca) jBusca.deleteAndZero(); for (auto& i : f->inserts) fecharJanela (i.get()); escondida.reset(); m.fez ("canal pronto " + n); const auto r = m.porPronto (id, n); refazerCanal (id);
        J::String s = ! r.ok ? U ("Não consegui ler o canal pronto ") + n + "." : r.falta.size() ? n + U (" aplicado, mas não abriu: ") + r.falta.joinIntoString (", ") + "." : n + " aplicado em " + U (rotulo (*f).c_str()) + "."; if (r.chaves.size()) s << U (" Refaça o side chain: ") << r.chaves.joinIntoString (", ") << "."; avisar (s, 9000); return s;
    }
    J::String salvarPronto (int id, const J::String& n) { auto f = m.motor.achar (id); if (! f) return {}; const auto s = m.salvarPronto (*f, n) ? U ("Canal pronto salvo: ") + n : U ("NÃO consegui salvar o canal pronto."); avisar (s, 5000); return s; }
    void menuPronto (J::PopupMenu& p, const FaixaPtr& f)
    {
        J::PopupMenu q, por, ap; J::Component::SafePointer<Tela> s (this); const int id = f->id; auto dep = [s] (std::function<void (Tela&)> fn) { return [s, fn] { J::MessageManager::callAsync ([s, fn] { if (s) fn (*s); }); }; }; m.lerProntos();
        q.addItem ("Salvar este canal como...", dep ([id] (Tela& t) { auto x = t.m.motor.achar (id); if (! x) return; J::Component::SafePointer<Tela> s2 (&t); pedirTexto ("Nome do canal pronto", U (rotulo (*x).c_str()), [s2, id] (J::String n) { if (! s2 || n.isEmpty()) return; if (! Mesa::arqPronto (n).existsAsFile()) { s2->salvarPronto (id, n); return; } J::PopupMenu c; c.addSectionHeader (U ("Já existe um canal pronto com esse nome")); c.addItem ("Trocar por este", [s2, id, n] { if (s2) s2->salvarPronto (id, n); }); c.addItem ("Cancelar", [] {}); c.showMenuAsync (J::PopupMenu::Options()); }); }));
        if (m.prontos.size()) { q.addSectionHeader (U ("Usar aqui: troca os plugins, o trim e a cor deste canal")); for (auto& n : m.prontos) { q.addItem (n, dep ([id, n] (Tela& t) { t.porPronto (id, n); })); ap.addItem (n, dep ([n] (Tela& t) { t.avisar (t.m.apagarPronto (n) ? n + U (" foi para o Lixo.") : U ("Não consegui apagar."), 4000); })); } q.addSeparator(); q.addSubMenu ("Apagar", ap); }
        q.addItem ("Abrir a pasta", [] { Mesa::pastaProntos().createDirectory(); Mesa::pastaProntos().revealToUser(); }); p.addSubMenu ("Canal pronto", q);
    }
    void abrirTeste() { if (jTeste) { jTeste->toFront (true); return; } jTeste = new JanelaSolta (U ("Testar esta sessão"), new PainelTeste (m), true); }
    void mostrarQueda()                               // janela solta: a mesa continua livre para mexer
    {
        if (m.avisoQueda.isEmpty()) return; jQueda.deleteAndZero(); J::Component::SafePointer<Tela> s (this); auto c = m.culpado; const bool pode = c && plug (c)->inst && c->ativo; auto fecha = [s] { J::MessageManager::callAsync ([s] { if (s) s->jQueda.deleteAndZero(); }); };
        jQueda = new JanelaSolta ("O programa fechou sozinho", new PainelQueda (m, pode, fecha, [s, c, fecha] { if (s) { c->ativo = false; s->m.motor.publicar(); s->m.sujo = true; s->textos(); s->avisar (plug (c)->desc.name + U (" ficou inativo. Para voltar: botão direito nele > Ativar de novo."), 6000); } fecha(); }), false);
    }
    void abrirGravador() { if (jGrav) { jGrav->toFront (true); return; } jGrav = new JanelaSolta ("Gravar e tocar", new PainelGravador (m, [this] (bool q) { tocarFita (q); }), false); }
public:
    J::String gravarFita() { const auto e = m.gravador.gravando() ? J::String() : m.placaAtual().isEmpty() || ! m.placaCerta() ? U ("Ligue a placa de som primeiro.") : m.gravar (m.gravPA); avisar (e.isEmpty() ? U ("Gravando ") + J::String (m.gravador.pistas()) + U (" pistas. Pode seguir trabalhando.") : e, 5000); verFita(); return e; }
    void pararFita() { if (! m.gravador.gravando()) return; const auto n = m.gravador.pastaAtual().getFileName(); m.pararGravacao(); avisar (U ("Gravação pronta: ") + n + ".", 6000); verFita(); }
    void apertarRec()                                  // parar pede confirmacao: um clique errado nao corta o culto
    {
        if (! m.gravador.gravando()) { gravarFita(); return; } J::PopupMenu p; J::Component::SafePointer<Tela> s (this); p.addSectionHeader (U ("Gravando há ") + horaDe (m.gravador.segundos())); p.addItem (U ("Parar a gravação"), [s] { if (s) s->pararFita(); }); p.addItem ("Continuar gravando", [] {}); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (bRec));
    }
    J::String tocarJa() { const auto e = m.tocarGravacao(); avisar (e.isEmpty() ? U ("Tocando ") + m.gravAtual.getFileName() + U (". Os microfones estão fora da mesa até parar.") : e, 6000); verFita(); return e; }
    void tocarFita (bool q)
    {
        if (! q) { m.pararToque(); avisar (U ("Parei. Os microfones voltaram."), 4000); verFita(); return; } if (m.gravador.gravando() || ! m.micsComSom()) { tocarJa(); return; }
        J::PopupMenu p; J::Component::SafePointer<Tela> s (this); p.addSectionHeader (U ("Há som nos microfones agora")); p.addItem (U ("Tocar assim mesmo: os microfones saem do P.A."), [s] { if (s) s->tocarJa(); }); p.addItem ("Cancelar", [] {}); p.showMenuAsync (J::PopupMenu::Options());
    }
public:
    void abriuTudo() { pastaDados().getChildFile ("abrindo").deleteFile(); if (! m.modoSeguro) pastaDados().getChildFile ("abriu-ok").create(); }      // modo seguro nao conta: o atualizador devolve a versao anterior
    J::String porDobro (std::shared_ptr<Insert> i, bool q)
    {
        const auto n = plug (i)->desc.name; auto diz = [this] (const J::String& x) { avisar (x, 8000); return x; }; if (! q) { m.porDobro (i, false); textos(); return diz (n + U (": voltou ao normal.")); } const int a = plug (i)->latencia(), d = m.latenciaEmDobro (i); if (d < 0) { return diz (m.motor.taxa() >= 50000 ? U ("A placa já está em taxa alta. Esta opção é para 44,1 e 48 kHz.") : n + U (" não abriu uma cópia para medir.")); }
        if (d >= a) { return diz (n + U (" não ganha nada: o atraso dele é o mesmo gastando mais processador. Deixei como estava.")); } m.porDobro (i, true); textos(); return diz (n + ": de " + txtMs (m.ms (a)) + " para " + txtMs (m.ms (plug (i)->latencia())) + U (", gastando mais processador."));
    }
    void verFita() { auto& g = m.gravador; bRec.por (g.gravando(), horaDe (g.segundos())); bToca.por (g.tocando(), horaDe (g.posicao())); }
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
        for (auto& f : m.todas()) if (f != m.motor.master && ! f->oculta)
        { auto& ids = m.paginas[(size_t) i].ids; v.push_back ({ U (rotulo (*f).c_str()), m.cor (f->id), std::find (ids.begin(), ids.end(), f->id) != ids.end(), [s, i, id = f->id] (bool on) { if (! s || i >= (int) s->m.paginas.size()) return; auto& x = s->m.paginas[(size_t) i].ids; if (on) x.push_back (id); else x.erase (std::remove (x.begin(), x.end(), id), x.end()); s->m.sujo = true; s->refazerDepois(); } }); }
        balao (std::make_unique<Marcas> (std::move (v), 8), localAreaToGlobal (J::Rectangle<int> (getWidth() / 2, getHeight() - 56, 4, 4)));
    }
    void carregar (const J::File& a)
    {
        if (! Mesa::valida (a)) { avisar (U ("Esse arquivo não é uma sessão desta versão do Rack Live. Nada foi mudado."), 5000); return; }
        espelho.reset(); escondida.reset(); janelas.clear(); m.salvar (true); limparCartoes(); auto faltam = m.abrir (a, a.isAChildOf (pastaDados())); m.salvarCenas(); m.sujo = true; refazer();
        if (faltam.size()) avisar (U ("Não carregou: ") + faltam.joinIntoString (", "));
    }
    void escolher (bool salvar)
    {
        sel = std::make_unique<J::FileChooser> (salvar ? U ("Salvar cópia da sessão") : U ("Abrir sessão"), J::File::getSpecialLocation (J::File::userDocumentsDirectory).getChildFile (U ("Sessão.racklive")), "*.racklive;*.mesapa;*.xml");
        const int fl = salvar ? (J::FileBrowserComponent::saveMode | J::FileBrowserComponent::canSelectFiles | J::FileBrowserComponent::warnAboutOverwriting) : (J::FileBrowserComponent::openMode | J::FileBrowserComponent::canSelectFiles);
        sel->launchAsync (fl, [this, salvar] (const J::FileChooser& c)
        {
            auto a = c.getResult(); if (a == J::File()) return;
            if (salvar) { const bool ok = m.salvar (true) && gravarSeguro (*m.paraXml (true), a.withFileExtension ("racklive")); avisar (ok ? U ("Cópia salva.") : U ("NÃO consegui salvar a cópia."), 3000); return; }
            carregar (a);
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
        const int fs = atual.fase; if (fs == Atualizador::baixando) bAtual.setButtonText ("Baixando " + J::String (J::roundToInt (atual.quanto * 100)) + "%"); if (fs == faseVista) return; faseVista = fs; lado.ponto = fs == Atualizador::disponivel || fs == Atualizador::pronto; lado.repaint();
        const bool novidade = fs == Atualizador::disponivel || fs == Atualizador::pronto; bAtual.setColour (J::TextButton::buttonColourId, novidade ? Cor::verde : Cor::campo); bAtual.setColour (J::TextButton::textColourOffId, novidade ? J::Colours::white : Cor::texto);
        if (fs != Atualizador::baixando) bAtual.setButtonText (fs == Atualizador::disponivel ? U ("Nova versão") : fs == Atualizador::pronto ? U ("Instalar") : fs == Atualizador::procurando ? U ("Procurando…") : U ("Atualizar"));
        if (fs == Atualizador::emDia && atual.manual) avisar (U ("Você já está na versão mais nova (") + VERSAO_APP + ").", 4000);
        if (fs == Atualizador::pronto) avisar (U ("Versão ") + atual.versao() + U (" baixada e conferida. Instale quando o P.A. puder ficar mudo."), 8000);
        if (fs == Atualizador::erro && atual.manual) avisar (atual.motivo(), 8000);
    }
    void placa()
    {
        struct Caixa : J::Component, J::Timer
        {
            Mesa& m; J::AudioDeviceSelectorComponent s; Caixa (Mesa& x) : m (x), s (x.placa, 0, 256, 0, 256, false, false, false, false) { m.ajustePlaca (true); addAndMakeVisible (s); addChildComponent (usa); usa.setColour (J::TextButton::buttonColourId, Cor::destaque); usa.setColour (J::TextButton::textColourOffId, J::Colours::white); usa.onClick = [this] { m.aceitarPlaca(); timerCallback(); }; setSize (560, 670); timerCallback(); startTimerHz (4); }
            ~Caixa() override { m.ajustePlaca (false); } void resized() override { auto r = getLocalBounds().reduced (10); auto a = r.removeFromTop (60); usa.setBounds (a.removeFromRight (150).withSizeKeepingCentre (150, 34)); s.setBounds (r); }
            J::TextButton usa { "Usar esta placa" }; J::String a, b; J::Colour cor;
            void timerCallback() override
            {
                auto* d = m.placa.getCurrentAudioDevice(); const auto q = m.placa.getAudioDeviceSetup(); const bool corta = d && ! m.placaCerta(); usa.setVisible (corta); J::String x, y; J::Colour c = Cor::ambar;
                if (! d) { x = U ("Nenhuma placa aberta"); y = U ("Escolha a saída (Output) e a entrada (Input) aqui embaixo."); } else if (corta) { x = U ("Som cortado por segurança"); y = U ("A placa de sempre (") + m.placaDeSempre() + U (") não está aberta. Agora está: ") + d->getName() + "."; c = Cor::verm; }
                else if (! m.temSom) { x = m.testando ? U ("O teste da sessão está rodando") : U ("Esperando a placa responder…"); y = d->getName(); } else { x = U ("Som passando"); y = U ("Entrada: ") + (q.inputDeviceName.isEmpty() ? U ("nenhuma") : q.inputDeviceName) + U ("   •   Saída: ") + (q.outputDeviceName.isEmpty() ? U ("nenhuma") : q.outputDeviceName); c = Cor::verde; }
                if (x != a || y != b) { a = x; b = y; cor = c; repaint(); }
            }
            void paint (J::Graphics& g) override { auto r = getLocalBounds().reduced (10).removeFromTop (54); g.setColour (Cor::cartao); g.fillRoundedRectangle (r.toFloat(), 5); g.setColour (cor); g.fillRoundedRectangle (r.removeFromLeft (5).toFloat(), 2.5f); r = r.withTrimmedLeft (10).withTrimmedRight (usa.isVisible() ? 160 : 8); g.setColour (Cor::texto); g.setFont (J::FontOptions (15.5f, J::Font::bold)); g.drawText (a, r.removeFromTop (26), J::Justification::bottomLeft, true); g.setColour (Cor::fraco); g.setFont (J::FontOptions (12.5f)); g.drawFittedText (b, r, J::Justification::centredLeft, 2, .8f); }
        };
        if (jPlaca) { jPlaca->toFront (true); return; } jPlaca = new JanelaSolta (U ("Placa de som"), new Caixa (m), false);
    }
    void timerCallback() override
    {
        m.verSom(); passoArrasto(); m.lerNiveis(); m.superficie.passo (J::Time::getMillisecondCounter()); if (aposNiveis) aposNiveis(); { const auto t = J::Time::getMillisecondCounter(); m.passoTom (t); if (conta % 2 == 0) m.passoElos (t); }
        if (! m.tomNaoFoi.empty()) { J::StringArray q; for (auto& f : m.todas()) for (auto& i : f->inserts) if (std::find (m.tomNaoFoi.begin(), m.tomNaoFoi.end(), i) != m.tomNaoFoi.end()) q.addIfNotAlreadyThere (U (rotulo (*f).c_str())); m.tomNaoFoi.clear(); if (q.size()) avisar (U ("O tom NÃO mudou em: ") + q.joinIntoString (", ") + ".", 6000); }
        if (conta % 2 == 0) m.analise.passo (m.motor.olho, m.motor.taxa());
        for (auto& c : cartoes) c->medir(); if (mestre) mestre->medir(); if (painel) painel->medir(); if (auto* q = dynamic_cast<FolhaViva*> (folha.get())) q->medir(); medirRoteiro(); lado.medir(); mudos.medir(); if (conta % 10 == 0) m.motor.refazerSolo(); verSolo();
        if (conta % 3 == 0) for (auto* a : botoes) a->repaint();
        if (some && J::Time::getMillisecondCounter() > some) { some = 0; aviso.setVisible (false); resized(); }
        if (m.pend.size() && conta % 2 == 0)             // voltando de uma queda: o som ja passa, os plugins entram um por um
        {
            const auto quem = m.nomeDoPlugin (m.pend.front().uid); const bool mais = m.abrirMais(); textos(); avisar (mais ? U ("O programa caiu e voltou. O som já está passando, mais baixo; abrindo os plugins: ") + J::String (m.pendTotal - (int) m.pend.size()) + " de " + J::String (m.pendTotal) + "   (" + quem + ")" : m.naoVoltou.isEmpty() ? U ("Todos os plugins voltaram.") : U ("Não voltou: ") + m.naoVoltou.joinIntoString (", ") + U (". O som passa direto e os ajustes estão guardados."), mais ? 0 : 8000); if (! mais) abriuTudo();
        }
        if (++conta % 10) return;
        m.passoToque(); verFita(); if (m.msgGrav.isNotEmpty()) { avisar (m.msgGrav, 15000); m.msgGrav.clear(); }
        verEnvio(); if (m.naoGravou && ! avisouDisco) { avisouDisco = true; avisar (U ("NÃO estou conseguindo gravar a sessão no disco. Confira o espaço livre.")); } else if (! m.naoGravou) avisouDisco = false; if (! m.midi.aprender && aprendia) { aprendia = false; m.sujo = true; avisar (U ("Aprendido: ") + m.midi.ultima + ".", 4000); } else if (m.midi.aprender) aprendia = true; if (m.gravador.gravando() != gravava) { gravava = ! gravava; bGrav.setColour (J::TextButton::buttonColourId, gravava ? Cor::verm : Cor::campo); }
        verAtualizacao(); if (conta == 150 && isShowing()) atual.procurar (false);
        for (auto& f : m.todas()) for (auto& i : f->inserts) { if (! i->falhou) avisados.erase (i.get()); else if (avisados.insert (i.get()).second) { avisar (plug (i)->desc.name + U (" falhou em ") + U (rotulo (*f).c_str()) + U (" e foi isolado. O som continua sem ele.")); textos(); } }
        verCaca(); if (auto i = m.lado.i) { if (! i->falhou) avisados.erase (i.get()); else if (avisados.insert (i.get()).second) { avisar (plug (i)->desc.name + U (" falhou na saída à parte e foi isolado. O P.A. não foi afetado.")); textos(); } }
        if (varre) { bPlug.setButtonText ("Procurando..."); avisar (U ("Procurando plugins: ") + varre->ler()); if (varre->acabou) { varre.reset(); bPlug.setButtonText (U ("Buscar plugins")); avisar (J::String (m.lista.getNumTypes()) + U (" plugins prontos para usar."), 5000); } }
        auto p = m.placaAtual(); auto* d = m.placa.getCurrentAudioDevice();
        const bool ok = p.isNotEmpty() && d && m.temSom; const double cpu = m.placa.getCpuUsage() * 100; m.lerFalhas (m.falhasDeAudio(), J::Time::getMillisecondCounter()); const int fa = m.falhasNoMinuto();
        cpuPico = std::max ((float) cpu, cpuPico - .4f); const float antes = cpuVis; cpuVis += ((float) cpu - cpuVis) * .5f; if (! ok) cpuVis = cpuPico = 0;
        const auto tr = U ("—"); const J::String n[6] { ok ? p : U ("SEM ÁUDIO"), ok ? J::String (d->getCurrentSampleRate() / 1000, std::fmod (d->getCurrentSampleRate(), 1000.0) > 0 ? 1 : 0) + " kHz" : tr, ok ? J::String (d->getCurrentBufferSizeSamples()) : tr, ok ? J::String (m.latenciaMs(), 1) + (m.motor.latenciaMaisLento() > m.motor.latenciaPlugins() ? " (+" + J::String (m.ms (m.motor.latenciaMaisLento() - m.motor.latenciaPlugins()), 1) + ")" : J::String()) + " ms" : tr, ok ? J::String (J::roundToInt (cpuVis)) + "%" : tr, ok ? J::String (fa) + "/min" : tr };
        const J::Colour bom (0xff5ff0b8), at (0xffffc857), mau (0xffff6a5c), c[6] { ok ? bom : mau, bom, bom, bom, cpuVis > 80 ? mau : cpuVis > 60 ? at : bom, fa ? at : bom };
        for (int i = 0; i < 6; ++i) if (n[i] != txtVisor[i] || c[i] != corVisor[i] || (i == 4 && std::abs (antes - cpuVis) > .2f)) { txtVisor[i] = n[i]; corVisor[i] = c[i]; repaint (visor[i]); }
    }
    Mesa& m; J::TextButton bPlug { "Buscar plugins" }, bPlaca { "Placa de som" }, bSalvar { "Salvar" }, bAbrir { U ("Sessão") }, bAuto { "AutoTrim" }, bTema { "Tema" }, bAtual { "Atualizar" }, bIpad { "iPad e celular" }, bMais { "+" }, bDes { U ("↶") }, bRef { U ("↷") }, bFad { "Faders: volume" }, bNuc { U ("Núcleos") }, bMidi { "MIDI" }, bGrav { "Gravar e tocar" }, bTeste { U ("Testar esta sessão") }, bConf { U ("Conferir antes do culto") }; J::TextButton bSinal { "Teste de sinal" }; J::Component::SafePointer<JanelaSolta> jSup, jPdf, jSinal, jPA, jConf; int destinoFader = -1; J::Component::SafePointer<JanelaSolta> jGrav, jQueda, jTeste; BotaoSolo bSolo { "SOLO" }; BotaoFita bRec { true }, bToca { false }; Atualizador atual; int faseVista = 0;
    J::Component::SafePointer<JanelaSolta> jAuto, jPlaca, jBusca, jLat; BotaoMais mais; std::set<const Insert*> avisados; J::OwnedArray<Aba> botoes;
    J::Label aviso; J::Rectangle<int> visor[6]; J::String txtVisor[6]; J::Colour corVisor[6]; float cpuVis = 0, cpuPico = 0; J::Viewport vista; J::Component pista; std::vector<std::unique_ptr<FaixaUI>> cartoes; std::unique_ptr<FaixaUI> mestre; std::unique_ptr<PainelCanal> painel; int canal = -1; std::map<int, std::weak_ptr<Insert>> ultimos; BarraLado lado { m }; MudosDca mudos { m }; J::Component::SafePointer<JanelaSolta> jFal, jElo, jIpad, jDest; std::function<JanelaSolta*()> abrirIpad; std::unique_ptr<JanelaPlugin> escondida, espelho; std::function<void()> aposNiveis; int modo = 0, ultimoCanal = -1; std::unique_ptr<J::Component> folha; J::Rectangle<int> areaAjustes; std::function<void (Tecla)> capturando; J::Component::SafePointer<JanelaSolta> jAtalho;
    struct Arrasto { int id = -1, de = 0; J::Point<int> p; J::uint32 t = 0; int aba = -1; } arr; std::unique_ptr<FaixaUI> emMao; bool emMaoAqui = false; int passoX = 80;
    struct Fantasma : J::Component { J::Image im; J::Point<int> pega; Fantasma() { setInterceptsMouseClicks (false, false); } void paint (J::Graphics& g) override { g.setOpacity (.85f); g.drawImageAt (im, 0, 0); g.setOpacity (1.f); g.setColour (Cor::destaque); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), copia ? 4 : 6, 2); if (copia) { auto q = getLocalBounds().toFloat().removeFromRight (18).withSizeKeepingCentre (15, 15); g.setColour (Cor::verde); g.fillEllipse (q); g.setColour (J::Colours::white); g.setFont (J::FontOptions (15.f, J::Font::bold)); g.drawText ("+", q, J::Justification::centred); } } bool copia = false; } fantasma;
    struct ArrPlugin { std::shared_ptr<Insert> i; int de = 0; J::Point<int> p; bool copia = false; } arrP;
    struct AlvoP : J::Component { bool ruim = false, linhaSo = false; AlvoP() { setInterceptsMouseClicks (false, false); } void paint (J::Graphics& g) override { auto q = getLocalBounds().toFloat(); g.setColour (ruim ? Cor::verm : Cor::destaque); if (linhaSo) g.fillRoundedRectangle (q, 2); else { g.drawRoundedRectangle (q.reduced (1), 3, 2); g.setColour ((ruim ? Cor::verm : Cor::destaque).withAlpha (.25f)); g.fillRoundedRectangle (q, 3); } } } alvoP;
    struct Marca : J::Component { Marca() { setInterceptsMouseClicks (false, false); } void paint (J::Graphics& g) override { g.fillAll (Cor::destaque); } } marca;
    std::vector<std::unique_ptr<JanelaPlugin>> janelas; std::unique_ptr<Varredura> varre; std::unique_ptr<J::FileChooser> sel; J::uint32 some = 0; int conta = 0; bool avisouDisco = false, aprendia = false, gravava = false;
};

#include "PainelPatch.h"
#include "PainelRoteiro.h"
#include "PainelSuperficie.h"
inline std::unique_ptr<J::Component> criarCenas (Mesa& m, Tela& t, int& aba, std::function<std::unique_ptr<J::Component>()> cenas) { J::Component::SafePointer<Tela> s (&t); return std::make_unique<PainelCenasRoteiro> (aba, aba ? std::make_unique<PainelRoteiro> (m, t) : cenas(), [s] { if (s) s->refazerDepois(); }); }
inline void Tela::verRoteiro() { if (auto* q = dynamic_cast<PainelCenasRoteiro*> (folha.get())) q->atualizar(); lado.repaint(); }
inline void Tela::importarPdf() { selPdf = std::make_unique<J::FileChooser> ("Roteiro do culto em PDF", J::File::getSpecialLocation (J::File::userHomeDirectory).getChildFile ("Downloads"), "*.pdf"); J::Component::SafePointer<Tela> s (this); selPdf->launchAsync (J::FileBrowserComponent::openMode | J::FileBrowserComponent::canSelectFiles, [s] (const J::FileChooser& c) { const auto f = c.getResult(); if (s && f.existsAsFile()) s->abrirPdf (f); }); }
inline void Tela::abrirPdf (const J::File& f) { const auto e = m.lerPdf (f, f.getFileName()); if (e.isNotEmpty()) { avisar (e, 7000); return; } J::Component::SafePointer<Tela> s (this); jPdf.deleteAndZero(); jPdf = new JanelaSolta ("Conferir o roteiro: " + f.getFileName(), new PainelImportar (m, [s] (std::set<int> q, bool tr) { J::MessageManager::callAsync ([s, q, tr] { if (s) { s->jPdf.deleteAndZero(); s->usarLido (q, tr); } }); }), true); }
inline void Tela::usarLido (const std::set<int>& q, bool tr) { const int n = m.usarLido (q, tr); textos(); verRoteiro(); const auto sm = m.semMicrofone(); avisar (J::String (n) + (n == 1 ? " momento importado." : " momentos importados.") + (sm.isEmpty() ? J::String() : U (" Diga o microfone de: ") + sm + U (", em Vozes do culto.")), sm.isEmpty() ? 4000 : 9000); }
inline void Tela::medirRoteiro() { if (auto* q = dynamic_cast<PainelCenasRoteiro*> (folha.get())) if (auto* z = dynamic_cast<PainelRoteiro*> (q->d.get())) z->medir(); }
inline void Tela::abrirSinal() { if (jSinal) { jSinal->toFront (true); return; } jSinal = new JanelaSolta ("Teste de sinal no MASTER", new PainelSinal (m), false); }
inline std::unique_ptr<J::Component> criarPatch (Mesa& m, Tela& t, int& aba, const std::vector<FaixaPtr>& fs) { return std::make_unique<PainelPatch> (m, t, aba, fs); }
inline PainelRotas* Tela::rotas() const { auto* q = dynamic_cast<PainelPatch*> (folha.get()); return q ? q->rot.get() : nullptr; }
inline FaixaUI::FaixaUI (Mesa& me, FaixaPtr x, Tela& t) : m (me), f (std::move (x)), tela (t), basico (*f)
{
    const bool d = e (Tipo::dca);
    for (auto* s : { &trim, &pan, &fader }) { if (s == &fader || ! d) addAndMakeVisible (s); s->setTextBoxStyle (J::Slider::NoTextBox, true, 0, 0); s->setSliderSnapsToMousePosition (false); s->setScrollWheelEnabled (false); }
    for (auto* s : { &trim, &pan }) { s->setSliderStyle (J::Slider::RotaryHorizontalVerticalDrag); s->setMouseDragSensitivity (180); s->setRotaryParameters (-2.35f, 2.35f, true); }
     trim.setRange (-24, 24, .1); trim.setValue (emDb (f->trim), J::dontSendNotification); trim.setDoubleClickReturnValue (true, 0); trim.onValueChange = [this] { f->trim = ganho (trim.getValue()); m.sujo = true; repaint(); };
    pan.setRange (-1, 1, .02); pan.setValue (f->pan, J::dontSendNotification); pan.setDoubleClickReturnValue (true, 0); pan.onValueChange = [this] { f->pan = (float) pan.getValue(); m.sujo = true; repaint(); };
    fader.setSliderStyle (J::Slider::LinearVertical);
    fader.setNormalisableRange ({ -90, 10, [] (double, double, double p) { return faderParaDb (p); }, [] (double, double, double v) { return dbParaFader (v); } });
    fader.setValue (emDb (f->fader), J::dontSendNotification); fader.setDoubleClickReturnValue (true, 0); fader.onValueChange = [this] { if (tela.envioPara() >= 0) { if (auto q = envioNoFader (fader.getValue() > -89.9)) q->nivel = ganho (fader.getValue()); } else f->fader = ganho (fader.getValue()); valor.setText (txtDb (fader.getValue()), J::dontSendNotification); m.sujo = true; };
    addAndMakeVisible (valor); valor.setJustificationType (J::Justification::centred); valor.setText (txtDb (fader.getValue()), J::dontSendNotification); valor.setFont (J::FontOptions (13.f)); valor.setEditable (false, true); valor.onTextChange = [this] { double v; if (lerDb (valor.getText(), v)) fader.setValue (J::jlimit (-90.0, 10.0, v)); valor.setText (txtDb (fader.getValue()), J::dontSendNotification); };
    addAndMakeVisible (mudo); mudo.setColour (J::TextButton::buttonOnColourId, J::Colour (0xffe5453c)); mudo.onClick = [this] { f->mudo = ! f->mudo; mudo.setToggleState (f->mudo, J::dontSendNotification); m.sujo = true; }; mudo.setToggleState (f->mudo, J::dontSendNotification);
    if (! e (Tipo::master) && ! e (Tipo::matriz)) { addAndMakeVisible (solo); solo.setTooltip (U ("Solo. Option: só este. Botão direito: onde o solo sai")); solo.onClick = [this] { tela.solar (f, J::ModifierKeys::currentModifiers.isAltDown()); }; solo.menu = [this] { tela.menuSolo(); }; solo.setToggleState (f->solo, J::dontSendNotification); }
    if (! d) { addAndMakeVisible (mE); addAndMakeVisible (mS); addAndMakeVisible (sai); if (! e (Tipo::matriz)) for (int i = 0; i < EnvioUI::kVis; ++i) { auto* v = envs.add (new EnvioUI (m, f, i)); addAndMakeVisible (v); v->mudou = [this] { tela.textos(); }; } } if (! e (Tipo::master) && ! e (Tipo::matriz)) addAndMakeVisible (bdca);
    if (! d) { addAndMakeVisible (basico); basico.abrir = [this] { tela.abrirBasico (f->id); }; } if (e (Tipo::master) || e (Tipo::matriz)) { addAndMakeVisible (bLim); bLim.setTooltip (U ("Limiter final: o som nunca passa deste teto")); bLim.onClick = [this] { menuLim(); }; }
    if (e (Tipo::master))      // no MASTER, o analisador fica no lugar das mandadas; elas continuam na pagina Rotas e no botao direito daqui
    {
        for (auto* v : envs) v->setVisible (false); mini = std::make_unique<MiniPA> (m); addAndMakeVisible (*mini); mini->abrir = [this] { tela.abrirPA(); }; mini->menu = [this] { J::Component::SafePointer<FaixaUI> s (this); J::PopupMenu p; p.addItem ("Abrir grande", [s] { if (s) s->tela.abrirPA(); }); p.addItem (U ("Envios do MASTER para matrizes…"), [s] { if (s) balao (std::make_unique<PainelEnvios> (s->m, s->f), s->mini->getScreenBounds()); }); p.showMenuAsync (J::PopupMenu::Options()); };
        addAndMakeVisible (bLado); bLado.setColour (J::TextButton::buttonOnColourId, J::Colour (0xff1f9d76)); bLado.setColour (J::TextButton::textColourOnId, J::Colours::white); bLado.setTooltip (U ("Saída à parte: um plugin que recebe uma cópia do P.A. (ListenTo, por exemplo). Não entra na cadeia nem atrasa o som. Botão direito: opções")); bLado.onClick = [this] { tela.alternarLado(); }; bLado.menu = [this] { menuLado(); };
    }
    if (e (Tipo::canal)) for (auto* b : { &ent, &alvo, &fase }) addAndMakeVisible (b);
    alvo.onClick = [this] { menuAlvo(); }; fase.setColour (J::TextButton::buttonOnColourId, Cor::ambar); fase.setToggleState (f->fase, J::dontSendNotification); fase.onClick = [this] { f->fase = ! f->fase; fase.setToggleState (f->fase, J::dontSendNotification); m.sujo = true; };
    ent.onClick = [this] { menuEntrada(); }; sai.onClick = [this] { menuSaida(); }; bdca.onClick = [this] { menuDca(); };
    if (! d) for (int i = 0; i < kInserts; ++i)
    {
        addAndMakeVisible (ins[i]); ins[i].menu = [this, i] { menuInsert (i); };
        ins[i].ligar = [this, i] { auto& p = f->inserts[(size_t) i]; if (p->falhou) m.religar (p); else p->ligado = ! p->ligado; m.sujo = true; textos(); };
        ins[i].pegar = [this, i] (J::Point<int> p) { if (i < (int) f->inserts.size()) tela.pegarPlugin (*this, i, p); }; ins[i].levar = [this] (J::Point<int> p, bool c) { tela.arrastarPlugin (p, c); }; ins[i].soltar = [this] (bool c) { tela.soltarPlugin (c); };
        ins[i].abrir = [this, i] { if (i < (int) f->inserts.size()) tela.alternarPlugin (f, f->inserts[(size_t) i]); else menuPlugins(); };
    }
    textos();
}
inline void FaixaUI::textos()
{
    for (auto* s : { &trim, &pan, &fader }) s->setColour (J::Slider::thumbColourId, cor());
    const int a = f->entradaL, b = f->entradaR; ent.setButtonText (a < 0 ? "sem ent." : b < 0 ? "Ent " + J::String (a + 1) : "E " + J::String (a + 1) + "/" + J::String (b + 1));
     trim.setValue (emDb (f->trim), J::dontSendNotification);
    if (e (Tipo::master) || e (Tipo::matriz)) sai.setButtonText (f->saidaFis < 0 ? U ("sem saída") : U ("Saí ") + J::String (f->saidaFis + 1) + "/" + J::String (f->saidaFis + 2));
    else if (auto d = m.motor.achar (f->saida)) { auto c = m.cor (d->id); sai.setButtonText (U ("› ") + U (rotulo (*d).c_str()) + (f->saidaFis >= 0 ? " +" + J::String (f->saidaFis + 1) : J::String())); sai.setColour (J::TextButton::buttonColourId, c); sai.setColour (J::TextButton::textColourOffId, J::Colours::white); }
    else { sai.setButtonText (f->saidaFis >= 0 ? U ("Saí ") + J::String (f->saidaFis + 1) + "/" + J::String (f->saidaFis + 2) : U ("só envios")); sai.setColour (J::TextButton::buttonColourId, Cor::campo); sai.setColour (J::TextButton::textColourOffId, Cor::fraco); }
    for (auto* v : envs) v->repaint(); valores(); if (mini) { auto& l = m.lado.i; const bool ruim = l && (l->falhou || ! plug (l)->inst); bLado.setButtonText (! l ? U ("+ à parte") : plug (l)->desc.name); bLado.setToggleState (l && l->ativo && ! ruim, J::dontSendNotification); bLado.setColour (J::TextButton::buttonColourId, ruim ? Cor::verm : Cor::campo); } bLim.setButtonText (f->limLig ? "LIM " + txtAlvo (f->limDb) : J::String ("sem LIM")); basico.repaint();
    J::StringArray ds; if (e (Tipo::dca)) { int q = 0; for (auto& x : m.motor.faixas) q += (x->dcas >> (f->id - 401)) & 1u; ds.add (J::String (q) + " canais"); } else for (int i = 0; i < kDcas; ++i) if (f->dcas >> i & 1u) ds.add (J::String (i + 1));
    bdca.setButtonText (e (Tipo::dca) ? ds[0] : ds.isEmpty() ? J::String ("DCA") : "D " + ds.joinIntoString (","));
    for (int i = 0; i < kInserts; ++i)
    {
        auto& b2 = ins[i]; b2.cor = cor(); if (i >= (int) f->inserts.size()) { b2.estado = 0; b2.repaint(); continue; }
        auto& p = f->inserts[(size_t) i]; b2.nome = plug (p)->desc.name; b2.elo = p->elo > 0; b2.estado = p->falhou || ! plug (p)->inst ? 3 : ! p->ativo ? 2 : p->ligado ? 1 : 2; b2.repaint();
    }
    repaint();
}
inline void FaixaUI::valores()
{
    auto p = [] (J::Slider& s, double v) { if (! s.isMouseButtonDown()) s.setValue (v, J::dontSendNotification); }; { auto q = envioNoFader (false); const bool en = tela.envioPara() >= 0; p (fader, en ? (q ? emDb (q->nivel) : -90) : emDb (f->vendo >= 0 ? f->vendo : f->fader)); const bool pode = ! en || q || (f->tipo != Tipo::dca && m.motor.podeEnviar (f->id, tela.envioPara())); if (fader.isEnabled() != pode) { fader.setEnabled (pode); fader.setAlpha (pode ? 1.f : .25f); } fader.setColour (J::Slider::thumbColourId, en ? (m.cores.count (tela.envioPara()) ? m.cor (tela.envioPara()) : Cor::ambar) : cor()); } p (pan, f->pan); p (trim, emDb (f->trim)); repaint(); mudo.setToggleState (f->mudo, J::dontSendNotification); solo.setToggleState (f->solo, J::dontSendNotification); fase.setToggleState (f->fase, J::dontSendNotification); if (! valor.isBeingEdited()) valor.setText (txtDb (fader.getValue()), J::dontSendNotification);
}
inline void FaixaUI::medir()
{
    basico.medir(); if (mini) mini->medir(); if (bLim.isVisible()) { const float g = f->limGr.exchange (1.f); limVis = std::min (g, limVis + (1.f - limVis) * .12f + .002f); if (limVis < .999f || bLim.getToggleState()) { bLim.setToggleState (limVis < .98f, J::dontSendNotification); repaint (bLim.getBounds()); } }
    if (tela.envioPara() >= 0 && ! fader.isMouseButtonDown()) { auto q = envioNoFader (false); if (std::abs ((q ? emDb (q->nivel) : -90) - fader.getValue()) > .05) valores(); }
    for (auto* v : envs) v->medir(); if (mudo.getToggleState() != f->mudo || solo.getToggleState() != f->solo) valores();
    if (linha) return;
    if (e (Tipo::dca)) return;
    const double dif = emDb (f->seg) - f->alvoDb; luz = ! f->usarAuto || emDb (f->seg) < AutoTrim::mudoDb ? 0 : dif > 3 ? 3 : dif < -6 ? 2 : 1; if (luz != luzAntes) { luzAntes = luz; repaint(); }
    mE.por (f->vis[0], f->vis[1]); mS.por (f->vis[2], f->vis[3]);
}
inline void FaixaUI::resized()
{
    if (linha) { auto c = colunas (getWidth()); cab = c[0].reduced (0, 1); ent.setBounds (c[1].reduced (0, 6)); sai.setBounds (c[2].reduced (0, 6)); bdca.setBounds (c[4].reduced (0, 6)); auto v = c[3].reduced (0, 7); const int w = v.getWidth() / std::max (1, envs.size()); for (auto* x : envs) x->setBounds (v.removeFromLeft (w).withTrimmedRight (5)); return; }
    const bool baixo = getHeight() < 680;
    auto r = getLocalBounds().reduced (5, 0); cab = r.removeFromTop (44); r.removeFromTop (5); auto meio = [] (J::Rectangle<int> a, J::Component& x, J::Component& y) { x.setBounds (a.removeFromLeft (a.getWidth() / 2 - 1)); a.removeFromLeft (2); y.setBounds (a); };
    if (e (Tipo::dca)) bdca.setBounds (r.removeFromTop (30));
    else
    {
        ent.setBounds (r.removeFromTop (20)); r.removeFromTop (3); { auto a = r.removeFromTop (20); fase.setBounds (a.removeFromRight (22)); a.removeFromRight (2); alvo.setBounds (a); if (mini) { bLado.setBounds (ent.getBounds()); bLim.setBounds (alvo.getBounds().getUnion (fase.getBounds())); } else bLim.setBounds (ent.getBounds().getUnion (a).reduced (0, 10)); } r.removeFromTop (4); basico.setBounds (r.removeFromTop (15)); r.removeFromTop (5);
        caixa = r.withHeight (kInserts * 20 + 6).expanded (1, 0); r.removeFromTop (3); for (auto& i : ins) i.setBounds (r.removeFromTop (20).reduced (2, 0)); r.removeFromTop (8);
        meio (r.removeFromTop (34), trim, pan); rot = r.removeFromTop (14); r.removeFromTop (3);
        if (mini) mini->setBounds (r.removeFromTop (17 * (baixo ? 2 : 4) + 21)); else for (int i = 0; i < envs.size(); ++i) { envs[i]->setVisible (! baixo || i < 2); if (envs[i]->isVisible()) envs[i]->setBounds (r.removeFromTop (17)); } r.removeFromTop (3); if (bdca.isVisible()) { bdca.setBounds (r.removeFromTop (19)); r.removeFromTop (2); } sai.setBounds (r.removeFromTop (21));
    }
    r.removeFromBottom (6); { auto a = r.removeFromBottom (26); if (solo.isVisible()) { solo.setBounds (a.removeFromRight (std::max (20, a.getWidth() / 3))); a.removeFromRight (2); } mudo.setBounds (a); } r.removeFromBottom (3); valor.setBounds (r.removeFromBottom (19)); r.removeFromBottom (4); r.removeFromTop (8);
    if (! e (Tipo::dca)) { const bool fina = getWidth() < 78; mS.setBounds (r.removeFromRight (fina ? 10 : 13)); r.removeFromRight (2); mE.setBounds (r.removeFromRight (fina ? 5 : 7)); }
    fader.setBounds (r.withTrimmedLeft (std::max (0, r.getWidth() - (getWidth() < 78 ? 27 : 34)))); if (e (Tipo::dca)) fader.setBounds (r); fader.setMouseDragSensitivity (std::max (40, r.getHeight() - 36));   // 1 pixel do mouse = 1 pixel do fader
}
inline void FaixaUI::paint (J::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (.5f); const bool pintado = m.cores.count (f->id) > 0; const auto base = Cor::cartao.interpolatedWith (cor(), ! pintado ? 0.f : Cor::escuro ? .15f : .08f);
    { J::ColourGradient gr (base.brighter (Cor::escuro ? .06f : .02f), 0, 0, base.darker (Cor::escuro ? .28f : .05f), 0, r.getBottom(), false); g.setGradientFill (gr); g.fillRoundedRectangle (r, 6); }
    g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.6f) : Cor::linha); g.drawRoundedRectangle (r, 6, 1); g.setColour (J::Colours::white.withAlpha (Cor::escuro ? .05f : .7f)); g.drawVerticalLine (1, 8, r.getBottom() - 8);
    // plaqueta do nome
    auto pl = cab.toFloat().withTrimmedTop (5).withTrimmedBottom (1); const auto cp = pintado ? cor().darker (Cor::escuro ? .12f : 0.f) : Cor::escuro ? J::Colour (0xff0a0d12) : Cor::neutro;
    g.setGradientFill (J::ColourGradient::vertical (cp.brighter (.14f), pl.getY(), cp.darker (.2f), pl.getBottom())); g.fillRoundedRectangle (pl, 4); g.setColour (J::Colours::white.withAlpha (.16f)); g.drawHorizontalLine ((int) pl.getY() + 1, pl.getX() + 4, pl.getRight() - 4); g.setColour (J::Colours::black.withAlpha (.45f)); g.drawRoundedRectangle (pl, 4, 1);
    if (! e (Tipo::canal)) { g.setColour (e (Tipo::master) ? Cor::destaque : pintado ? cor().brighter (.4f) : Cor::fosco); g.fillRoundedRectangle (pl.getX() + 6, r.getY() + 1, pl.getWidth() - 12, 2.5f, 1.2f); }      // grupos, FX, DCA e P.A. tem um filete em cima
    g.setColour (J::Colours::white); g.setFont (J::FontOptions (f->nome.empty() ? 17.f : 13.5f, J::Font::bold)); g.drawFittedText (U (rotulo (*f).c_str()), pl.toNearestInt().reduced (3, 1), J::Justification::centred, 2, .75f);
    if (f->safe) { g.setColour (J::Colour (0xffffc857)); g.setFont (J::FontOptions (8.5f, J::Font::bold)); g.drawText ("SAFE", pl.reduced (4, 2), J::Justification::topRight); }
    if (linha) return; auto vz = valor.getBounds().toFloat(); g.setColour (Cor::escuro ? J::Colour (0xff080b0f) : Cor::medidor); g.fillRoundedRectangle (vz, 3);
    // escala do fader
    g.setFont (J::FontOptions (9.f)); const auto fb = fader.getBounds();
    for (int d : { 10, 5, 0, -5, -10, -20, -30, -40, -60 }) { const float y = (float) fb.getY() + 18 + (float) (fb.getHeight() - 36) * (float) (1 - dbParaFader (d)); g.setColour (d == 0 ? Cor::texto : Cor::fraco); const float x1 = e (Tipo::dca) ? (float) fb.getCentreX() - 22 : (float) fb.getX() - 1; g.drawText (J::String (std::abs (d)), J::Rectangle<float> (x1 - 16, y - 6, 13, 12), J::Justification::centredRight, false); g.setColour (d == 0 ? Cor::texto : Cor::risco); g.fillRect (x1 - 1, y - .5f, 5.f, 1.f); }
    if (e (Tipo::dca)) return;
    g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.3f) : Cor::fundo.withAlpha (.6f)); g.fillRoundedRectangle (caixa.toFloat(), 4);
    g.setColour (Cor::fraco); g.setFont (J::FontOptions (10.f)); auto a = rot; g.drawText ("T " + txtDb (trim.getValue()), a.removeFromLeft (a.getWidth() / 2).expanded (3, 0), J::Justification::centred, false);
    const int p = J::roundToInt (pan.getValue() * 100); g.drawText (p == 0 ? "C" : p < 0 ? "E" + J::String (-p) : "D" + J::String (p), a, J::Justification::centred, false);
}
inline void FaixaUI::paintOverChildren (J::Graphics& g)
{
    if (linha || f->tipo != Tipo::canal) return; auto ra = alvo.getBounds(); g.setColour (f->usarAuto ? Cor::texto : Cor::fraco); g.setFont (J::FontOptions (12.f)); g.drawText (f->usarAuto ? txtAlvo (f->alvoDb) : U ("sem"), ra.withTrimmedLeft (f->usarAuto ? 13 : 0).withTrimmedRight (2), J::Justification::centred, false); if (! f->usarAuto) return; const J::Colour c[] { Cor::fosco, Cor::verde, Cor::ambar, Cor::verm };
    g.setColour (c[luz]); g.fillEllipse (alvo.getBounds().toFloat().withWidth (8).withSizeKeepingCentre (8, 8).translated (4, 0));
}
inline std::shared_ptr<Envio> FaixaUI::envioNoFader (bool criar) const { const int d = tela.envioPara(); return d < 0 || f->tipo == Tipo::dca ? nullptr : m.motor.envio (f->id, d, criar); }
inline void FaixaUI::menuLado()
{
    J::Component::SafePointer<Tela> s (&tela); auto dep = [s] (std::function<void (Tela&)> fn) { return [s, fn] { J::MessageManager::callAsync ([s, fn] { if (s) fn (*s); }); }; }; J::PopupMenu p; auto i = m.lado.i; p.addSectionHeader (U ("Saída à parte: recebe uma cópia do P.A."));
    if (i) { p.addItem ("Abrir " + plug (i)->desc.name, plug (i)->inst != nullptr, false, dep ([] (Tela& q) { q.alternarLado(); })); if (! plug (i)->inst) p.addItem ("Tentar abrir de novo", dep ([] (Tela& q) { q.religarLado(); })); p.addItem ("Ligado", true, i->ativo, dep ([] (Tela& q) { q.ligarLado (! q.m.lado.i || ! q.m.lado.i->ativo); })); p.addSeparator(); }
    p.addItem (U ("Copiar antes do fader e do MUTE do P.A."), true, ! m.lado.posFader, dep ([] (Tela& q) { q.m.lado.posFader = false; q.m.sujo = true; })); p.addItem (U ("Copiar depois do fader (igual ao que sai na caixa)"), true, m.lado.posFader, dep ([] (Tela& q) { q.m.lado.posFader = true; q.m.sujo = true; })); p.addSeparator();
    p.addItem (i ? U ("Trocar plugin…") : U ("Escolher plugin…"), dep ([] (Tela& q) { q.buscarLado(); })); if (i) { p.addItem ("Tirar", dep ([] (Tela& q) { q.tirarLado(); })); if (const int n = m.lado.perdidos; n > 0) p.addItem (U ("Este plugin não acompanhou ") + J::String (n) + (n == 1 ? " vez" : " vezes") + U (" (o P.A. não sentiu)"), false, false, nullptr); }
    p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (bLado));
}
inline void FaixaUI::menuLim()
{
    J::Component::SafePointer<FaixaUI> s (this); J::PopupMenu p; p.addSectionHeader (U ("Teto desta saída (sem atraso)")); auto poe = [s] (bool l, float d) { return [s, l, d] { if (s) { s->f->limLig = l; s->f->limDb = d; s->m.sujo = true; s->textos(); } }; };
    for (float d : { -.3f, -1.f, -2.f, -3.f, -6.f, -9.f, -12.f, -18.f }) p.addItem (J::String (d, 1) + " dBFS", true, f->limLig && std::abs (f->limDb - d) < .05f, poe (true, d));
    p.addItem (U ("Digitar valor…"), [s] { if (s) pedirTexto ("Teto (dBFS)", J::String (s->f->limDb.load(), 1), [s] (J::String x) { double v; if (s && lerDb (x, v)) { s->f->limLig = true; s->f->limDb = (float) J::jlimit (-40.0, 0.0, v); s->m.sujo = true; s->textos(); } }); });
    p.addSeparator(); p.addItem (U ("Sem limiter"), true, ! f->limLig, poe (false, f->limDb)); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (bLim));
}
inline void itensSaidaFisica (J::PopupMenu& p, Mesa& m, const FaixaPtr& f, std::function<void()> mudou)      // delay e alinhamento da saida da placa
{
    auto ms = f->atrasoMs.load(); p.addItem (U ("Delay desta saída: ") + J::String (ms, 1) + U (" ms…"), f->saidaFis >= 0, false, [&m, f, mudou] { pedirTexto (U ("Delay da saída em ms (1 ms = 34 cm)"), J::String (f->atrasoMs.load(), 1), [&m, f, mudou] (J::String x) { double v; if (lerDb (x, v)) { m.motor.definirAtraso (*f, (float) v); m.sujo = true; mudou(); } }); });
    if (f->tipo != Tipo::master && f->tipo != Tipo::canal) p.addItem (U ("Sair junto com o P.A. (espera os plugins dele)"), f->saidaFis >= 0, f->alinhar, [&m, f, mudou] { m.motor.definirAlinhar (*f, ! f->alinhar); m.sujo = true; mudou(); });
}
inline void FaixaUI::menuAlvo()
{
    J::Component::SafePointer<FaixaUI> s (this); J::PopupMenu p; p.addSectionHeader (U ("Alvo do pico (AutoTrim)"));
    for (int d : { -3, -6, -9, -10, -12, -14, -15, -18, -20, -24 }) p.addItem (J::String (d) + " dBFS", true, f->usarAuto && J::roundToInt (f->alvoDb.load()) == d, [s, d] { if (s) { s->f->alvoDb = (float) d; s->f->usarAuto = true; s->m.autotrim.calcular (*s->f); s->m.sujo = true; s->textos(); } });
    p.addSeparator(); p.addItem (U ("Digitar valor…"), [s] { if (s) pedirTexto (U ("Alvo do pico (dBFS)"), txtAlvo (s->f->alvoDb), [s] (J::String x) { double v; if (s && lerDb (x, v)) { s->f->alvoDb = (float) J::jlimit (-40.0, 0.0, v); s->f->usarAuto = true; s->m.autotrim.calcular (*s->f); s->m.sujo = true; s->textos(); } }); });
    p.addItem (U ("Usar este alvo em todos os canais"), [s] { if (s) { for (auto& x : s->m.motor.faixas) if (x->tipo == Tipo::canal) x->alvoDb = s->f->alvoDb.load(); s->m.sujo = true; s->tela.textos(); } });
    p.addItem (U ("Deixar fora do AutoTrim"), true, ! f->usarAuto, [s] { if (s) { s->f->usarAuto = ! s->f->usarAuto; s->m.autotrim.calcular (*s->f); s->m.sujo = true; s->textos(); } });
    p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (alvo));
}
inline void FaixaUI::editarNome()
{
    if (campo) return; campo = std::make_unique<CampoNome>(); campo->setFont (J::FontOptions (14.f, J::Font::bold)); campo->setJustification (J::Justification::centred); campo->setText (U (f->nome.c_str()), false); campo->setTextToShowWhenEmpty (U (rotulo (*f).c_str()), Cor::fraco); campo->setBounds (cab.withTrimmedTop (linha ? 0 : 5).reduced (0, linha ? 4 : 0)); addAndMakeVisible (*campo); campo->grabKeyboardFocus(); campo->selectAll();
    J::Component::SafePointer<FaixaUI> s (this); campo->fim = [s] (int c) { if (! s || ! s->campo) return; const auto n = s->campo->getText().trim(); s->campo.reset(); if (c != 9 && n != U (s->f->nome.c_str())) { s->f->nome = n.toStdString(); s->m.sujo = true; s->tela.textos(); } s->repaint(); if (c == 1 || c == -1) s->tela.nomearVizinho (s->f->id, c); };
}
inline void FaixaUI::mouseDrag (const J::MouseEvent& ev)
{
    if (linha) return;
    if (levando) { tela.arrastarFaixa (ev.getScreenPosition()); return; }
    if (cab.contains (ev.getMouseDownPosition()) && ev.getDistanceFromDragStart() > 7 && ! ev.mods.isPopupMenu() && f->tipo != Tipo::master && tela.canalAberto() < 0) { levando = true; tela.pegarFaixa (*this, ev.getScreenPosition()); }
}
inline void FaixaUI::mouseUp (const J::MouseEvent& e) { if (levando) { levando = false; tela.soltarFaixa(); return; } if (! cab.contains (e.getPosition())) return; if (e.mods.isPopupMenu() || e.getLengthOfMousePress() > 500 || f->tipo == Tipo::dca || tela.canalAberto() == f->id) menuNome(); else if (e.getNumberOfClicks() == 1) { J::Component::SafePointer<FaixaUI> s (this); const int c = ++cliques; J::Timer::callAfterDelay (240, [s, c] { if (s && s->cliques == c && ! s->campo) s->tela.abrirCanal (s->f->id); }); } }
inline void FaixaUI::menuNome()
{
    J::Component::SafePointer<FaixaUI> s (this); J::PopupMenu p, cs;
    for (auto& x : paleta()) { J::PopupMenu::Item it (x.nome); it.colour = J::Colour (x.cor); it.isTicked = J::Colour (x.cor) == cor(); it.action = [s, k = J::Colour (x.cor)] { if (s) { s->m.cores[s->f->id] = k; s->m.sujo = true; s->tela.textos(); } }; cs.addItem (it); }
    p.addItem (U ("Nome…  (Tab passa para o próximo)"), [s] { if (s) s->editarNome(); });
    cs.addSeparator(); cs.addItem (U ("Outra cor…"), [s] { if (s) balao (std::make_unique<EscolherCor> (s->cor(), [s] (J::Colour c) { if (s) { s->m.cores[s->f->id] = c; s->m.sujo = true; s->tela.textos(); } }), s->localAreaToGlobal (s->cab)); });
    cs.addItem ("Sem cor", [s] { if (s) { s->m.cores.erase (s->f->id); s->m.sujo = true; s->tela.textos(); } });
    p.addSubMenu ("Cor", cs);
    { J::PopupMenu mi; J::Component::SafePointer<Tela> t4 (&tela); for (auto [a, nm] : { std::pair<int, const char*> { Midi::fader, "fader" }, { Midi::mudo, "MUTE" }, { Midi::solo, "solo" }, { Midi::pan, "pan" } }) { if ((a == Midi::solo && (e (Tipo::master) || e (Tipo::matriz))) || (a == Midi::pan && e (Tipo::dca))) continue; auto* q = m.midi.de (a, f->id); mi.addItem ("Aprender o " + J::String (nm) + (q ? "   (" + Midi::texto (q->tipo, q->canal, q->num) + ")" : J::String()), true, q != nullptr, [t4, a = a, id = f->id, nm = nm] { if (t4) t4->aprenderMidi (a, id, nm); }); }
      mi.addItem ("Esquecer tudo desta faixa", [t4, id = f->id] { if (t4) t4->esquecerMidi (id); }); p.addSubMenu ("Controle MIDI", mi); }
    if (f->tipo != Tipo::dca) tela.menuPronto (p, f);
    if (f->tipo != Tipo::dca) { J::PopupMenu cm; cm.addItem (U ("Cortar sozinho quando apitar"), true, f->caca, [s] { if (s) { s->m.porCaca (s->f, ! s->f->caca); s->tela.textos(); } }); const int nc = f->cortes.quantos(); cm.addItem (U ("Soltar os cortes") + (nc ? " (" + J::String (nc) + ")" : J::String()), nc > 0, false, [s] { if (s) { s->m.soltarCorte (*s->f, -1); s->tela.textos(); } }); cm.addSeparator(); J::Component::SafePointer<Tela> t5 (&tela); auto todos = [t5] (bool on) { return [t5, on] { if (t5) t5->cacaNaPagina (on); }; }; cm.addItem (U ("Ligar em todos os canais desta página"), todos (true)); cm.addItem (U ("Desligar em todos os canais desta página"), todos (false)); p.addSubMenu (U ("Caçar microfonia"), cm, true, nullptr, f->caca); }
    if (f->tipo != Tipo::master)
    {
        p.addItem (U ("SAFE: as cenas não mexem nesta faixa"), true, f->safe, [s] { if (s) { s->f->safe = ! s->f->safe; s->m.sujo = true; s->tela.textos(); } });
        if (m.podeTirar (f->id, m.pagina)) p.addItem (U ("Tirar desta página"), [s] { if (s) s->tela.tirarDaPagina (s->f->id); });
        J::PopupMenu lp; J::Component::SafePointer<Tela> t3 (&tela); const int idf = f->id; auto dep = [t3] (std::function<void (Tela&)> fn) { return [t3, fn] { J::MessageManager::callAsync ([t3, fn] { if (t3) fn (*t3); }); }; };
        if (f->tipo == Tipo::canal) { p.addSeparator(); p.addItem (U ("Mover para outro canal…"), dep ([idf] (Tela& q) { q.escolherDestino (idf, false); })); p.addItem (U ("Copiar para outro canal…"), dep ([idf] (Tela& q) { q.escolherDestino (idf, true); })); p.addSeparator(); }
        lp.addItem (U ("Apagar todos os plugins") + (f->inserts.empty() ? J::String() : " (" + J::String (f->inserts.size()) + ")"), ! f->inserts.empty(), false, dep ([idf] (Tela& q) { q.limparFaixa (idf, false); })); lp.addItem (U ("Resetar: sem nome, cor, plugins, envios e entrada"), dep ([idf] (Tela& q) { q.limparFaixa (idf, true); }));
        lp.addSeparator(); lp.addItem (U ("Desfazer a última limpeza, cópia ou canal pronto"), m.faixaLimpa != nullptr, false, dep ([] (Tela& q) { q.desfazerLimpeza(); })); p.addSubMenu ("Limpar", lp);
        J::PopupMenu x; x.addItem (f->inserts.empty() ? U ("Confirmar: excluir") : U ("Confirmar: excluir, com os ") + J::String (f->inserts.size()) + " plugins", [s] { if (s) { J::Component::SafePointer<Tela> t2 (&s->tela); const int id = s->f->id; J::MessageManager::callAsync ([t2, id] { if (t2) t2->excluirFaixa (id); }); } }); p.addSeparator(); p.addSubMenu ("Excluir " + U (rotulo (*f).c_str()), x);
    }
    p.showMenuAsync (J::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cab)));
}
inline void FaixaUI::menuDca()
{
    std::vector<Marcas::Item> v; J::Component::SafePointer<Tela> t (&tela); auto& me = m;
    auto muda = [t, &me] (FaixaPtr x, int i) { return [t, &me, x, i] (bool on) { if (! t) return; if (on) x->dcas |= 1u << i; else x->dcas &= ~(1u << i); me.sujo = true; t->textos(); }; };
    if (e (Tipo::dca)) { const int i = f->id - 401; for (auto& x : m.motor.faixas) if (x->tipo != Tipo::matriz) v.push_back ({ U (rotulo (*x).c_str()), m.cor (x->id), (x->dcas >> i & 1u) != 0, muda (x, i) }); }
    else for (int i = 0; i < kDcas; ++i) if (! m.motor.dca[(size_t) i]->oculta) v.push_back ({ U (rotulo (*m.motor.dca[(size_t) i]).c_str()), m.cor (401 + i), (f->dcas >> i & 1u) != 0, muda (f, i) });
    balao (std::make_unique<Marcas> (std::move (v), e (Tipo::dca) ? 8 : 2), bdca.getScreenBounds());
}
inline void FaixaUI::menuEntrada()
{
    J::Component::SafePointer<FaixaUI> s (this); auto por = [s] (int a, int b) { return [s, a, b] { if (s) { s->m.motor.definirEntrada (*s->f, a, b); s->m.sujo = true; s->textos(); } }; };
    J::StringArray n; if (auto* d = m.placa.getCurrentAudioDevice()) n = d->getInputChannelNames(); const int q = n.size() ? n.size() : 64; J::PopupMenu p, mono, est; p.addItem ("Sem entrada", por (-1, -1));
    for (int i = 0; i < q; ++i) { mono.addItem (J::String (i + 1) + (n[i].isNotEmpty() ? "   " + n[i] : J::String()), true, f->entradaL == i && f->entradaR < 0, por (i, -1)); if (i % 2 == 0 && i + 1 < q) est.addItem (J::String (i + 1) + " / " + J::String (i + 2), true, f->entradaL == i && f->entradaR == i + 1, por (i, i + 1)); }
    p.addSubMenu ("Mono", mono); p.addSubMenu (U ("Estéreo"), est); p.addSeparator();
    p.addItem (U ("Delay do canal: ") + J::String (f->atrasoMs.load(), 1) + U (" ms…"), [s] { if (s) pedirTexto (U ("Delay do canal em ms (1 ms = 34 cm)"), J::String (s->f->atrasoMs.load(), 1), [s] (J::String x) { double v; if (s && lerDb (x, v)) { s->m.motor.definirAtraso (*s->f, (float) v); s->m.sujo = true; s->textos(); } }); });
    p.addItem (U ("Canal mono: plugins em mono, menos processador"), true, f->mono, [s] { if (s) { s->m.porMono (*s->f, ! s->f->mono); s->textos(); } }); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (ent));
}
inline void FaixaUI::menuSaida()
{
    J::Component::SafePointer<FaixaUI> s (this); J::PopupMenu p;
    if (e (Tipo::master) || e (Tipo::matriz))
    {
        J::StringArray n; if (auto* d = m.placa.getCurrentAudioDevice()) n = d->getOutputChannelNames(); const int q = n.size() ? n.size() : 64; p.addSectionHeader (U ("Sai por este par da placa"));
        p.addItem (U ("Sem saída"), true, f->saidaFis < 0, [s] { if (s) { s->f->saidaFis = -1; s->m.sujo = true; s->textos(); } });
        for (int i = 0; i + 1 < q; i += 2) p.addItem (J::String (i + 1) + " / " + J::String (i + 2) + (n[i].isNotEmpty() ? "   " + n[i] : J::String()), true, f->saidaFis == i, [s, i] { if (s) { s->f->saidaFis = i; s->m.sujo = true; s->textos(); } });
        p.addSeparator(); itensSaidaFisica (p, m, f, [s] { if (s) s->textos(); }); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (sai)); return;
    }
    auto um = [&] (const FaixaPtr& d) { J::PopupMenu::Item it (U (rotulo (*d).c_str())); it.colour = m.cor (d->id); it.isTicked = f->saida == d->id; it.isEnabled = m.motor.podeSair (f->id, d->id); it.action = [s, id = d->id] { if (s && s->m.motor.definirSaida (s->f->id, id)) { s->m.sujo = true; s->textos(); } }; p.addItem (it); };
    um (m.motor.master); p.addItem (U ("Nenhuma: só pelos envios"), true, f->saida == -1, [s] { if (s) { s->m.motor.definirSaida (s->f->id, -1); s->m.sujo = true; s->textos(); } }); p.addSeparator(); for (auto& d : m.motor.faixas) if (d->tipo == Tipo::bus && d != f) um (d);
    { J::PopupMenu q2; J::StringArray n; if (auto* d = m.placa.getCurrentAudioDevice()) n = d->getOutputChannelNames(); const int q = n.size() ? n.size() : 64; auto por = [s] (int v) { return [s, v] { if (s) { s->f->saidaFis = v; s->m.sujo = true; s->textos(); } }; }; q2.addItem (U ("Nenhuma"), true, f->saidaFis < 0, por (-1)); for (int i = 0; i + 1 < q; i += 2) { J::String uso; for (auto& o : m.todas()) if (o != f && o->saidaFis == i) uso = U ("   (") + U (rotulo (*o).c_str()) + ")"; q2.addItem (J::String (i + 1) + " / " + J::String (i + 2) + (n[i].isNotEmpty() ? "   " + n[i] : J::String()) + uso, true, f->saidaFis == i, por (i)); } if (! e (Tipo::canal)) { q2.addSeparator(); itensSaidaFisica (q2, m, f, [s] { if (s) s->textos(); }); } p.addSeparator(); p.addSubMenu (U ("Também direto por uma saída da placa"), q2, true, nullptr, f->saidaFis >= 0); }
    p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (sai));
}
inline void FaixaUI::menuPlugins() { tela.buscarPlugin (f); }
inline void FaixaUI::menuInsert (int n)
{
    J::Component::SafePointer<FaixaUI> s (this); auto i = f->inserts[(size_t) n]; J::PopupMenu p, lt; const int amostras = plug (i)->latencia(); auto muda = [s, i] (bool Insert::* c) { return [s, i, c] { if (s) { i.get()->*c = ! (i.get()->*c); s->m.motor.publicar(); s->m.sujo = true; s->tela.textos(); } }; };
    p.addSectionHeader (plug (i)->desc.name + "   " + txtMs (m.ms (amostras)) + "   CPU " + J::String (i->uso * 100, 1) + "%"); p.addItem (i->ligado ? U ("Desligar (mantém o tempo)") : J::String ("Ligar"), [s, n] { if (s) s->ins[n].ligar(); });
    p.addItem (i->ativo ? U ("Deixar inativo (libera CPU e latência)") : J::String ("Ativar de novo"), muda (&Insert::ativo));
    if (e (Tipo::master) || e (Tipo::matriz)) lt.addItem (U ("Aqui não se aplica: todo o som passa por este plugin"), false, false, nullptr);
    else { lt.addItem (U ("Ligada: os outros canais esperam e tudo chega junto"), amostras > 0, i->compensar, [f2 = muda (&Insert::compensar), i] { if (! i->compensar) f2(); }); lt.addItem (U ("Desligada: os outros não esperam; este canal chega ") + txtMs (m.ms (amostras)) + " depois", amostras > 0, ! i->compensar, [f2 = muda (&Insert::compensar), i] { if (i->compensar) f2(); }); }
    p.addItem (U ("Menos latência, mais processador") + (plug (i)->querDobro ? U ("   (ligado)") : J::String()), plug (i)->querDobro || (amostras > 0 && m.motor.taxa() < 50000), plug (i)->querDobro, [s, i] { if (s) s->tela.porDobro (i, ! plug (i)->querDobro); });
    if (! e (Tipo::master) && ! e (Tipo::matriz))
    {
        p.addItem (i->compensar ? U ("Desligar a compensação de latência") : U ("Ligar a compensação de latência"), amostras > 0 || ! i->compensar, false, muda (&Insert::compensar)); bool alguma = false; for (auto& x : f->inserts) alguma |= x->compensar && plug (x)->latencia() > 0;
        p.addItem (alguma ? U ("Desligar a compensação do canal todo") : U ("Ligar a compensação do canal todo"), [s, alguma] { if (! s) return; for (auto& x : s->f->inserts) x->compensar = ! alguma; s->m.motor.publicar(); s->m.sujo = true; s->tela.textos(); });
    }
    p.addSubMenu (U ("Como funciona a compensação"), lt);
    {   // side chain
        J::PopupMenu sc; auto poe = [s, i] (int c) { return [s, i, c] { if (! s) return; if (! s->m.porChave (*s->f, i, c)) s->tela.avisar (c >= 0 ? U ("Este plugin não aceitou o side chain dessa faixa.") : J::String(), 5000); s->tela.textos(); }; }; const bool pode = plug (i)->aceitaChave(); sc.addItem ("Nenhum", true, i->chave < 0, poe (-1));
        for (auto [t2, nm] : { std::pair<Tipo, const char*> { Tipo::canal, "Canais" }, { Tipo::bus, "Grupos" }, { Tipo::fx, "Efeitos (FX)" } }) { bool cab = false; for (auto& o : m.motor.faixas) if (o->tipo == t2 && o != f && (t2 != Tipo::canal || o->entradaL >= 0) && (i->chave == o->id || m.motor.podeChave (f->id, o->id))) { if (! cab) sc.addSectionHeader (nm); cab = true; sc.addItem (U (rotulo (*o).c_str()), true, i->chave == o->id, poe (o->id)); } }
        J::String quem; if (auto o = m.motor.achar (i->chave); o && i->chave >= 0) quem = ": " + U (rotulo (*o).c_str()); p.addSubMenu (pode ? "Side chain" + quem : U ("Side chain (este plugin não tem)"), sc, pode, nullptr, i->chave >= 0); p.addItem (U ("Proteger das cenas"), true, i->protegido, [s, i] { if (s) { i->protegido = ! i->protegido; s->m.sujo = true; s->tela.textos(); } });
    }
    {   // vinculo: mexeu em um, mexe em todos
        J::PopupMenu lv; auto ig = m.osIguais (i); const int ne = m.noElo (i->elo); auto foi = [s] { if (s) s->tela.textos(); };
        lv.addItem ("Vincular todos os iguais (" + J::String ((int) ig.size()) + ")", ig.size() > 1 && ne < (int) ig.size(), false, [s, i, foi] { if (! s) return; std::vector<int> v; for (auto& o : s->m.osIguais (i)) v.push_back (o->uid); s->m.vincular (i, v); foi(); s->tela.avisar (J::String ((int) v.size()) + U (" plugins vinculados: mexeu em um, mexe em todos."), 4000); });
        lv.addItem ("Escolher quais...", ig.size() > 1, false, [s, i] { if (s) s->tela.escolherElo (i); });
        lv.addItem ("Deixar os outros iguais a este agora", ne > 1, false, [s, i] { if (s) { s->m.igualar (i); s->tela.avisar ("Ajuste levado para os vinculados.", 3000); } });
        lv.addItem ("Desvincular este", ne > 1, false, [s, i, foi] { if (s) { i->elo = 0; s->m.limparElos(); s->m.sujo = true; foi(); } });
        p.addSubMenu (ne > 1 ? "Vinculado com outros " + J::String (ne - 1) : J::String ("Vincular com outros canais"), lv, true, nullptr, ne > 1);
    }
    p.addSeparator();
    for (int d : { -1, 1 }) if (n + d >= 0 && n + d < (int) f->inserts.size()) p.addItem (d < 0 ? "Mover para cima" : "Mover para baixo", [s, n, d] { if (s) { std::swap (s->f->inserts[(size_t) n], s->f->inserts[(size_t) (n + d)]); s->m.motor.publicar(); s->m.sujo = true; s->textos(); } });
    p.addItem ("Tirar plugin", [s, i] { if (s) { s->tela.fecharJanela (i.get()); s->m.motor.tirarInsert (*s->f, i); s->m.sujo = true; s->textos(); } }); p.showMenuAsync (J::PopupMenu::Options());
}

inline int LinhaRack::idFaixa() const { return pa.f->id; }
inline void LinhaRack::mouseDrag (const J::MouseEvent& e)
{
    if (! i || (! arrasta && std::abs (e.getDistanceFromDragStartY()) < 8)) return; arrasta = true; toFront (false); setAlpha (.85f);
    setTopLeftPosition (getX(), J::jlimit (pa.topoLista(), pa.topoLista() + (kInserts - 1) * getHeight(), yIni + e.getDistanceFromDragStartY()));
}
inline void LinhaRack::mouseUp (const J::MouseEvent& e)
{
    J::Component::SafePointer<PainelCanal> s (&pa); const int k = n; auto depois = [s] (std::function<void (PainelCanal&)> fn) { J::MessageManager::callAsync ([s, fn] { if (s) fn (*s); }); };     // a lista e refeita: age depois do clique
    if (arrasta) { const int alvo = (getY() - pa.topoLista() + getHeight() / 2) / std::max (1, getHeight()); arrasta = false; depois ([k, alvo] (PainelCanal& p) { p.mover (k, alvo); }); return; }
    if (! getLocalBounds().contains (e.getPosition())) return; const bool menu = e.mods.isPopupMenu() || e.getLengthOfMousePress() > 500 || (i && e.y < 28 && e.x > getWidth() - 58 && e.x < getWidth() - 28);
    if (! i) { depois ([menu] (PainelCanal& p) { if (menu) p.menuVazio(); else p.tela.buscarPlugin (p.f); }); return; }
    if (menu) depois ([k] (PainelCanal& p) { p.faixa.menuInsert (k); }); else if (bLiga().expanded (4).contains (e.getPosition())) depois ([k] (PainelCanal& p) { if (k >= (int) p.f->inserts.size()) return; auto& x = p.f->inserts[(size_t) k]; if (! x->ativo) { x->ativo = true; p.m.motor.publicar(); p.m.sujo = true; p.tela.textos(); } else p.faixa.ins[k].ligar(); p.montar(); });
    else depois ([x = i] (PainelCanal& p) { p.escolher (x); });
}

inline PainelCanal::PainelCanal (Mesa& me, FaixaPtr x, Tela& t) : m (me), f (std::move (x)), tela (t), faixa (me, f, t)
{
    addAndMakeVisible (bBas); bBas.setColour (J::TextButton::buttonOnColourId, Cor::destaque.darker (.2f)); bBas.onClick = [this] { abrirBasico (! bas); };
    for (J::Component* c : { (J::Component*) &faixa, (J::Component*) &volta, (J::Component*) &ant, (J::Component*) &prox, (J::Component*) &op }) addAndMakeVisible (c);
    for (auto* b : { &pAnt, &pProx, &bAB, &bCop, &bCol, &bSep }) addChildComponent (b);
    volta.onClick = [this] { tela.fecharCanal(); }; ant.onClick = [this] { tela.vizinho (-1); }; prox.onClick = [this] { tela.vizinho (1); }; op.onClick = [this] { faixa.menuNome(); };
    pAnt.onClick = [this] { passar (-1); }; pProx.onClick = [this] { passar (1); }; bSep.onClick = [this] { soltar(); }; bAB.setTooltip (U ("Compara dois ajustes do mesmo plugin"));
    bAB.onClick = [this] { if (sel) { plug (sel)->trocarAB(); m.sujo = true; botoes(); } };
    bCop.onClick = [this] { if (sel) { plug (sel)->lerEstado(); tela.copia = { plug (sel)->desc, plug (sel)->estado, true }; tela.avisar (U ("Ajuste copiado. Cole no mesmo plugin em outro canal, ou botão direito num espaço vazio."), 4000); botoes(); } };
    bCol.onClick = [this] { if (sel) { plug (sel)->porEstado (tela.copia.e); m.sujo = true; } };
    montar(); auto u = tela.ultimo (f->id).lock(); if (! u || std::find (f->inserts.begin(), f->inserts.end(), u) == f->inserts.end()) u = f->inserts.empty() ? nullptr : f->inserts[0];
    if (u) { J::Component::SafePointer<PainelCanal> s (this); J::MessageManager::callAsync ([s, u] { if (s && ! s->sel && ! s->bas) s->escolher (u); }); }      // abre depois de a pagina ja estar na tela
}
inline PainelCanal::~PainelCanal() { largar(); }
inline void PainelCanal::largar() { if (sel && ed) { plug (sel)->lerEstado(); m.sujo = true; } ed.reset(); sel.reset(); grande = false; botoes(); }
inline void PainelCanal::abrirBasico (bool on) { if (on) largar(); bas = on ? std::make_unique<PainelBasico> (m, f, faixa.cor()) : nullptr; if (bas) { addAndMakeVisible (*bas); bas->setBounds (area.reduced (2)); } bBas.setToggleState (on, J::dontSendNotification); montar(); repaint(); }
inline void PainelCanal::escolher (std::shared_ptr<Insert> i)
{
    if (bas) abrirBasico (false);
    if (i == sel && (ed || grande)) { if (J::Time::getMillisecondCounter() - abriu < 450) return; if (grande) tela.fecharSoJanela (i.get()); largar(); montar(); repaint(); return; }      // clicar de novo fecha
    if (std::find (f->inserts.begin(), f->inserts.end(), i) == f->inserts.end()) return;
    largar(); tela.fecharSoJanela (i.get()); tela.fecharEspelho (i.get()); sel = i; tela.ultimo (f->id) = i;
    if (auto* p = plug (i)->inst.get()) { auto* e = p->createEditorIfNeeded(); if (! e) e = new J::GenericAudioProcessorEditor (*p); ed = std::make_unique<Encaixe> (std::unique_ptr<J::AudioProcessorEditor> (e)); addAndMakeVisible (*ed); encaixar(); abriu = J::Time::getMillisecondCounter();
        if (Fotos::ligado && ! Fotos::arq (plug (i)->desc).existsAsFile()) { J::Component::SafePointer<PainelCanal> s (this); J::Timer::callAfterDelay (1800, [s, i] { if (! s || s->sel != i || ! s->ed) return; auto im = s->ed->foto(); if (! Fotos::vazia (im) && Fotos::guardar (plug (i)->desc, im)) s->repaint(); }); } }
    montar(); botoes();
}
inline void PainelCanal::encaixar()
{
    if (ed && ! area.isEmpty()) ed->caber (area.reduced (2));      // nunca sai da tela: se for grande, encolhe
}
inline void PainelCanal::soltar()
{
    if (! sel || ! ed) return; auto i = sel; largar(); sel = i; grande = true; tela.abrirPlugin (i, U (rotulo (*f).c_str()) + "  |  " + plug (i)->desc.name, faixa.cor()); montar(); botoes(); repaint();
}
inline void PainelCanal::childBoundsChanged (J::Component*) {}
inline void PainelCanal::mover (int de, int para)
{
    auto& v = f->inserts; para = J::jlimit (0, (int) v.size() - 1, para); if (de >= 0 && de < (int) v.size() && de != para) { auto x = v[(size_t) de]; v.erase (v.begin() + de); v.insert (v.begin() + para, x); m.motor.publicar(); m.sujo = true; tela.textos(); } else montar();
}
inline void PainelCanal::passar (int d) { auto& v = f->inserts; if (v.empty()) return; int k = (int) (std::find (v.begin(), v.end(), sel) - v.begin()); if (k >= (int) v.size()) k = 0; escolher (v[(size_t) ((k + d + (int) v.size()) % (int) v.size())]); }
inline void PainelCanal::menuVazio()
{
    J::Component::SafePointer<PainelCanal> s (this); J::PopupMenu p; p.addItem (U ("Colocar plugin…"), [s] { if (s) s->tela.buscarPlugin (s->f); });
    p.addItem (tela.copia.tem ? U ("Colar ") + tela.copia.d.name + " com o ajuste" : U ("Colar plugin copiado"), tela.copia.tem && (int) f->inserts.size() < kInserts, false, [s] { if (! s) return; J::String e; auto i = s->m.inserir (*s->f, s->tela.copia.d, &s->tela.copia.e, e); if (i) { s->tela.textos(); s->escolher (i); } else s->tela.avisar (U ("Não abriu: ") + e, 5000); }); p.showMenuAsync (J::PopupMenu::Options());
}
inline void PainelCanal::botoes()
{
    const bool tem = sel != nullptr, on = tem && plug (sel)->inst; for (auto* b : { &pAnt, &pProx }) b->setVisible (tem); for (auto* b : { &bAB, &bCop, &bCol }) b->setVisible (on); bSep.setVisible (on && ed);
    if (! tem) return; const bool ladoB = plug (sel)->lado == 1; bAB.setButtonText (ladoB ? "Ajuste B" : "Ajuste A"); bAB.setColour (J::TextButton::buttonColourId, ladoB ? Cor::ambar.darker (.3f) : Cor::campo); bCol.setEnabled (tela.copia.tem && tela.copia.d.createIdentifierString() == plug (sel)->desc.createIdentifierString()); repaint();
}
inline void PainelCanal::montar()
{
    if (sel && std::find (f->inserts.begin(), f->inserts.end(), sel) == f->inserts.end()) largar();
    faixa.textos(); ls.clear(); for (int k = 0; k < kInserts; ++k) { auto i = k < (int) f->inserts.size() ? f->inserts[(size_t) k] : nullptr; auto* l = ls.add (new LinhaRack (*this, m, i, faixa.cor(), k)); addAndMakeVisible (l); l->aberto = i && i == sel; }
    resized(); repaint();
}
inline void PainelCanal::medir()
{
    faixa.medir(); double u = 0; int s = 0; for (auto* l : ls) if (l->i) { const float a = l->i->antes.pegar(), b = l->i->depois.pegar(); l->medir (a, b); if (l->i == sel) { ne = std::max ((float) emDb (a), ne - .25f); ns = std::max ((float) emDb (b), ns - .25f); } if (l->i->ativo) { u += l->i->uso; s += plug (l->i)->latencia(); } }
    auto r = "Plugins " + txtMs (m.ms (s)) + "   |   CPU " + J::String (u * 100, 1) + "%   |   " + (f->tipo == Tipo::master ? "Mesa toda, sem a placa " : U ("Da entrada até sair do canal ")) + txtMs (m.ms (m.motor.latenciaDe (f->id))); if (r != resumo) { resumo = r; repaint (topo); }
    J::String z; if (sel) { z = "Entra " + txtDb (ne) + " dB     Sai " + txtDb (ns) + " dB"; if (ne > -60 && ns > -60) z += U ("     Diferença ") + txtDb (ns - ne) + " dB"; z += U ("     Latência ") + txtMs (sel->ativo ? m.ms (plug (sel)->latencia()) : 0) + (sel->compensar ? "" : U (" (sem compensação)")) + "     CPU " + J::String (sel->uso * 100, 1) + "%"; if (ed && ed->zoom() < .995) z += "     Zoom " + J::String (J::roundToInt (ed->zoom() * 100)) + "%"; } if (z != txtNivel) { txtNivel = z; repaint (rodape); }
}
inline void PainelCanal::resized()
{
    auto r = getLocalBounds(); faixa.setBounds (r.removeFromLeft (100)); r.removeFromLeft (10); auto col = r.removeFromLeft (J::jlimit (290, 330, r.getWidth() / 4)); r.removeFromLeft (10); topo = col.removeFromTop (76); auto t = topo.withHeight (32); volta.setBounds (t.removeFromLeft (76)); t.removeFromLeft (5); ant.setBounds (t.removeFromLeft (30)); t.removeFromLeft (3); prox.setBounds (t.removeFromLeft (30)); op.setBounds (t.removeFromRight (74));
    bBas.setBounds (col.removeFromTop (30).withTrimmedBottom (4)); if (bas) bas->setBounds (r.withTrimmedTop (38).withTrimmedBottom (32).reduced (2)); const int h = std::min (88, col.getHeight() / kInserts); for (auto* l : ls) l->setBounds (col.removeFromTop (h));
    auto b = r.removeFromTop (32); r.removeFromTop (6); rodape = r.removeFromBottom (26); r.removeFromBottom (6); for (auto [x, w] : { std::pair<J::TextButton*, int> { &bSep, 116 }, { &bCol, 100 }, { &bCop, 108 }, { &bAB, 78 }, { &pProx, 32 }, { &pAnt, 32 } }) { x->setBounds (b.removeFromRight (w)); b.removeFromRight (5); }
    area = r; encaixar();
}
inline void PainelCanal::paint (J::Graphics& g)
{
    g.setColour (Cor::texto); g.setFont (J::FontOptions (17.f, J::Font::bold)); g.drawText (U (rotulo (*f).c_str()), topo.withTrimmedTop (34).withHeight (22), J::Justification::centredLeft, true); g.setColour (Cor::fraco); g.setFont (J::FontOptions (10.5f)); g.drawFittedText (resumo, topo.withTrimmedTop (55).withHeight (18), J::Justification::centredLeft, 1, .7f);
    auto q = area.toFloat(); g.setGradientFill (J::ColourGradient::vertical (Cor::escuro ? J::Colour (0xff0b0e13) : Cor::medidor, q.getY(), Cor::escuro ? J::Colour (0xff12161c) : Cor::medidor.brighter (.05f), q.getBottom())); g.fillRoundedRectangle (q, 6); g.setColour (J::Colours::black.withAlpha (Cor::escuro ? .7f : .15f)); g.drawRoundedRectangle (q.reduced (.5f), 6, 1);
    g.setColour (Cor::fraco); g.setFont (J::FontOptions (15.f)); if (! ed && ! bas) g.drawFittedText (! sel ? U ("Escolha um plugin no rack, ou clique num espaço vazio para colocar um.") : grande ? plug (sel)->desc.name + U (" está aberto fora. Clique nele no rack para fechar.") : ! plug (sel)->inst ? U ("Este plugin não abriu neste Mac. O ajuste dele está guardado.") : J::String(), area.reduced (30), J::Justification::centred, 3);
    if (bas) { g.setColour (Cor::texto); g.setFont (J::FontOptions (19.f, J::Font::bold)); g.drawText (U ("Básico do canal"), area.withY (0).withHeight (32), J::Justification::centredLeft); g.setColour (Cor::fraco); g.setFont (J::FontOptions (13.f)); g.drawText (U ("Vem antes dos plugins, não soma latência e continua no modo seguro. Arraste os pontos; a roda do mouse muda a largura."), rodape.reduced (10, 0), J::Justification::centredLeft, true); }
    if (! sel) return; g.setColour (Cor::texto); g.setFont (J::FontOptions (19.f, J::Font::bold)); auto n = area.withY (0).withHeight (32).withTrimmedRight (490); g.drawText (plug (sel)->desc.name, n, J::Justification::centredLeft, true);
    g.setColour (Cor::escuro ? J::Colour (0xff080b0f) : Cor::medidor); g.fillRoundedRectangle (rodape.toFloat(), 4); g.setColour (Cor::texto); g.setFont (J::FontOptions (13.f)); g.drawFittedText (txtNivel, rodape.reduced (10, 0), J::Justification::centredLeft, 1, .7f);
}

inline void EnvioUI::mouseUp (const J::MouseEvent& ev)
{
    if (mexeu || ! getLocalBounds().contains (ev.getPosition())) { mexeu = false; return; } auto v = e(); if (! v) { criar(); return; } J::Component::SafePointer<EnvioUI> s (this); auto todos = [s] { if (s) balao (std::make_unique<PainelEnvios> (s->m, s->f), s->getScreenBounds()); }; if (resto()) { todos(); return; } const int id = v->destino;
    if (ev.mods.isPopupMenu() || ev.getLengthOfMousePress() > 500)
    {
        J::PopupMenu p; auto muda = [s, id] (std::function<void (Envio&)> fn) { return [s, id, fn] { if (s) if (auto x = s->m.motor.envio (s->f->id, id, false)) { fn (*x); s->m.sujo = true; s->repaint(); } }; }; p.addItem ("Em 0 dB", muda ([] (Envio& x) { x.nivel = 1.f; })); p.addItem ("Fechar", muda ([] (Envio& x) { x.nivel = 0.f; })); p.addItem (U ("PRE: não segue o fader"), true, v->pre, muda ([] (Envio& x) { x.pre = ! x.pre; }));
        p.addSeparator(); p.addItem (U ("Trocar destino…"), [s] { if (s) s->criar (true); }); p.addItem ("Tirar este envio", [s, id] { if (s) { s->m.motor.tirarEnvio (s->f->id, id); s->m.sujo = true; if (s->mudou) s->mudou(); } }); p.addItem (U ("Ver todos os envios…"), todos); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (this)); return;
    }
    if (auto o = m.motor.achar (id)) { auto c = std::make_unique<PainelEnvios::Linha> (m, f, o); c->setSize (420, 38); balao (std::move (c), getScreenBounds()); }
}
