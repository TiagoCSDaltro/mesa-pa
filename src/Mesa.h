// Estado do programa: motor + placa de som + plugins + sessao em disco. Sem tela.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Motor.h"
#include <set>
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
    J::MemoryBlock ab[2]; int lado = 0;                              // comparacao A/B (so enquanto aberto)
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
    void porEstado (const J::MemoryBlock& b) { if (inst && b.getSize()) { inst->setStateInformation (b.getData(), (int) b.getSize()); lerEstado(); } }
    void trocarAB() { lerEstado(); ab[lado] = estado; lado ^= 1; if (ab[lado].getSize()) porEstado (ab[lado]); }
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

// ---------- tema: tudo sai de uma cor de fundo ----------
namespace Cor
{
    inline J::Colour fundo, cartao, linha, texto, fraco, campo, trilho, medidor, fosco, risco, menuSel, capa, aba, neutro; inline bool escuro = false;
    inline const J::Colour verde { 0xff35a765 }, ambar { 0xffe0a21b }, verm { 0xffd8403a }, destaque { 0xff2f9fe0 }, baseClaro { 0xffe9ecf0 }, baseEscuro { 0xff151a21 };
    inline void aplicar (J::Colour b)
    {
        fundo = b.withAlpha (1.f); escuro = b.getPerceivedBrightness() < .5f; auto br = [&] (float t) { return fundo.interpolatedWith (J::Colours::white, t); }; auto pr = [&] (float t) { return fundo.interpolatedWith (J::Colours::black, t); };
        const J::Colour azul (0xff3f74d1); texto = J::Colour (escuro ? 0xffe9edf2 : 0xff222b36); menuSel = fundo.interpolatedWith (azul, escuro ? .4f : .15f);
        if (escuro) { cartao = br (.07f); linha = br (.2f); campo = br (.13f); trilho = br (.27f); medidor = br (.15f); fosco = br (.42f); risco = br (.3f); fraco = br (.62f); capa = J::Colour (0xffdfe4ea); aba = br (.32f); neutro = br (.3f); }
        else        { cartao = br (.85f); linha = pr (.1f); campo = br (.5f); trilho = pr (.14f); medidor = pr (.06f); fosco = pr (.27f); risco = pr (.17f); fraco = pr (.52f); capa = J::Colours::white; aba = J::Colour (0xff36404d); neutro = pr (.42f); }
    }
    inline J::File arquivo() { return pastaDados().getChildFile ("tema.txt"); }
    inline void carregar() { auto t = arquivo().loadFileAsString().trim(); aplicar (t.isEmpty() ? baseEscuro : J::Colour::fromString (t)); }
    inline void guardar (J::Colour b) { aplicar (b); arquivo().replaceWithText (fundo.toString()); }
}

struct CorNome { const char* nome; J::uint32 cor; };
inline const std::vector<CorNome>& paleta()
{
    static const std::vector<CorNome> p { { "Laranja", 0xffe8792b }, { "Vermelho", 0xffd64545 }, { "Rosa", 0xffd9558f }, { "Roxo", 0xff8a5cc7 },
        { "Azul", 0xff3f74d1 }, { "Ciano", 0xff1f9bb3 }, { "Verde", 0xff3c9a5f }, { "Limao", 0xff86a32c }, { "Amarelo", 0xffd3a016 },
        { "Marrom", 0xff96694a }, { "Cinza", 0xff6d7785 }, { "Grafite", 0xff36404d } };
    return p;
}
inline std::string rotulo (const Faixa& f)            // sem nome dado pelo usuario: mostra so o numero
{
    if (! f.nome.empty()) return f.nome;
    const char* p[] { "", "G", "P.A.", "FX", "M", "DCA" }; const int base[] { 0, 100, 0, 200, 300, 400 };
    return f.tipo == Tipo::master ? std::string ("P.A.") : p[(int) f.tipo] + std::to_string (f.id - base[(int) f.tipo]);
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
        if (auto x = J::parseXML (arquivo)) if (! x->hasAttribute ("cru")) { arquivo.moveFileTo (antiga()); }      // sessao com os nomes de exemplo das primeiras versoes
        consoleNovo();
    }
    ~Mesa() override { stopTimer(); placa.removeChangeListener (this); placa.removeAudioCallback (this); placa.closeAudioDevice(); }

    static J::File antiga() { return pastaDados().getChildFile ("sessao-de-exemplo.mesapa"); }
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

    // Tudo cru: sem nome, sem cor, sem entrada, canais com o fader fechado.
    void consoleNovo()
    {
        motor.segurar (true); motor.limpar(); cores.clear(); autotrim = {}; paginas.clear(); pagina = 0; for (auto& d : motor.dca) { d->nome.clear(); d->oculta = false; } motor.master->nome.clear();
        paginas = { { "Show", {} } }; for (auto& d : motor.dca) paginas[0].ids.push_back (d->id);
        for (int i = 1; i <= 64; ++i) motor.adicionar (Tipo::canal, {}, i)->fader = 0.f;
        for (int i = 1; i <= 16; ++i) motor.adicionar (Tipo::bus, {}, 100 + i);
        for (int i = 1; i <= 8; ++i)  motor.adicionar (Tipo::fx, {}, 200 + i);
        for (int i = 1; i <= 6; ++i)  motor.adicionar (Tipo::matriz, {}, 300 + i);
        motor.segurar (false); sujo = true;
    }
    // -------- adicionar e excluir faixas --------
    static std::pair<int, int> limites (int pagina)      // ids que cabem em cada pagina fixa
    { if (pagina < 4) return { pagina * 16 + 1, pagina * 16 + 16 }; const int q[] { 208, 116, 306, 410 }, a[] { 201, 101, 301, 401 }; return { a[pagina - 4], q[pagina - 4] }; }
    bool existe (int id) const { auto f = motor.achar (id); return f && ! f->oculta; }
    int livre (int pagina) const { auto [a, b] = limites (pagina); for (int i = a; i <= b; ++i) if (! existe (i)) return i; return 0; }
    void criar (int id)
    {
        if (existe (id)) return; sujo = true; if (id > 400) { if (auto d = motor.achar (id)) d->oculta = false; return; }
        const auto t = id > 300 ? Tipo::matriz : id > 200 ? Tipo::fx : id > 100 ? Tipo::bus : Tipo::canal; auto f = motor.adicionar (t, {}, id); if (t == Tipo::canal) f->fader = 0.f;
        auto peso = [] (const FaixaPtr& x) { return x->id; }; std::stable_sort (motor.faixas.begin(), motor.faixas.end(), [&] (auto& x, auto& y) { return peso (x) < peso (y); });
    }
    void excluir (int id)
    {
        auto f = motor.achar (id); if (! f || f == motor.master) return;
        if (f->tipo == Tipo::dca) { const unsigned bit = 1u << (id - 401); for (auto& x : motor.faixas) x->dcas &= ~bit; f->fader = 1.f; f->mudo = false; f->nome.clear(); f->oculta = true; } else motor.remover (id);
        cores.erase (id); autotrim.med.erase (id); autotrim.desfazer.erase (id); for (auto& p : paginas) p.ids.erase (std::remove (p.ids.begin(), p.ids.end(), id), p.ids.end()); sujo = true;
    }
    void entradasEmSequencia (bool ligar) { motor.segurar (true); for (auto& f : motor.faixas) if (f->tipo == Tipo::canal) motor.definirEntrada (*f, ligar ? f->id - 1 : -1); motor.segurar (false); sujo = true; }
    J::Colour cor (int id) const { auto i = cores.find (id); return i == cores.end() ? Cor::neutro : i->second; }

    // -------- sessao --------
    std::vector<FaixaPtr> todas() const { auto v = motor.faixas; v.push_back (motor.master); for (auto& d : motor.dca) v.push_back (d); return v; }
    std::unique_ptr<J::XmlElement> paraXml() const
    {
        auto x = std::make_unique<J::XmlElement> ("MESA"); x->setAttribute ("versao", 2); x->setAttribute ("cru", 1); x->setAttribute ("pagina", pagina);
        for (auto& f : todas())
        {
            auto* e = x->createNewChildElement ("FAIXA");
            e->setAttribute ("id", f->id); e->setAttribute ("tipo", (int) f->tipo); e->setAttribute ("nome", J::String::fromUTF8 (f->nome.c_str()));
            e->setAttribute ("saida", f->saida); e->setAttribute ("fis", f->saidaFis.load()); if (cores.count (f->id)) e->setAttribute ("cor", cores.at (f->id).toString()); e->setAttribute ("dcas", (int) f->dcas.load()); if (f->oculta) e->setAttribute ("oculta", 1);
            e->setAttribute ("trim", f->trim.load()); e->setAttribute ("fader", f->fader.load()); e->setAttribute ("pan", f->pan.load());
            e->setAttribute ("mudo", f->mudo.load()); e->setAttribute ("fase", f->fase.load()); e->setAttribute ("alvo", f->alvoDb.load()); e->setAttribute ("auto", f->usarAuto.load()); e->setAttribute ("eL", f->entradaL.load()); e->setAttribute ("eR", f->entradaR.load());
            for (auto& v : f->envios) { auto* p = e->createNewChildElement ("ENVIO"); p->setAttribute ("para", v->destino); p->setAttribute ("nivel", v->nivel.load()); p->setAttribute ("pre", v->pre.load()); }
            for (auto& i : f->inserts)
            {
                auto* p = e->createNewChildElement ("INSERT"); p->setAttribute ("ligado", i->ligado.load()); p->setAttribute ("ativo", i->ativo); p->setAttribute ("comp", i->compensar);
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
        auto x = J::parseXML (arq); consoleNovo(); motor.segurar (true); pagina = x->getIntAttribute ("pagina");
        std::vector<J::XmlElement*> es; for (auto* e : x->getChildWithTagNameIterator ("FAIXA")) es.push_back (e);
        { std::set<int> tem; for (auto* e : es) tem.insert (e->getIntAttribute ("id")); std::vector<int> fora; for (auto& f : motor.faixas) if (! tem.count (f->id)) fora.push_back (f->id); for (int i : fora) motor.remover (i); }      // canais excluidos continuam excluidos
        for (auto* e : es)
        {
            auto f = motor.achar (e->getIntAttribute ("id")); if (! f) continue;
            f->nome = e->getStringAttribute ("nome").toStdString(); if (e->hasAttribute ("cor")) cores[f->id] = J::Colour::fromString (e->getStringAttribute ("cor")); f->dcas = (unsigned) e->getIntAttribute ("dcas"); f->saidaFis = e->getIntAttribute ("fis", -1); f->oculta = e->hasAttribute ("oculta");
            f->trim = (float) e->getDoubleAttribute ("trim", 1); f->fader = (float) e->getDoubleAttribute ("fader", 1); f->pan = (float) e->getDoubleAttribute ("pan");
            f->mudo = e->getBoolAttribute ("mudo"); f->fase = e->getBoolAttribute ("fase"); f->alvoDb = (float) e->getDoubleAttribute ("alvo", -12); f->usarAuto = e->getBoolAttribute ("auto", true); f->entradaL = e->getIntAttribute ("eL", -1); f->entradaR = e->getIntAttribute ("eR", -1);
            if (f->tipo == Tipo::canal || f->tipo == Tipo::bus || f->tipo == Tipo::fx) f->saida = -1;       // solta tudo antes de religar
            for (auto* p : e->getChildWithTagNameIterator ("INSERT"))
            {
                J::PluginDescription d; if (auto* c = p->getFirstChildElement()) d.loadFromXml (*c);
                J::MemoryBlock m; m.fromBase64Encoding (p->getStringAttribute ("estado")); J::String erro;
                if (auto i = inserir (*f, d, &m, erro)) { i->ligado = p->getBoolAttribute ("ligado", true); i->ativo = p->getBoolAttribute ("ativo", true); i->compensar = p->getBoolAttribute ("comp", true); if (! plug (i)->inst) faltam.add (d.name); }
            }
        }
        for (auto* e : es)
        {
            const int id = e->getIntAttribute ("id"); motor.definirSaida (id, e->getIntAttribute ("saida"));
            for (auto* p : e->getChildWithTagNameIterator ("ENVIO")) if (auto v = motor.envio (id, p->getIntAttribute ("para"), true)) { v->nivel = (float) p->getDoubleAttribute ("nivel"); v->pre = p->getBoolAttribute ("pre"); }
        }
        paginas.clear(); for (auto* e : x->getChildWithTagNameIterator ("PAGINA")) { Pagina p { e->getStringAttribute ("nome"), {} }; for (auto& t : J::StringArray::fromTokens (e->getStringAttribute ("ids"), false)) if (motor.achar (t.getIntValue())) p.ids.push_back (t.getIntValue()); paginas.push_back (p); }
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
    double ms (int amostras) const { return 1000.0 * amostras / motor.taxa(); }
    double latenciaPlacaMs() const { auto* d = placa.getCurrentAudioDevice(); return d ? 1000.0 * (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples()) / d->getCurrentSampleRate() : 0; }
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
