// Ajudantes do motor: um por nucleo, com prioridade de audio e no mesmo grupo de trabalho da placa.
#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include "Motor.h"
#if JUCE_MAC
 #include <sys/sysctl.h>
#endif
struct Equipe
{
    struct Um : juce::Thread
    {
        motor::Motor& m; int k; juce::AudioWorkgroup wg; Um (motor::Motor& x, int n, juce::AudioWorkgroup g) : Thread ("audio " + juce::String (n + 2)), m (x), k (n), wg (std::move (g)) {}
        void run() override { juce::WorkgroupToken t; if (wg) wg.join (t); while (! threadShouldExit()) { m.sinais[(size_t) k].esperar(); if (threadShouldExit()) break; const juce::ScopedNoDenormals sem; m.ajudar (k); } }
    };
    motor::Motor& m; std::vector<std::unique_ptr<Um>> v; Equipe (motor::Motor& x) : m (x) {} ~Equipe() { parar(); }
    static int bons() { int n = juce::SystemStats::getNumPhysicalCpus(); 
       #if JUCE_MAC
        int p = 0; size_t t = sizeof (p); if (sysctlbyname ("hw.perflevel0.physicalcpu", &p, &t, nullptr, 0) == 0 && p > 0) n = p;
       #endif
        return std::max (1, n); }
    static int automatico() { return std::clamp (bons() - 2, 0, 3); }      // deixa um nucleo rapido livre para o Mac e a tela
    void parar() { m.ajudantes = 0; for (auto& t : v) t->signalThreadShouldExit(); for (auto& t : v) m.sinais[(size_t) t->k].avisar(); for (auto& t : v) t->stopThread (3000); v.clear(); }
    void comecar (int n, double sr, int bloco, juce::AudioWorkgroup wg)
    {
        parar(); n = std::clamp (n, 0, motor::kAjudantes); for (int i = 0; i < n; ++i) { auto t = std::make_unique<Um> (m, i, wg); const double ms = 1000.0 * bloco / std::max (1.0, sr); if (t->startRealtimeThread (juce::Thread::RealtimeOptions().withPriority (9).withMaximumProcessingTimeMs (ms).withPeriodMs (ms)) || t->startThread (juce::Thread::Priority::highest)) v.push_back (std::move (t)); else break; }
        m.ajudantes = (int) v.size();
    }
};
