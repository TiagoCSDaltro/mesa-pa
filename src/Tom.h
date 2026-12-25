#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Tom do afinador: acha no plugin os parametros de nota e de escala lendo o texto que ele mesmo mostra ("A", "Major"...).
// Tom: 0 = cromatico, 1 a 12 = maior de Do a Si, 13 a 24 = menor de Do a Si, 100 = gravado do proprio afinador.
namespace tom
{
   #if JUCE_MAC
    float real (juce::AudioPluginInstance&, juce::AudioProcessorParameter&);      // pergunta ao Audio Unit, sem confiar na copia guardada (Teclas.mm)
   #else
    inline float real (juce::AudioPluginInstance&, juce::AudioProcessorParameter& p) { return p.getValue(); }
   #endif
    inline int nota (juce::String s)
    {
        s = s.trim().toUpperCase().replace (juce::String::fromUTF8 ("♯"), "#").replace (juce::String::fromUTF8 ("♭"), "b").replace (" SHARP", "#").replace (" FLAT", "b"); if (s.isEmpty()) return -1;
        const int l = juce::String ("C D EF G A B").indexOfChar (s[0]); if (l < 0 || s[0] == ' ') return -1; int k = 1, n = l; if (s[1] == '#') { ++n; k = 2; } else if (s[1] == 'b' || (s[1] == 'B')) { --n; k = 2; }
        const auto d = s[k]; return d == 0 || d == ' ' || d == '/' || d == '(' || d == '|' || d == '-' ? (n + 12) % 12 : -1;
    }
    inline int escala (juce::String s)                  // 0 cromatica, 1 maior, 2 menor natural
    {
        s = s.trim().toLowerCase(); if (s.startsWith ("chrom")) return 0; for (auto* p : { "harm", "melod", "pent", "blues", "maj7", "min7" }) if (s.contains (p)) return -1;
        return s == "major" || s == "maj" || s == "ionian" || s == "major (ionian)" ? 1 : s == "minor" || s == "min" || s == "natural minor" || s == "minor natural" || s == "nat minor" || s == "nat. minor" || s == "minor (natural)" || s == "aeolian" || s == "natural min" ? 2 : -1;
    }
    struct Mapa
    {
        juce::AudioProcessorParameter *raiz = nullptr, *esc = nullptr; std::array<float, 12> notas; std::array<float, 3> tipos; bool lido = false; float vr = -1, ve = -1; int agora = -1;
        static juce::String txt (juce::AudioProcessorParameter& p, float v) { return p.getText (v, 64); }
        template <size_t N> static int colher (juce::AudioProcessorParameter& p, std::array<float, N>& v, int (*f) (juce::String))
        {
            v.fill (-1.f); const int s = p.getNumSteps(); auto varre = [&] (int n)      // guarda o meio do trecho em que o texto e o mesmo
            { int ant = -1, ini = 0; for (int i = 0; i <= n; ++i) { const int q = i < n ? f (txt (p, (float) i / (float) (n - 1))) : -1; if (q == ant) continue; if (ant >= 0 && v[(size_t) ant] < 0) v[(size_t) ant] = (float) (ini + i - 1) * .5f / (float) (n - 1); ant = q; ini = i; } };
            if (s > 1 && s <= 128) varre (s); int c = 0; for (float x : v) c += x >= 0; if (c >= 2) return c; v.fill (-1.f); varre (481); c = 0; for (float x : v) c += x >= 0; return c;
        }
        void ler (juce::AudioProcessor& a)
        {
            if (lido) return; lido = true; notas.fill (-1.f); tipos.fill (-1.f); juce::AudioProcessorParameter *nr = nullptr, *ne = nullptr;
            for (auto* p : a.getParameters())
            {
                const auto n = p->getName (128).toLowerCase(); const bool e = n.contains ("scale"), r = n.contains ("root") || n.contains ("key") || n.contains ("tonic"); if (! e && ! r) continue;
                if (! raiz) { std::array<float, 12> v; if (colher (*p, v, nota) == 12) { raiz = p; notas = v; continue; } }
                if (! esc) { std::array<float, 3> v; if (colher (*p, v, escala) >= 2) { esc = p; tipos = v; continue; } }
                if (n.contains ("root") && ! nr) nr = p; else if (e && ! n.contains ("root") && ! ne) ne = p;
            }
            if (! raiz) raiz = nr; if (! esc) esc = ne; if (! raiz || ! esc) raiz = esc = nullptr;
        }
        bool afinador() const { return raiz && esc; }
        bool pode (int t) const { return afinador() && (t == 0 ? tipos[0] >= 0 : t <= 12 ? tipos[1] >= 0 && notas[(size_t) t - 1] >= 0 : t <= 24 && tipos[2] >= 0 && notas[(size_t) t - 13] >= 0); }
        void por (int t) { esc->setValue (tipos[(size_t) (t == 0 ? 0 : t <= 12 ? 1 : 2)]); if (t) raiz->setValue (notas[(size_t) ((t - 1) % 12)]); }      // a escala vem antes: no cromatico a nota fica travada
        int ver()                                       // em que tom esta; -1 = outra escala
        {
            if (! afinador()) return -1; const float r = raiz->getValue(), e = esc->getValue(); if (r == vr && e == ve) return agora; vr = r; ve = e; const int q = escala (txt (*esc, e)), n = nota (txt (*raiz, r)); return agora = q == 0 ? 0 : q < 0 || n < 0 ? -1 : (q == 1 ? 1 : 13) + n;
        }
        juce::String texto() const { return afinador() ? txt (*raiz, raiz->getValue()).trim() + " " + txt (*esc, esc->getValue()).trim() : juce::String(); }
    };
    inline juce::String nome (int t, bool curto)
    {
        if (t == 0) return juce::String::fromUTF8 ("Cromático"); if (t < 0 || t > 24) return "Gravado"; static const char* pt[] { "Dó", "Dó#", "Ré", "Mib", "Mi", "Fá", "Fá#", "Sol", "Láb", "Lá", "Sib", "Si" }; static const char* en[] { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        const int n = (t - 1) % 12; const bool me = t > 12; const auto s = juce::String::fromUTF8 (pt[n]); return curto ? s + (me ? " menor" : "") : s + (me ? " menor   (" : " maior   (") + en[n] + (me ? "m)" : ")");
    }
}
