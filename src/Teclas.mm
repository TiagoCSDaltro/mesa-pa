#import <AppKit/AppKit.h>
#include "Teclas.h"
#include <map>
#include <IOKit/ps/IOPowerSources.h>
bool naTomada() { CFTypeRef i = IOPSCopyPowerSourcesInfo(); if (i == nullptr) return true; CFStringRef t = IOPSGetProvidingPowerSourceType (i); const bool b = t != nullptr && CFStringCompare (t, CFSTR (kIOPMBatteryPowerKey), 0) == kCFCompareEqualTo; CFRelease (i); return ! b; }
static id monitorDeTeclas = nil;
static juce::String nomeDaTecla (NSEvent* e)
{
    static const std::map<int, const char*> f { { 122, "F1" }, { 120, "F2" }, { 99, "F3" }, { 118, "F4" }, { 96, "F5" }, { 97, "F6" }, { 98, "F7" }, { 100, "F8" }, { 101, "F9" }, { 109, "F10" }, { 103, "F11" }, { 111, "F12" },
        { 105, "F13" }, { 107, "F14" }, { 113, "F15" }, { 106, "F16" }, { 64, "F17" }, { 79, "F18" }, { 80, "F19" }, { 90, "F20" }, { 49, "Espaco" }, { 36, "Enter" }, { 48, "Tab" }, { 51, "Apagar" }, { 53, "Esc" }, { 123, "Esq" }, { 124, "Dir" }, { 125, "Baixo" }, { 126, "Cima" }, { 76, "Num Enter" } };
    auto i = f.find ((int) e.keyCode); if (i != f.end()) return i->second;
    NSString* s = e.charactersIgnoringModifiers; juce::String t = s != nil ? juce::String::fromUTF8 ([s UTF8String]).toUpperCase() : juce::String();
    return (e.modifierFlags & NSEventModifierFlagNumericPad) != 0 ? "Num " + t : t;
}
void Teclas::ligar (std::function<bool (const Tecla&, bool)> f)
{
    desligar();
    monitorDeTeclas = [[NSEvent addLocalMonitorForEventsMatchingMask: NSEventMaskKeyDown handler: ^NSEvent* (NSEvent* e)
    {
        if ([[[NSApp keyWindow] firstResponder] isKindOfClass: [NSText class]]) return e;             // digitando num plugin
        if ((e.modifierFlags & NSEventModifierFlagCommand) != 0)                                    // Cmd fica com o macOS, menos o desfazer da mesa
        {
            if ([[e.charactersIgnoringModifiers lowercaseString] isEqualToString: @"z"]) { Tecla z; z.cod = 100000; z.nome = (e.modifierFlags & NSEventModifierFlagShift) != 0 ? "Cmd Shift Z" : "Cmd Z"; return f (z, e.isARepeat) ? nil : e; }
            return e;
        }
        Tecla t; t.cod = (int) e.keyCode; t.mods = ((e.modifierFlags & NSEventModifierFlagShift) ? 1 : 0) | ((e.modifierFlags & NSEventModifierFlagControl) ? 2 : 0) | ((e.modifierFlags & NSEventModifierFlagOption) ? 4 : 0);
        t.nome = juce::String (t.mods & 2 ? "Ctrl " : "") + (t.mods & 4 ? "Opt " : "") + (t.mods & 1 ? "Shift " : "") + nomeDaTecla (e);
        return f (t, e.isARepeat) ? nil : e;
    }] retain];
}
void Teclas::desligar() { if (monitorDeTeclas != nil) { [NSEvent removeMonitor: monitorDeTeclas]; [monitorDeTeclas release]; monitorDeTeclas = nil; } }

#include <juce_audio_processors/juce_audio_processors.h>
#include <AudioToolbox/AudioToolbox.h>
namespace tom
{
    float real (juce::AudioPluginInstance& a, juce::AudioProcessorParameter& p)
    {
        auto* c = a.getAudioUnitClient(); const AudioUnit u = c != nullptr ? c->getAudioUnitHandle() : nullptr; const float guardado = p.getValue();
        auto* h = dynamic_cast<juce::HostedAudioProcessorParameter*> (&p); if (u == nullptr || h == nullptr) return guardado; const auto id = (AudioUnitParameterID) h->getParameterID().getLargeIntValue();
        AudioUnitParameterInfo i {}; UInt32 n = sizeof (i); if (AudioUnitGetProperty (u, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global, id, &i, &n) != noErr) return guardado;
        if ((i.flags & kAudioUnitParameterFlag_CFNameRelease) && i.cfNameString) CFRelease (i.cfNameString);
        AudioUnitParameterValue x = 0; if (AudioUnitGetParameter (u, id, kAudioUnitScope_Global, 0, &x) != noErr || i.maxValue <= i.minValue) return guardado; return (x - i.minValue) / (i.maxValue - i.minValue);
    }
}
