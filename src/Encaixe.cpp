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
#endif
