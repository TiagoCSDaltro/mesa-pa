#include "Encaixe.h"
#if ! JUCE_MAC
Encaixe::Encaixe (std::unique_ptr<juce::AudioProcessorEditor> e) : ed (std::move (e)) { addAndMakeVisible (*ed); ed->addComponentListener (this); }
Encaixe::~Encaixe() { ed->removeComponentListener (this); removeChildComponent (ed.get()); }
void Encaixe::resized() {}
void Encaixe::componentMovedOrResized (juce::Component&, bool, bool t) { if (t && ! mexendo) caber (onde); }
void Encaixe::caber (juce::Rectangle<int> a)
{
    onde = a; if (a.isEmpty()) return; const juce::ScopedValueSetter<bool> s (mexendo, true); const double w = std::max (1, ed->getWidth()), h = std::max (1, ed->getHeight()); z = juce::jmin (1.0, a.getWidth() / w, a.getHeight() / h);
    ed->setTransform (juce::AffineTransform::scale ((float) z)); ed->setTopLeftPosition (0, 0); setBounds (a.withSizeKeepingCentre ((int) (w * z), (int) (h * z)));
}
juce::String Encaixe::conferir() { return {}; }
juce::Image Encaixe::foto() { return ed->createComponentSnapshot (ed->getLocalBounds()); }
juce::Image Encaixe::fotoDaJanela (void*) { return {}; }
Encaixe::Alvo Encaixe::alvo() { return { nullptr, {}, ed.get() }; }
bool Encaixe::quadro (const Alvo& a, int lm, juce::MemoryBlock& jpg, int& w, int& h)
{
    if (! a.comp) return false; auto im = a.comp->createComponentSnapshot (a.comp->getLocalBounds()); if (! im.isValid()) return false; if (im.getWidth() > lm) im = im.rescaled (lm, im.getHeight() * lm / im.getWidth()); w = im.getWidth(); h = im.getHeight(); juce::MemoryOutputStream o (jpg, false); juce::JPEGImageFormat j; j.setQuality (.7f); return j.writeImageToStream (im.convertedToFormat (juce::Image::RGB), o);
}
void Encaixe::toque (const Alvo& a, double x, double y, int fase)
{
    static juce::Component::SafePointer<juce::Component> c; static juce::Point<float> ini; if (! a.comp) return; const juce::Point<float> p ((float) (x * a.comp->getWidth()), (float) (y * a.comp->getHeight())); if (fase == 0) { c = a.comp->getComponentAt (p.toInt()); ini = p; } if (! c) return;
    auto l = [&] (juce::Point<float> q) { return c->getLocalPoint (a.comp, q); }; const auto t = juce::Time::getCurrentTime(); juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), l (p), juce::ModifierKeys::leftButtonModifier, 1.f, 0, 0, 0, 0, c, c, t, l (ini), t, 1, fase > 0); if (fase == 0) c->mouseDown (e); else if (fase == 1) c->mouseDrag (e); else { c->mouseUp (e); c = nullptr; }
}
#endif
