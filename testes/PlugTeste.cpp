#include <juce_audio_utils/juce_audio_utils.h>
static int cai = [] { if (std::getenv ("PLUG_CRASH")) std::abort(); return 0; }();
struct P : juce::AudioProcessor { juce::AudioParameterFloat* g; juce::AudioParameterChoice *rz, *es; juce::AudioBuffer<float> b; int pos = 0;
 P() : AudioProcessor (BusesProperties().withInput ("I", juce::AudioChannelSet::stereo()).withOutput ("O", juce::AudioChannelSet::stereo()))
 { juce::ignoreUnused (cai); addParameter (g = new juce::AudioParameterFloat ({ "g", 1 }, "Ganho", 0.f, 2.f, 1.f)); addParameter (es = new juce::AudioParameterChoice ({ "e", 1 }, "Scale Type", { "Chromatic", "Major", "Harmonic Minor", "Natural Minor", "Pentatonic Major" }, 0)); addParameter (rz = new juce::AudioParameterChoice ({ "r", 1 }, "Scale Root", { "C", "C#/Db", "D", "D#/Eb", "E", "F", "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B" }, 0)); }
 const juce::String getName() const override { return "PlugTeste"; } void prepareToPlay (double, int) override { b.setSize (2, 100); b.clear(); pos = 0; setLatencySamples (100); } void releaseResources() override {}
 void processBlock (juce::AudioBuffer<float>& x, juce::MidiBuffer&) override { for (int i = 0; i < x.getNumSamples(); ++i) { for (int c = 0; c < 2; ++c) { float t = b.getSample (c, pos); b.setSample (c, pos, x.getSample (c, i) * *g); x.setSample (c, i, t); } pos = (pos + 1) % 100; } }
 bool hasEditor() const override { return true; } juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor (*this); }
 double getTailLengthSeconds() const override { return 0; } bool acceptsMidi() const override { return false; } bool producesMidi() const override { return false; }
 int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram (int) override {} const juce::String getProgramName (int) override { return {}; } void changeProgramName (int, const juce::String&) override {}
 void getStateInformation (juce::MemoryBlock& m) override { float v[3] { *g, (float) es->getIndex(), (float) rz->getIndex() }; m.append (v, 12); } void setStateInformation (const void* d, int n) override { if (n == 12) { auto* v = (const float*) d; *g = v[0]; *es = (int) v[1]; *rz = (int) v[2]; } } };
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new P; }
