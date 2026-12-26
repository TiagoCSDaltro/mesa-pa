// So para os testes no Linux: uma placa de som de mentira, que some quando o arquivo "placa-ligada" e apagado.
#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
struct PlacaFalsa : juce::AudioIODevice, juce::Thread
{
    juce::File sinal; juce::AudioIODeviceCallback* cb = nullptr; bool aberta = false, tocando = false; double sr = 48000; int bl = 64; juce::BigInteger in, out;
    PlacaFalsa (juce::File f, juce::String n) : AudioIODevice (n, "Teste"), Thread ("placa"), sinal (f) {}
    ~PlacaFalsa() override { close(); }
    juce::StringArray nomes (const char* p) { juce::StringArray s; for (int i = 1; i <= 32; ++i) s.add (p + juce::String (i)); return s; }
    juce::StringArray getOutputChannelNames() override { return nomes ("Sai "); } juce::StringArray getInputChannelNames() override { return nomes ("Ent "); }
    juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; } juce::Array<int> getAvailableBufferSizes() override { return { 64, 128, 256 }; } int getDefaultBufferSize() override { return 64; }
    juce::String open (const juce::BigInteger& i, const juce::BigInteger& o, double, int b) override { close(); in = i; out = o; if (b > 0) bl = b; aberta = sinal.existsAsFile(); return aberta ? juce::String() : juce::String ("sumiu"); }
    void close() override { stop(); aberta = false; } bool isOpen() override { return aberta; }
    void start (juce::AudioIODeviceCallback* c) override { if (! aberta) return; cb = c; if (cb) cb->audioDeviceAboutToStart (this); tocando = true; startThread (Priority::highest); }
    void stop() override { stopThread (3000); if (cb && tocando) cb->audioDeviceStopped(); tocando = false; cb = nullptr; }
    bool isPlaying() override { return tocando && isThreadRunning(); } juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return bl; } double getCurrentSampleRate() override { return sr; } int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return out; } juce::BigInteger getActiveInputChannels() const override { return in; } int getOutputLatencyInSamples() override { return 64; } int getInputLatencyInSamples() override { return 64; }
    void run() override
    {
        const int ni = in.countNumberOfSetBits(), no = out.countNumberOfSetBits(); juce::AudioBuffer<float> a (std::max (1, ni), bl), b (std::max (1, no), bl); double fase = 0; auto prox = juce::Time::getMillisecondCounterHiRes(); auto nivel = sinal.getSiblingFile ("placa-nivel"); int k = 0; float pico = 0;
        while (! threadShouldExit())
        {
            for (int i = 0; i < bl; ++i) { fase += 220.0 / sr; for (int c = 0; c < ni; ++c) a.setSample (c, i, .1f * (float) std::sin (6.283185 * fase * (c % 5 + 1))); }
            cb->audioDeviceIOCallbackWithContext (a.getArrayOfReadPointers(), ni, b.getArrayOfWritePointers(), no, bl, {}); if (no) pico = std::max (pico, b.getMagnitude (0, 0, bl)); if (++k % 150 == 0) { nivel.replaceWithText (juce::String (pico, 5)); pico = 0; if (! sinal.existsAsFile()) break; }
            prox += 1000.0 * bl / sr; const double d = prox - juce::Time::getMillisecondCounterHiRes(); if (d > 0) usleep ((useconds_t) (d * 1000)); else if (d < -200) prox -= d;
        }
    }
};
struct TipoFalso : juce::AudioIODeviceType
{
    juce::File s; juce::StringArray n; TipoFalso (juce::File f) : AudioIODeviceType ("Teste"), s (f) {}
    void scanForDevices() override { n.clear(); if (s.existsAsFile()) n.add ("PLACA TESTE"); n.add ("OUTRA PLACA"); } juce::StringArray getDeviceNames (bool) const override { return n; } int getDefaultDeviceIndex (bool) const override { return n.size() - 1; } int getIndexOfDevice (juce::AudioIODevice* d, bool) const override { return d ? n.indexOf (d->getName()) : -1; } bool hasSeparateInputsAndOutputs() const override { return false; }
    juce::AudioIODevice* createDevice (const juce::String& o, const juce::String& i) override { const auto q = o.isNotEmpty() ? o : i; if (! n.contains (q)) return nullptr; return new PlacaFalsa (q == "PLACA TESTE" ? s : juce::File ("/etc/hostname"), q); }
};
