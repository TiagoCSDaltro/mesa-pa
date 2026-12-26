// Moldura que mostra a tela de um plugin sempre dentro de uma area. Se nao couber, encolhe com o zoom do proprio macOS (o mouse continua certo).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
class Encaixe : public juce::Component, juce::ComponentListener
{
public:
    explicit Encaixe (std::unique_ptr<juce::AudioProcessorEditor>); ~Encaixe() override;
    void caber (juce::Rectangle<int> area); double zoom() const { return z; } juce::AudioProcessorEditor* editor() const { return ed.get(); } juce::Image foto(); juce::String conferir();      // vazio = mouse e tamanho certos (usado no teste do Mac)
    // Espelho no iPad: um quadro da tela do plugin em JPEG e os toques de volta. 'O ponto vai de 0 a 1 dentro da parte.
    struct Alvo { void* view = nullptr; juce::Rectangle<int> parte; juce::Component* comp = nullptr; }; Alvo alvo();
    static bool quadro (const Alvo&, int larguraMax, juce::MemoryBlock& jpg, int& w, int& h); static void toque (const Alvo&, double x, double y, int fase);      // fase: 0 encosta, 1 arrasta, 2 solta
    static juce::Image fotoDaJanela (void* view);            // so a nossa propria janela: nao pede permissao de gravar a tela
private:
    void componentMovedOrResized (juce::Component&, bool, bool) override; void resized() override;
    std::unique_ptr<juce::AudioProcessorEditor> ed; double z = 1; juce::Rectangle<int> onde; bool mexendo = false;
   #if JUCE_MAC
    juce::NSViewComponent nativa; void* rolo = nullptr; void* folha = nullptr;
   #endif
};
