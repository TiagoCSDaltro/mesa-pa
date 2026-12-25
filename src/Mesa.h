// Estado do programa: motor + placa de som + plugins + sessao em disco. Sem tela.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Motor.h"
using namespace motor;
namespace J = juce;

inline J::File pastaDados()
{
    auto e = J::SystemStats::getEnvironmentVariable ("MESA_DADOS", {});
    auto f = e.isNotEmpty() ? J::File (e)
           : J::File::getSpecialLocation (J::File::userApplicationDataDirectory)
              #if JUCE_MAC
               .getChildFile ("Application Support")
              #endif
               .getChildFile ("Mesa PA");
    f.createDirectory(); return f;
}
inline bool gravarSeguro (const J::XmlElement& x, const J::File& f)   // nunca deixa arquivo pela metade
{
    J::TemporaryFile t (f); return x.writeTo (t.getFile()) && t.overwriteTargetFileWithTemporary();
}

// Plugin AU/VST3 dentro do motor. Sem instancia = plugin ausente: som passa direto e os ajustes ficam guardados.
struct Plugin : Processador
{
    J::PluginDescription desc; J::MemoryBlock estado;
    std::unique_ptr<J::AudioPluginInstance> inst;
    J::AudioBuffer<float> buf; J::MidiBuffer midi; int ent = 0, sai = 0;

    void preparar (double sr, int bloco) override
    {
        if (! inst) return;
        inst->releaseResources();
        auto lay = inst->getBusesLayout();
        for (auto lado : { true, false })
        {
            auto& v = lado ? lay.inputBuses : lay.outputBuses;
            for (int i = 0; i < v.size(); ++i) v.getReference (i) = i == 0 ? J::AudioChannelSet::stereo() : J::AudioChannelSet::disabled();
        }
        if (! inst->setBusesLayout (lay))
        {
            auto so = inst->getBusesLayout();              // alguns nao aceitam desligar o side chain
            if (so.inputBuses.size())  so.inputBuses.getReference (0)  = J::AudioChannelSet::stereo();
            if (so.outputBuses.size()) so.outputBuses.getReference (0) = J::AudioChannelSet::stereo();
            inst->setBusesLayout (so);
        }
        inst->setRateAndBufferSizeDetails (sr, bloco);
        inst->prepareToPlay (sr, bloco);
        ent = inst->getMainBusNumInputChannels(); sai = inst->getMainBusNumOutputChannels();
        buf.setSize (std::max ({ 2, inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels() }), bloco);
        midi.ensureSize (1024);
    }
    void processar (float* l, float* r, int n) override
    {
        if (! inst || ent < 1 || sai < 1) return;
        const J::ScopedTryLock trava (inst->getCallbackLock());
        if (! trava.isLocked() || inst->isSuspended()) return;
        J::AudioBuffer<float> b (buf.getArrayOfWritePointers(), buf.getNumChannels(), n);
        b.clear(); b.copyFrom (0, 0, l, n); if (ent > 1) b.copyFrom (1, 0, r, n);
        midi.clear(); inst->processBlock (b, midi);
        J::FloatVectorOperations::copy (l, b.getReadPointer (0), n);
        J::FloatVectorOperations::copy (r, b.getReadPointer (sai > 1 ? 1 : 0), n);
    }
    int latencia() const override { return inst ? inst->getLatencySamples() : 0; }
    void lerEstado() { if (inst) { estado.reset(); inst->getStateInformation (estado); } }
};
inline Plugin* plug (const std::shared_ptr<Insert>& i) { return static_cast<Plugin*> (i->proc.get()); }

// AutoTrim embutido (mesma conta do AutoTrim do Tiago): trim = alvo - pico medido antes do trim.
struct AutoTrim
{
    enum Estado { nada, ok, silencio, clipou, alcance, fora };
    struct Medida { float pico = 0; double sugerido = 0; Estado estado = nada; };
    static constexpr double limite = 24, mudoDb = -60; static constexpr int duracaoMs = 30000;
    std::map<int, Medida> med; std::map<int, float> desfazer; J::int64 inicio = 0; bool medindo = false;

    static J::int64 agora() { return J::Time::getMillisecondCounter(); }
    void comecar() { med.clear(); inicio = agora(); medindo = true; }
    float progresso() const { return medindo ? J::jlimit (0.f, 1.f, (float) (agora() - inicio) / duracaoMs) : 0.f; }
    void anotar (const Faixa& f, float bruto) { if (medindo) { auto& x = med[f.id]; x.pico = std::max (x.pico, bruto); } }
    void terminar (Motor& m) { medindo = false; for (auto& f : m.faixas) if (f->tipo == Tipo::canal) calcular (*f); }
    void calcular (const Faixa& f)
    {
        auto it = med.find (f.id); if (it == med.end()) return; auto& x = it->second; const double p = J::Decibels::gainToDecibels ((double) x.pico, -120.0);
        x.sugerido = std::round ((f.alvoDb - p) * 10) / 10;
        x.estado = ! f.usarAuto ? fora : p < mudoDb ? silencio : std::abs (x.sugerido) > limite ? alcance : p >= -0.1 ? clipou : ok;
    }
    int aplicar (Motor& m)                              // so muda o som quando o tecnico manda
    {
        desfazer.clear(); int n = 0;
        for (auto& f : m.faixas) { auto it = med.find (f->id); if (it == med.end()) continue; calcular (*f);
            if (it->second.estado == ok || it->second.estado == clipou) { desfazer[f->id] = f->trim; f->trim = (float) J::Decibels::decibelsToGain (it->second.sugerido); n++; } }
        return n;
    }
    void voltar (Motor& m) { for (auto [id, t] : desfazer) if (auto f = m.achar (id)) f->trim = t; desfazer.clear(); }
};

struct CorNome { const char* nome; J::uint32 cor; };
inline const std::vector<CorNome>& paleta()
{
    static const std::vector<CorNome> p { { "Laranja", 0xffe8792b }, { "Vermelho", 0xffd64545 }, { "Rosa", 0xffd9558f }, { "Roxo", 0xff8a5cc7 },
        { "Azul", 0xff3f74d1 }, { "Ciano", 0xff1f9bb3 }, { "Verde", 0xff3c9a5f }, { "Limao", 0xff86a32c }, { "Amarelo", 0xffd3a016 },
        { "Marrom", 0xff96694a }, { "Cinza", 0xff6d7785 }, { "Grafite", 0xff36404d } };
    return p;
}
inline J::Colour corPeloNome (const J::String& nome, Tipo t)
{
    auto s = nome.toLowerCase();
    auto tem = [&] (std::initializer_list<const char*> l) { for (auto* x : l) if (s.contains (J::String::fromUTF8 (x))) return true; return false; };
    auto& p = paleta(); auto c = [&] (int i) { return J::Colour (p[(size_t) i].cor); };
    if (t == Tipo::master) return c (11);
    if (tem ({ "bumbo", "kick", "caixa", "snare", "esteira", "tom", "surdo", "over", "chimbal", "hat", "bater", "drum", "ride", "prato" })) return c (0);
    if (tem ({ "baixo", "bass" })) return c (1);
    if (tem ({ "guit", "gtr" })) return c (6);
    if (tem ({ "viol", "aco", "nylon" })) return c (9);
    if (tem ({ "tecl", "key", "piano", "synth", "pad" })) return c (3);
    if (tem ({ "voz", "vox", "vocal", "back", "ministr", "lead" })) return c (4);
    if (tem ({ "pastor", "fala", "pulpito", "púlpito", "headset", "prega" })) return c (5);
    if (tem ({ "vs", "loop", "click", "track", "midia", "mídia" })) return c (8);
    if (tem ({ "fx", "rev", "delay" })) return c (2);
    return c (10);
}

class Mesa : public J::AudioIODeviceCallback, private J::ChangeListener, private J::Timer
{
public:
    Motor motor; J::AudioDeviceManager placa; J::AudioPluginFormatManager formatos; J::KnownPluginList lista;
    AutoTrim autotrim; std::map<int, J::Colour> cores; J::File arquivo; bool modoSeguro = false, ajustandoPlaca = false, sujo = false;
    std::function<void()> aoMudar;

    Mesa()
    {
        J::addDefaultFormatsToManager (formatos);
        if (auto x = J::parseXML (pastaDados().getChildFile ("plugins.xml"))) lista.recreateFromXml (*x);
        arquivo = pastaDados().getChildFile ("sessao.xml");
        if (arquivo.existsAsFile() && ! valida (arquivo)) arquivo.moveFileTo (pastaDados().getNonexistentChildFile ("sessao-versao-antiga", ".xml"));
        consoleNovo (true);
    }
    ~Mesa() override { stopTimer(); placa.removeChangeListener (this); placa.removeAudioCallback (this); placa.closeAudioDevice(); }

    void abrirPlaca()
    {
        if (auto x = J::parseXML (pastaDados().getChildFile ("placa.xml")))
        { desejada = x->getStringAttribute ("audioOutputDeviceName"); placa.initialise (256, 256, x.get(), false); }
        // sem placa escolhida nao abre nada: evita microfonia com microfone e alto-falante do Mac
        placa.addAudioCallback (this); placa.addChangeListener (this); startTimer (2000);
    }
    J::String placaAtual() const { auto* d = placa.getCurrentAudioDevice(); return d ? d->getName() : J::String(); }
    bool placaCerta() const { return certa; }

    // -------- plugins --------
    std::shared_ptr<Insert> inserir (Faixa& f, const J::PluginDescription& d, const J::MemoryBlock* estado, J::String& erro)
    {
        auto p = std::make_unique<Plugin>(); p->desc = d;
        if (estado) p->estado = *estado;
        if (! modoSeguro) p->inst = formatos.createPluginInstance (d, motor.taxa(), 512, erro);
        if (p->inst && estado && estado->getSize()) p->inst->setStateInformation (estado->getData(), (int) estado->getSize());
        if (! p->inst && ! estado) return {};
        auto* bruto = p.get(); auto i = motor.inserir (f, std::move (p));
        if (! estado) bruto->lerEstado();
        sujo = true; return i;
    }

    // -------- console: 64 canais, 16 grupos, 8 FX, 6 matrizes, 10 DCAs --------
    struct Pagina { J::String nome; std::vector<int> ids; };
    std::vector<Pagina> paginas; int pagina = 0;                     // paginas montadas pelo tecnico

    void consoleNovo (bool modelo)
    {
        motor.segurar (true); motor.limpar(); cores.clear(); autotrim = {}; paginas.clear(); pagina = 0;
        auto cria = [&] (Tipo t, int id, const J::String& n) { auto f = motor.adicionar (t, n.toStdString(), id); cores[id] = corPeloNome (n, t); return f; };
        for (int i = 1; i <= 64; ++i) cria (Tipo::canal, i, "CH " + J::String (i))->fader = 0.f;      // canal nasce fechado
        for (int i = 1; i <= 16; ++i) cria (Tipo::bus, 100 + i, "GRP " + J::String (i));
        for (int i = 1; i <= 8; ++i)  cria (Tipo::fx, 200 + i, "FX " + J::String (i));
        for (int i = 1; i <= 6; ++i)  cria (Tipo::matriz, 300 + i, "MTX " + J::String (i));
        cores[0] = corPeloNome ({}, Tipo::master); for (auto& d : motor.dca) cores[d->id] = corPeloNome ({}, Tipo::canal);
        if (modelo) modeloBanda();
        motor.segurar (false); sujo = true;
    }
    void nomear (int id, const char* n, int cor = -1)
    { if (auto f = motor.achar (id)) { f->nome = n; cores[id] = cor >= 0 ? J::Colour (paleta()[(size_t) cor].cor) : corPeloNome (J::String::fromUTF8 (n), f->tipo); } }
    void modeloBanda()
    {
        nomear (101, "CAIXA"); nomear (102, "BATERIA"); nomear (103, "BAT PARAL", 0); nomear (104, "BAIXO"); nomear (105, "VIOLÃO", 9); nomear (106, "GUITARRAS"); nomear (107, "TECLAS", 3); nomear (108, "VS"); nomear (109, "VOZES", 4); nomear (110, "VOZ PARAL", 4);
        nomear (201, "Rev Voz"); nomear (202, "Delay Voz"); nomear (203, "Rev Caixa"); nomear (204, "Rev Tons");
        for (int g : { 101, 103 }) motor.definirSaida (g, 102);
        motor.definirSaida (110, 109); motor.achar (103)->fader = 0.f; motor.achar (110)->fader = 0.f;      // paralelas comecam fechadas
        struct C { int id; const char* n; int g, dca; };
        for (auto& c : std::vector<C> { { 1, "Bumbo", 102, 0 }, { 2, "Caixa Cima", 101, 0 }, { 3, "Esteira", 101, 0 }, { 4, "Chimbal", 102, 0 }, { 5, "Tom 1", 102, 0 }, { 6, "Tom 2", 102, 0 }, { 7, "Surdo", 102, 0 }, { 8, "Over E", 102, 0 }, { 9, "Over D", 102, 0 },
            { 17, "Baixo", 104, 1 }, { 18, "Violão", 105, 1 }, { 19, "Guitarra 1", 106, 1 }, { 20, "Guitarra 2", 106, 1 }, { 21, "Teclado", 107, 1 }, { 22, "VS", 108, 1 },
            { 33, "Ministro", 109, 2 }, { 34, "Vox 1", 109, 2 }, { 35, "Vox 2", 109, 2 }, { 36, "Vox 3", 109, 2 }, { 37, "Pastor", 0, 3 } })
        {
            nomear (c.id, c.n); auto f = motor.achar (c.id); motor.definirSaida (c.id, c.g); motor.definirEntrada (*f, c.id - 1); f->dcas = 1u << c.dca;
            if (c.g == 101 || c.g == 102) motor.envio (c.id, 103, true)->nivel = 1.f;
            if (c.g == 109) motor.envio (c.id, 110, true)->nivel = 1.f;
        }
        motor.achar (8)->pan = -.7f; motor.achar (9)->pan = .7f;
        nomear (401, "BATERIA", 0); nomear (402, "BANDA", 6); nomear (403, "VOZES", 4); nomear (404, "PASTOR", 5); nomear (405, "EFEITOS", 2);
        for (int f = 201; f <= 204; ++f) motor.achar (f)->dcas = 1u << 4;
        paginas = { { "Bateria", { 1, 2, 3, 4, 5, 6, 7, 8, 9, 101, 103, 102, 203, 204 } }, { "Banda", { 17, 18, 19, 20, 21, 22, 104, 105, 106, 107, 108 } }, { "Vozes", { 33, 34, 35, 36, 37, 109, 110, 201, 202 } }, { "Show", { 401, 402, 403, 404, 405, 102, 104, 106, 107, 109, 37, 201, 202 } } };
    }

    // -------- sessao --------
    std::vector<FaixaPtr> todas() const { auto v = motor.faixas; v.push_back (motor.master); for (auto& d : motor.dca) v.push_back (d); return v; }
    std::unique_ptr<J::XmlElement> paraXml() const
    {
        auto x = std::make_unique<J::XmlElement> ("MESA"); x->setAttribute ("versao", 2); x->setAttribute ("pagina", pagina);
        for (auto& f : todas())
        {
            auto* e = x->createNewChildElement ("FAIXA");
            e->setAttribute ("id", f->id); e->setAttribute ("tipo", (int) f->tipo); e->setAttribute ("nome", J::String::fromUTF8 (f->nome.c_str()));
            e->setAttribute ("saida", f->saida); e->setAttribute ("fis", f->saidaFis.load()); e->setAttribute ("cor", cores.count (f->id) ? cores.at (f->id).toString() : "ff6d7785"); e->setAttribute ("dcas", (int) f->dcas.load());
            e->setAttribute ("trim", f->trim.load()); e->setAttribute ("fader", f->fader.load()); e->setAttribute ("pan", f->pan.load());
            e->setAttribute ("mudo", f->mudo.load()); e->setAttribute ("fase", f->fase.load()); e->setAttribute ("alvo", f->alvoDb.load()); e->setAttribute ("auto", f->usarAuto.load()); e->setAttribute ("eL", f->entradaL.load()); e->setAttribute ("eR", f->entradaR.load());
            for (auto& v : f->envios) { auto* p = e->createNewChildElement ("ENVIO"); p->setAttribute ("para", v->destino); p->setAttribute ("nivel", v->nivel.load()); p->setAttribute ("pre", v->pre.load()); }
            for (auto& i : f->inserts)
            {
                auto* p = e->createNewChildElement ("INSERT"); p->setAttribute ("ligado", i->ligado.load());
                p->setAttribute ("estado", plug (i)->estado.toBase64Encoding()); p->addChildElement (plug (i)->desc.createXml().release());
            }
        }
        for (auto& pg : paginas) { auto* e = x->createNewChildElement ("PAGINA"); e->setAttribute ("nome", pg.nome); J::StringArray s; for (int i : pg.ids) s.add (J::String (i)); e->setAttribute ("ids", s.joinIntoString (" ")); }
        return x;
    }
    bool salvar (bool comPlugins)
    {
        if (comPlugins) paraTodos ([] (auto& i) { plug (i)->lerEstado(); });
        if (comPlugins && arquivo.existsAsFile()) arquivo.copyFileTo (arquivo.withFileExtension ("anterior.xml"));
        const bool ok = gravarSeguro (*paraXml(), arquivo); if (ok) sujo = false; return ok;
    }
    static bool valida (const J::File& arq) { auto x = J::parseXML (arq); return x && x->hasTagName ("MESA") && x->getIntAttribute ("versao") == 2; }
    J::StringArray abrir (const J::File& arq)               // devolve plugins que nao carregaram
    {
        J::StringArray faltam; if (! valida (arq)) { faltam.add (J::String::fromUTF8 ("arquivo de sessão inválido")); return faltam; }
        auto x = J::parseXML (arq); consoleNovo (false); motor.segurar (true); pagina = x->getIntAttribute ("pagina");
        std::vector<J::XmlElement*> es; for (auto* e : x->getChildWithTagNameIterator ("FAIXA")) es.push_back (e);
        for (auto* e : es)
        {
            auto f = motor.achar (e->getIntAttribute ("id")); if (! f) continue;
            f->nome = e->getStringAttribute ("nome").toStdString(); cores[f->id] = J::Colour::fromString (e->getStringAttribute ("cor")); f->dcas = (unsigned) e->getIntAttribute ("dcas"); f->saidaFis = e->getIntAttribute ("fis", -1);
            f->trim = (float) e->getDoubleAttribute ("trim", 1); f->fader = (float) e->getDoubleAttribute ("fader", 1); f->pan = (float) e->getDoubleAttribute ("pan");
            f->mudo = e->getBoolAttribute ("mudo"); f->fase = e->getBoolAttribute ("fase"); f->alvoDb = (float) e->getDoubleAttribute ("alvo", -12); f->usarAuto = e->getBoolAttribute ("auto", true); f->entradaL = e->getIntAttribute ("eL", -1); f->entradaR = e->getIntAttribute ("eR", -1);
            if (f->tipo == Tipo::canal || f->tipo == Tipo::bus || f->tipo == Tipo::fx) f->saida = -1;       // solta tudo antes de religar
            for (auto* p : e->getChildWithTagNameIterator ("INSERT"))
            {
                J::PluginDescription d; if (auto* c = p->getFirstChildElement()) d.loadFromXml (*c);
                J::MemoryBlock m; m.fromBase64Encoding (p->getStringAttribute ("estado")); J::String erro;
                if (auto i = inserir (*f, d, &m, erro)) { i->ligado = p->getBoolAttribute ("ligado", true); if (! plug (i)->inst) faltam.add (d.name); }
            }
        }
        for (auto* e : es)
        {
            const int id = e->getIntAttribute ("id"); motor.definirSaida (id, e->getIntAttribute ("saida"));
            for (auto* p : e->getChildWithTagNameIterator ("ENVIO")) if (auto v = motor.envio (id, p->getIntAttribute ("para"), true)) { v->nivel = (float) p->getDoubleAttribute ("nivel"); v->pre = p->getBoolAttribute ("pre"); }
        }
        for (auto* e : x->getChildWithTagNameIterator ("PAGINA")) { Pagina p { e->getStringAttribute ("nome"), {} }; for (auto& t : J::StringArray::fromTokens (e->getStringAttribute ("ids"), false)) if (motor.achar (t.getIntValue())) p.ids.push_back (t.getIntValue()); paginas.push_back (p); }
        motor.segurar (false); sujo = false; return faltam;
    }
    void lerNiveis()                                        // todos os canais, inclusive os fora da tela
    {
        const auto t = J::Time::getMillisecondCounter();
        for (auto& f : motor.faixas)
        {
            for (int i = 0; i < 2; ++i) { f->vis[i] = f->entrada[i].pegar(); f->vis[2 + i] = f->saidaM[i].pegar(); }
            if (f->tipo != Tipo::canal) continue;
            autotrim.anotar (*f, f->bruto.pegar()); const float e = std::max (f->vis[0], f->vis[1]); if (e >= f->seg || t - f->tSeg > 8000) { f->seg = e; f->tSeg = t; }
        }
        auto& f = *motor.master; for (int i = 0; i < 2; ++i) { f.vis[i] = f.entrada[i].pegar(); f.vis[2 + i] = f.saidaM[i].pegar(); }
    }
    template <class F> void paraTodos (F fn) { for (auto& f : motor.faixas) for (auto& i : f->inserts) fn (i); for (auto& i : motor.master->inserts) fn (i); }

    double latenciaMs() const
    {
        auto* d = placa.getCurrentAudioDevice(); if (! d) return 0;
        return 1000.0 * (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples() + motor.latenciaPlugins()) / d->getCurrentSampleRate();
    }
    int falhasDeAudio() const { return std::max (0, placa.getXRunCount()); }

    // -------- audio --------
    void audioDeviceAboutToStart (J::AudioIODevice* d) override
    {
        int k = 0; auto a = d->getActiveInputChannels(); for (int c = 0; c <= a.getHighestBit() && k < 256; ++c) if (a[c]) mapaE[(size_t) k++] = c; nE = k;
        k = 0; auto b = d->getActiveOutputChannels(); for (int c = 0; c <= b.getHighestBit() && k < 256; ++c) if (b[c]) mapaS[(size_t) k++] = c; nS = k;
        if (ajustandoPlaca) desejada = d->getName();
        certa = desejada.isNotEmpty() && d->getName().contains (desejada);
        motor.preparar (d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples());
    }
    void audioDeviceStopped() override {}
    void audioDeviceIOCallbackWithContext (const float* const* in, int ni, float* const* out, int no, int n, const J::AudioIODeviceCallbackContext&) override
    {
        const J::ScopedNoDenormals sem;
        for (int c = 0; c < no; ++c) if (out[c]) J::FloatVectorOperations::clear (out[c], n);
        if (! certa) return;                               // caiu para outra placa: silencio, nunca microfonia
        const float* e[256] {}; for (int k = 0; k < std::min (ni, nE); ++k) if (mapaE[(size_t) k] < 256) e[mapaE[(size_t) k]] = in[k];
        float* s[256] {}; for (int k = 0; k < std::min (no, nS); ++k) if (mapaS[(size_t) k] < 256) s[mapaS[(size_t) k]] = out[k];
        motor.processar (e, 256, s, 256, n);
    }

private:
    void changeListenerCallback (J::ChangeBroadcaster*) override
    {
        if (ajustandoPlaca && placa.getCurrentAudioDevice()) desejada = placa.getAudioDeviceSetup().outputDeviceName;
        if (placa.getCurrentAudioDevice() && certa) if (auto x = placa.createStateXml()) gravarSeguro (*x, pastaDados().getChildFile ("placa.xml"));
        if (aoMudar) aoMudar();
    }
    void timerCallback() override
    {
        motor.recolher();
        int soma = 0; paraTodos ([&] (auto& i) { soma = soma * 31 + i->proc->latencia(); });
        if (soma != ultimaLat) { ultimaLat = soma; motor.publicar(); }      // plugin mudou de latencia
        if (sujo) salvar (false);
        auto* d = placa.getCurrentAudioDevice();
        if (! ajustandoPlaca && desejada.isNotEmpty() && (d == nullptr || ! d->isPlaying() || ! certa))
            for (auto* t : placa.getAvailableDeviceTypes())                 // a placa voltou? reabre sozinho
            {
                t->scanForDevices();
                if (t->getDeviceNames (false).contains (desejada))
                { if (auto x = J::parseXML (pastaDados().getChildFile ("placa.xml"))) placa.initialise (256, 256, x.get(), false); break; }
            }
    }
    std::array<int, 256> mapaE {}, mapaS {}; int nE = 0, nS = 0, ultimaLat = 0; J::String desejada; std::atomic<bool> certa { false };
};
