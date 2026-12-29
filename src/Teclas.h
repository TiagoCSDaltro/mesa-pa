// Teclas de atalho. No Mac escuta o programa inteiro, mesmo com um plugin aberto na frente.
#pragma once
#include <juce_core/juce_core.h>
#include <functional>
struct Tecla
{
    int cod = -1, mods = 0; juce::String nome;                       // mods: 1 shift, 2 control, 4 option
    bool vale() const { return cod >= 0; }
    bool operator== (const Tecla& o) const { return cod == o.cod && mods == o.mods; }
};
#if JUCE_MAC
bool naTomada();                                       // falso = o Mac esta na bateria
#else
inline bool naTomada() { return ! juce::SystemStats::getEnvironmentVariable ("MESA_BATERIA", {}).isNotEmpty(); }
#endif
namespace Teclas { void ligar (std::function<bool (const Tecla&, bool repetida)>); void desligar(); }
