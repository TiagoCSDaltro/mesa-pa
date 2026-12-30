// Estado do programa: motor + placa de som + plugins + sessao em disco. Sem tela.
#pragma once
#include "Tom.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "Motor.h"
#include "Guarda.h"
#include "Equipe.h"
#include "Teclas.h"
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
               .getChildFile ("Mesa PA");      // nome antigo de proposito: e onde estao as sessoes ja gravadas
    f.createDirectory(); return f;
}
inline bool gravarSeguro (const J::XmlElement& x, const J::File& f)   // nunca deixa arquivo pela metade
{
    J::TemporaryFile t (f); return x.writeTo (t.getFile()) && t.overwriteTargetFileWithTemporary();
}

// Tempo da mesa (TAP), entregue aos plugins que sincronizam: delay, tremolo...
struct Relogio : J::AudioPlayHead
{
    std::atomic<double> bpm { 120 }, taxa { 48000 }; std::atomic<J::int64> pos { 0 };
    J::Optional<PositionInfo> getPosition() const override
    { PositionInfo p; const double s = (double) pos.load() / taxa; p.setBpm (bpm.load()); p.setTimeSignature (TimeSignature { 4, 4 }); p.setIsPlaying (true); p.setTimeInSamples (pos.load()); p.setTimeInSeconds (s); p.setPpqPosition (s * bpm / 60); return p; }
};
struct Atalho
{
    enum Tipo { nada, plugins, mutar, cena, proxima, anterior, tap, pagina, tom, momento }; J::String nome; J::Colour cor; bool temCor = false; int tipo = nada, valor = 0; std::vector<int> alvos; Tecla tecla; float raiz = 0, esc = 0; J::String dono, txt;      // tom gravado do afinador
};
namespace Escopo { enum { fader = 1, mudo = 2, pan = 4, rotas = 8, dca = 16, plugins = 32, saidas = 64, dcas = 128, padrao = 63, tudo = 255 }; }      // o que uma cena muda; saidas = P.A. e matrizes, dcas = faders e mutes dos DCAs
struct Cena { J::String nome; std::unique_ptr<J::XmlElement> x; int escopo = Escopo::padrao; };

// Plugin AU/VST3 dentro do motor. Sem instancia = plugin ausente: som passa direto e os ajustes ficam guardados.
struct Plugin : Processador, J::AudioProcessorListener
{
    J::PluginDescription desc; J::MemoryBlock estado; J::String b64; bool temB64 = false;      // b64: o ajuste ja pronto para o arquivo
    J::MemoryBlock ab[2]; int lado = 0;                              // comparacao A/B (so enquanto aberto)
    std::unique_ptr<J::AudioPluginInstance> inst; tom::Mapa mapa; std::vector<float> visto; std::vector<J::uint32> quieto;      // visto/quieto: vinculo entre plugins
    tom::Mapa& afina() { if (inst) mapa.ler (*inst); return mapa; }
    J::AudioBuffer<float> buf; J::MidiBuffer midi; J::AudioBuffer<float> buf2, tk; std::unique_ptr<J::dsp::Oversampling<float>> sobe, sobeK; int latSobe = 0; bool querDobro = false;      // dobro: o plugin trabalha no dobro da taxa; em varios, o atraso cai
    int ent = 0, sai = 0, canalChave = -1, nChave = 0; bool querMono = false, querChave = false, foraDaqui = false;      // foraDaqui: derrubou a mesa e ficou de fora
    std::atomic<J::uint32> mexeu { 0 }, desde { 0 };                 // alguem girou um controle: guardar quando a mao parar

    ~Plugin() override { if (inst) inst->removeListener (this); }
    void ouvir() { if (inst) inst->addListener (this); }
    void avisado() { const auto t = std::max (1u, J::Time::getMillisecondCounter()); if (! mexeu.exchange (t)) desde = t; }
    void audioProcessorParameterChanged (J::AudioProcessor*, int, float) override { avisado(); }
    void audioProcessorChanged (J::AudioProcessor*, const ChangeDetails& d) override { if (d.nonParameterStateChanged || d.programChanged) avisado(); }
    bool naHora (J::uint32 t) const { const auto a = mexeu.load(); return a && (t - a > 1500 || t - desde > 20000); }

    bool aceitaChave() const { return inst && inst->getBusCount (true) > 1; }
    bool comLayout (J::AudioChannelSet principal, bool chave)
    {
        for (auto kc : { J::AudioChannelSet::stereo(), J::AudioChannelSet::mono() })
        {
            auto lay = inst->getBusesLayout();
            for (auto l : { true, false }) { auto& v = l ? lay.inputBuses : lay.outputBuses; for (int i = 0; i < v.size(); ++i) v.getReference (i) = i == 0 ? principal : l && i == 1 && chave ? kc : J::AudioChannelSet::disabled(); }
            if (inst->setBusesLayout (lay)) return true; if (! chave) break;
        }
        return false;
    }
    void preparar (double sr, int bloco) override
    {
        if (! inst) return;
        inst->releaseResources(); const auto est = J::AudioChannelSet::stereo(); const bool ch = querChave && aceitaChave();
        if (! (querMono && (comLayout (J::AudioChannelSet::mono(), ch) || (ch && comLayout (J::AudioChannelSet::mono(), false)))) && ! comLayout (est, ch) && ! (ch && comLayout (est, false)))
        {
            auto so = inst->getBusesLayout();              // alguns nao aceitam desligar o side chain
            if (so.inputBuses.size())  so.inputBuses.getReference (0)  = est;
            if (so.outputBuses.size()) so.outputBuses.getReference (0) = est;
            inst->setBusesLayout (so);
        }
        const bool dobro = querDobro && sr < 50000; const double srP = dobro ? sr * 2 : sr; const int blP = dobro ? bloco * 2 : bloco;
        inst->setRateAndBufferSizeDetails (srP, blP);
        inst->prepareToPlay (srP, blP);
        ent = inst->getMainBusNumInputChannels(); sai = inst->getMainBusNumOutputChannels(); nChave = ch && inst->getBusCount (true) > 1 ? inst->getChannelCountOfBus (true, 1) : 0; canalChave = nChave ? inst->getChannelIndexInProcessBlockBuffer (true, 1, 0) : -1;
        buf.setSize (std::max ({ 2, inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels() }), bloco);
        midi.ensureSize (1024); sobe.reset(); sobeK.reset(); latSobe = 0;
        if (dobro) { using O = J::dsp::Oversampling<float>; sobe = std::make_unique<O> (2, 1, O::filterHalfBandPolyphaseIIR, true, true); sobe->initProcessing ((size_t) bloco); latSobe = J::roundToInt (sobe->getLatencyInSamples()); buf2.setSize (buf.getNumChannels(), blP); if (nChave) { sobeK = std::make_unique<O> (2, 1, O::filterHalfBandPolyphaseIIR, true, true); sobeK->initProcessing ((size_t) bloco); tk.setSize (2, bloco); } }
    }
    void repreparar (double sr, int bloco) { if (! inst) return; const J::ScopedLock l (inst->getCallbackLock()); preparar (sr, bloco); }      // com a mesa tocando: por um instante o som passa direto
    bool usaChave() const { return nChave > 0; } bool emMono() const { return inst && ent == 1 && sai == 1; }
    void processar (float* l, float* r, int n) override { rodar (l, r, n, nullptr, nullptr); }
    void comChave (float* l, float* r, int n, const float* kl, const float* kr) override { rodar (l, r, n, kl, kr); }
    void rodar (float* l, float* r, int n, const float* kl, const float* kr)
    {
        if (! inst || ent < 1 || sai < 1) return;
        const J::ScopedTryLock trava (inst->getCallbackLock());
        if (! trava.isLocked() || inst->isSuspended()) return;
        J::AudioBuffer<float> b (buf.getArrayOfWritePointers(), buf.getNumChannels(), n);
        b.clear(); b.copyFrom (0, 0, l, n); if (ent > 1) b.copyFrom (1, 0, r, n); else { b.applyGain (0, 0, n, .5f); b.addFrom (0, 0, r, n, .5f); }
        if (kl && canalChave >= 0 && canalChave + nChave <= b.getNumChannels()) { if (nChave > 1) { b.copyFrom (canalChave, 0, kl, n); b.copyFrom (canalChave + 1, 0, kr, n); } else { b.copyFrom (canalChave, 0, kl, n, .5f); b.addFrom (canalChave, 0, kr, n, .5f); } }
        midi.clear();
        if (sobe)
        {
            if (ent < 2) b.copyFrom (1, 0, b, 0, 0, n); J::dsp::AudioBlock<float> base (b.getArrayOfWritePointers(), 2, (size_t) n); auto up = sobe->processSamplesUp (base); J::AudioBuffer<float> d (buf2.getArrayOfWritePointers(), buf2.getNumChannels(), n * 2); d.clear(); for (int c = 0; c < std::min (ent, 2); ++c) d.copyFrom (c, 0, up.getChannelPointer ((size_t) c), n * 2);
            if (sobeK && canalChave >= 0 && canalChave + nChave <= d.getNumChannels()) { if (kl) { tk.copyFrom (0, 0, kl, n); tk.copyFrom (1, 0, kr, n); } else tk.clear(); J::dsp::AudioBlock<float> bk (tk.getArrayOfWritePointers(), 2, (size_t) n); auto uk = sobeK->processSamplesUp (bk); if (nChave > 1) for (int c = 0; c < 2; ++c) d.copyFrom (canalChave + c, 0, uk.getChannelPointer ((size_t) c), n * 2); else { d.copyFrom (canalChave, 0, uk.getChannelPointer (0), n * 2, .5f); d.addFrom (canalChave, 0, uk.getChannelPointer (1), n * 2, .5f); } }
            inst->processBlock (d, midi); for (int c = 0; c < 2; ++c) J::FloatVectorOperations::copy (up.getChannelPointer ((size_t) c), d.getReadPointer (sai > 1 ? c : 0), n * 2); float* sd[2] { l, r }; J::dsp::AudioBlock<float> fim (sd, 2, (size_t) n); sobe->processSamplesDown (fim); return;
        }
        inst->processBlock (b, midi);
        J::FloatVectorOperations::copy (l, b.getReadPointer (0), n);
        J::FloatVectorOperations::copy (r, b.getReadPointer (sai > 1 ? 1 : 0), n);
    }
    int latencia() const override { return ! inst ? 0 : sobe ? (inst->getLatencySamples() + 1) / 2 + latSobe : inst->getLatencySamples(); }
    void por64 (const J::String& s) { b64 = s; temB64 = true; }
    const J::String& texto() { if (! temB64) { b64 = estado.toBase64Encoding(); temB64 = true; } return b64; }
    void porEstado (const J::MemoryBlock& b) { if (inst && b.getSize()) { inst->setStateInformation (b.getData(), (int) b.getSize()); lerEstado(); } }
    void trocarAB() { lerEstado(); ab[lado] = estado; lado ^= 1; if (ab[lado].getSize()) porEstado (ab[lado]); }
    bool lerEstado() { if (! inst) return false; J::MemoryBlock n; inst->getStateInformation (n); mexeu = 0; if (n == estado) return false; estado = std::move (n); temB64 = false; return true; }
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

#include "Midi.h"
#include "Superficie.h"
#include "Espectro.h"
#include "Gravador.h"
#include "LerRoteiro.h"
#include "Lado.h"
class Mesa : public J::AudioIODeviceCallback, private J::ChangeListener, private J::Timer
{
public:
    Motor motor; J::AudioDeviceManager placa; J::AudioPluginFormatManager formatos; J::KnownPluginList lista;
    AutoTrim autotrim; std::map<int, J::Colour> cores; Relogio relogio; std::array<Atalho, 16> atalhos; std::vector<Cena> cenas; int cenaAtual = -1, uidTopo = 0; bool cenaComPlugins = true; std::unique_ptr<J::XmlElement> antesDaCena; std::vector<J::uint32> toques; J::File arquivo; bool soloPA = false; std::set<int> quarentena; int uidAbrindo = 0; J::String recado; bool modoSeguro = false, ajustandoPlaca = false, sujo = false;
    std::function<void()> aoMudar;

    Mesa()
    {
        motor.aLado = [this] (const float* a, const float* b, const float* c, const float* e, int n) { if (lado.posFader.load (std::memory_order_relaxed)) lado.gravar (c, e, n); else lado.gravar (a, b, n); };
        J::addDefaultFormatsToManager (formatos);
        if (auto x = J::parseXML (pastaDados().getChildFile ("plugins.xml"))) lista.recreateFromXml (*x);
        arquivo = pastaDados().getChildFile ("sessao.xml"); if (auto x = J::parseXML (arqAjustes())) { nucleos = x->getIntAttribute ("nucleos", -1); pastaGrav = x->getStringAttribute ("gravacoes"); gravPA = x->getBoolAttribute ("gravarPA", true); verEsp = x->getBoolAttribute ("verEsp", true); espPlug = x->getBoolAttribute ("espPlug"); for (auto& s : J::StringArray::fromTokens (x->getStringAttribute ("semGravar"), false)) semGravar.insert (s.getIntValue()); }
        if (auto x = J::parseXML (arquivo)) if (! x->hasAttribute ("cru")) { arquivo.moveFileTo (antiga()); }      // sessao com os nomes de exemplo das primeiras versoes
        consoleNovo();
    }
    Lado lado; FaixaPtr faixaLado = std::make_shared<Faixa>(); AnalisePA analise; std::array<Espectro, 8> esp; bool verEsp = true, espPlug = false;      // esp: antes e depois de cada lupa
    ~Mesa() override { stopTimer(); caca.stopThread (2000); salvarVolume(); placa.removeChangeListener (this); placa.removeAudioCallback (this); placa.closeAudioDevice(); equipe.parar(); motor.aLado = nullptr; lado.parar(); }
    Equipe equipe { motor }; int nucleos = -1;                       // -1 = automatico; senao, quantos ajudantes
    static J::File arqAjustes() { return pastaDados().getChildFile ("ajustes.xml"); }
    int ajudantes() const { return nucleos < 0 ? Equipe::automatico() : nucleos; }
    std::set<int> semGravar; J::String pastaGrav;                       // gravador: canais que ficam de fora e onde salvar
    J::File ondeGravar() const { return pastaGrav.isEmpty() ? Gravador::base() : J::File (pastaGrav); }
    // Gravacao do culto inteiro: se o programa cair no meio, a mesa volta e continua numa pasta nova ao lado.
    static J::File arqGravando() { return pastaDados().getChildFile ("gravando.txt"); } J::String msgGrav; bool retomar = false;
    std::map<int, J::String> pistasGrav() const { std::map<int, J::String> n; for (auto& f : motor.faixas) if (f->tipo == Tipo::canal && ! semGravar.count (f->id)) { const auto r = J::String::fromUTF8 (rotulo (*f).c_str()); const int a = f->entradaL, b = f->entradaR; if (a >= 0 && ! n.count (a)) n[a] = b >= 0 ? r + " E" : r; if (b >= 0 && ! n.count (b)) n[b] = r + " D"; } return n; }
    J::String gravar (bool pa, const J::File& onde) { pararToque(); const auto e = gravador.gravar (onde, pistasGrav(), pa); if (e.isEmpty()) arqGravando().replaceWithText (onde.getFullPathName() + "\n" + (pa ? "1" : "0")); return e; }
    J::String gravar (bool pa) { return gravar (pa, ondeGravar().getChildFile (J::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M"))); }
    void pararGravacao() { const auto p = gravador.pastaAtual(); gravador.parar(); arqGravando().deleteFile(); retomar = false; lerGravacoes(); escolherGravacao (p); }
    // -------- tocar a gravacao: qual, de onde e que trecho --------
    struct Trecho { J::String nome; double a = 0, b = 0; };
    std::vector<J::File> gravs; std::vector<Trecho> trechos; J::File gravAtual; double gravPos = 0, gravDur = 0, tIni = 0, tFim = 0; bool gravRepete = false, gravPA = true; Separador separador;
    void lerGravacoes()
    {
        auto v = ondeGravar().findChildFiles (J::File::findDirectories, false); gravs.clear(); const auto g = gravador.gravando() ? gravador.pastaAtual() : J::File(); for (auto& f : v) if (f != g && ! f.getFileName().startsWithChar ('.') && f.getNumberOfChildFiles (J::File::findFiles, "E*.wav") > 0) gravs.push_back (f);
        std::sort (gravs.begin(), gravs.end(), [] (auto& a, auto& b) { return a.getFileName() > b.getFileName(); }); if (gravador.tocando()) return; if (std::find (gravs.begin(), gravs.end(), gravAtual) == gravs.end()) escolherGravacao (gravs.empty() ? J::File() : gravs[0]);
    }
    void escolherGravacao (const J::File& f)
    {
        if (gravador.tocando()) gravador.pararToque(); gravAtual = f; gravPos = gravDur = tIni = tFim = 0; trechos.clear(); if (f == J::File()) return; J::WavAudioFormat wav; for (auto& x : f.findChildFiles (J::File::findFiles, false, "E*.wav")) if (std::unique_ptr<J::AudioFormatReader> r (wav.createReaderFor (x.createInputStream().release(), true)); r && r->sampleRate > 0) gravDur = std::max (gravDur, (double) r->lengthInSamples / r->sampleRate);
        if (auto x = J::parseXML (f.getChildFile ("trechos.xml"))) for (auto* e : x->getChildIterator()) { Trecho t { e->getStringAttribute ("nome"), J::jlimit (0.0, gravDur, e->getDoubleAttribute ("a")), J::jlimit (0.0, gravDur, e->getDoubleAttribute ("b")) }; if (t.b > t.a) trechos.push_back (t); }
    }
    bool salvarTrechos() { std::sort (trechos.begin(), trechos.end(), [] (auto& a, auto& b) { return a.a < b.a; }); J::XmlElement x ("TRECHOS"); for (auto& t : trechos) { auto* e = x.createNewChildElement ("TRECHO"); e->setAttribute ("nome", t.nome); e->setAttribute ("a", t.a); e->setAttribute ("b", t.b); } return gravarSeguro (x, gravAtual.getChildFile ("trechos.xml")); }
    double posicaoGrav() const { return gravador.tocando() ? gravador.posicao() : gravPos; }
    void irPara (double s) { gravPos = J::jlimit (0.0, std::max (0.0, gravDur - .05), s); if (tFim > tIni && (gravPos < tIni || gravPos >= tFim)) tIni = tFim = 0; if (gravador.tocando()) gravador.ir (gravPos, tIni, tFim); }      // fora do trecho: volta a valer a gravacao inteira
    void porTrecho (int k) { if (k < 0 || k >= (int) trechos.size()) return; tIni = trechos[(size_t) k].a; tFim = trechos[(size_t) k].b; irPara (tIni); }
    void porRepete (bool q) { gravRepete = q; if (gravador.tocando()) gravador.repetir (q, tIni, tFim); }
    bool micsComSom() const { for (auto& f : motor.faixas) if (f->tipo == Tipo::canal && f->entradaL >= 0 && std::max (f->vis[0], f->vis[1]) > .01f) return true; return false; }
    J::String tocarGravacao()
    {
        if (gravador.gravando()) return J::String::fromUTF8 ("Pare a gravação antes de tocar. Assim ninguém tira os microfones no meio do culto."); if (! placa.getCurrentAudioDevice() || ! certa) return J::String::fromUTF8 ("Ligue a placa de som primeiro."); if (gravAtual == J::File() || ! gravAtual.isDirectory()) lerGravacoes(); if (gravAtual == J::File()) return J::String::fromUTF8 ("Nenhuma gravação ainda. Aperte REC para gravar.");
        if (gravPos >= gravDur - .1) gravPos = tIni; return gravador.tocar (gravAtual, gravRepete, gravPos, tIni, tFim);
    }
    void pararToque() { if (! gravador.tocando()) return; gravPos = gravador.posicao(); gravador.pararToque(); }
    void passoToque()                                  // roda sempre, com ou sem a janela aberta: acabou, os microfones voltam
    {
        if (gravador.terminou()) { gravador.pararToque(); gravPos = tIni; msgGrav = J::String::fromUTF8 ("A gravação acabou. Os microfones voltaram."); }
        if (separador.feito && ! separador.ocupado()) { separador.feito = false; msgGrav = separador.erro.isEmpty() ? J::String::fromUTF8 ("Trecho separado: ") + separador.para.getFileName() : J::String::fromUTF8 ("Não separei o trecho: ") + separador.erro + "."; lerGravacoes(); }
    }
    void passoGravacao()
    {
        passoToque();
        if (gravador.gravando() && gravador.encheu()) { pararGravacao(); msgGrav = J::String::fromUTF8 ("Parei a gravação: o disco está quase cheio. O que foi gravado está salvo."); }
        if (! gravador.gravando() && retomar && certa && placa.getCurrentAudioDevice()) { retomar = false; auto l = J::StringArray::fromLines (arqGravando().loadFileAsString()); if (l[0].isEmpty()) return; const auto e = gravar (l[1] != "0", J::File (l[0])); msgGrav = e.isEmpty() ? J::String::fromUTF8 ("A gravação continuou sozinha, numa pasta nova: ") + gravador.pastaAtual().getFileName() : J::String::fromUTF8 ("A gravação não pôde continuar: ") + e; }
    }
    void guardarAjustes() { J::XmlElement x ("AJUSTES"); x.setAttribute ("nucleos", nucleos); if (pastaGrav.isNotEmpty()) x.setAttribute ("gravacoes", pastaGrav); if (! gravPA) x.setAttribute ("gravarPA", 0); if (! verEsp) x.setAttribute ("verEsp", 0); if (espPlug) x.setAttribute ("espPlug", 1); J::StringArray s; for (int i : semGravar) s.add (J::String (i)); if (s.size()) x.setAttribute ("semGravar", s.joinIntoString (" ")); gravarSeguro (x, arqAjustes()); }
    static J::File arqControladores() { return pastaDados().getChildFile ("controladores.xml"); }      // o que foi ensinado vale para todas as sessoes
    void prepararFaders() { superficie.lerPerfis (arqControladores()); superficie.guardarPerfis = [this] { gravarSeguro (*superficie.xmlPerfis(), arqControladores()); }; superficie.querTudo = [this] { return midi.aprender != nullptr; }; superficie.resto = [this] (const J::MidiMessage& x) { midi.handleIncomingMidiMessage (nullptr, x); }; }
    void refazerMidi() { midi.fora = superficie.meus(); midi.refazer(); }
    void porNucleos (int n) { nucleos = n; guardarAjustes(); auto* d = placa.getCurrentAudioDevice(); if (d) equipe.comecar (ajudantes(), d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples(), d->getWorkgroup()); }

    static J::File antiga() { return pastaDados().getChildFile ("sessao-de-exemplo.mesapa"); }
    void abrirPlaca()
    {
        if (auto x = J::parseXML (pastaDados().getChildFile ("placa.xml")))
        { desejada = x->getStringAttribute ("audioOutputDeviceName"); if (desejada.isEmpty()) desejada = x->getStringAttribute ("audioInputDeviceName"); placa.initialise (256, 256, x.get(), false); } else { const J::XmlElement vazio ("DEVICESETUP"); placa.initialise (256, 256, &vazio, false); }      // nada aberto, mas ja pronto para usar todas as entradas da placa que escolherem
        // sem placa escolhida nao abre nada: evita microfonia com microfone e alto-falante do Mac
        placa.addAudioCallback (this); placa.addChangeListener (this); startTimer (2000);
    }
    J::String placaAtual() const { auto* d = placa.getCurrentAudioDevice(); return d ? d->getName() : J::String(); }
    bool placaCerta() const { return certa; }
    // Ha som passando agora? Nao basta a placa estar aberta: ela tem de estar chamando a mesa. A tela atualiza 30 vezes por segundo.
    bool temSom = false, testando = false; unsigned blocoVisto = 0; J::uint32 tBloco = 0;
    void lupa (int k, int faixa, int onde) { auto& z = motor.lupas[(size_t) k]; if (z.id == faixa && z.onde == onde) return; z.id = faixa; z.onde = onde; esp[(size_t) k * 2].limpar(); esp[(size_t) k * 2 + 1].limpar(); }
    void passoLupa (int k, float dt) { esp[(size_t) k * 2].passo (motor.lupas[(size_t) k].antes, motor.taxa(), dt); esp[(size_t) k * 2 + 1].passo (motor.lupas[(size_t) k].depois, motor.taxa(), dt); }
    void verSom() { const auto t = J::Time::getMillisecondCounter(); const unsigned b = guarda::blocos->load(); if (b != blocoVisto) { blocoVisto = b; tBloco = t; } temSom = ! testando && certa && placa.getCurrentAudioDevice() && tBloco && t - tBloco < 1500; }

    // -------- plugins --------
    std::shared_ptr<Insert> inserir (Faixa& f, const J::PluginDescription& d, const J::MemoryBlock* estado, J::String& erro)
    {
        auto p = std::make_unique<Plugin>(); p->desc = d;
        if (estado) p->estado = *estado; p->foraDaqui = quarentena.count (uidAbrindo) > 0 || std::any_of (modulosFora.begin(), modulosFora.end(), [&] (auto& x) { return d.fileOrIdentifier.containsIgnoreCase (x + ".") || d.name.equalsIgnoreCase (x); }); p->querDobro = dobroAbrindo; const bool adia = aosPoucos && estado && ! p->foraDaqui && ! modoSeguro && uidAbrindo > 0; if (adia) pend.push_back ({ f.id, uidAbrindo });
        const guarda::Abrindo aviso (pastaDados(), uidAbrindo, d.name);
        if (! modoSeguro && ! p->foraDaqui && ! adia) p->inst = formatos.createPluginInstance (d, motor.taxa(), 512, erro);
        if (p->inst) p->inst->setPlayHead (&relogio);
        p->querMono = f.mono; p->ouvir();
        if (p->inst && estado && estado->getSize()) p->inst->setStateInformation (estado->getData(), (int) estado->getSize());
        if (! p->inst && ! estado) return {};
        auto* bruto = p.get(); auto i = motor.inserir (f, std::move (p)); i->uid = ++uidTopo;
        if (! estado) bruto->lerEstado();
        sujo = true; return i;
    }

    // -------- saida a parte: um plugin que so escuta o P.A. (ListenTo e parecidos) --------
    bool porLado (const J::PluginDescription& d, const J::MemoryBlock* estado, int uid, J::String& erro)
    {
        faixaLado->id = Lado::faixa; faixaLado->inserts.clear(); uidAbrindo = uid; dobroAbrindo = false; auto n = inserir (*faixaLado, d, estado, erro); uidAbrindo = 0; faixaLado->inserts.clear(); motor.publicar(); if (! n) return false; if (uid > 0) n->uid = uid;
        if (! lado.por (n)) { erro = J::String::fromUTF8 ("o plugin que está lá travou; reabra o programa"); return false; } sujo = true; return true;
    }
    bool tirarLado() { const bool ok = ! lado.i || lado.por (nullptr); if (ok) sujo = true; return ok; }
    void lerLado (const J::XmlElement& x)                // sessao aberta ou desfazer: reaproveita se for o mesmo
    {
        auto* e = x.getChildByName ("LADO"); if (! e) { tirarLado(); return; } lado.posFader = e->getBoolAttribute ("pos"); J::PluginDescription d; if (auto* c = e->getFirstChildElement()) d.loadFromXml (*c); const int uid = e->getIntAttribute ("uid"); const auto b6 = e->getStringAttribute ("estado"); J::MemoryBlock mb; mb.fromBase64Encoding (b6); uidTopo = std::max (uidTopo, uid);
        if (lado.i && lado.i->uid == uid && plug (lado.i)->desc.createIdentifierString() == d.createIdentifierString()) { if (b6 != plug (lado.i)->texto()) plug (lado.i)->porEstado (mb); } else { J::String er; if (! porLado (d, &mb, uid, er)) return; plug (lado.i)->por64 (b6); } lado.i->ativo = e->getBoolAttribute ("ativo", true);
    }

    // -------- voltar de uma queda: primeiro o som, depois os plugins, um por um --------
    struct Pendente { int faixa, uid; }; std::vector<Pendente> pend; int pendTotal = 0; bool aosPoucos = false, dobroAbrindo = false; std::set<J::String> modulosFora; J::StringArray naoVoltou;
    void prepararVolta()                               // chamar com a sessao aberta e a placa ainda fechada
    {
        aosPoucos = false; pendTotal = (int) pend.size(); if (pend.empty()) return; std::stable_sort (pend.begin(), pend.end(), [this] (auto& a, auto& b) { auto o = [this] (int f) { return f == motor.master->id ? 0 : f == Lado::faixa ? 2 : 1; }; return o (a.faixa) < o (b.faixa); });      // o P.A. primeiro
        motor.teto = .5f; for (auto& f : motor.faixas) if (f->tipo == Tipo::fx) f->aguarda = esperando (f->id);
    }
    bool esperando (int faixa) const { return std::any_of (pend.begin(), pend.end(), [faixa] (auto& p) { return p.faixa == faixa; }); }
    bool abrirMais()                                   // um plugin por vez, com o som passando. Falso = acabou
    {
        if (pend.empty()) return false; const auto a = pend.front(); pend.erase (pend.begin()); if (a.faixa == Lado::faixa) { if (lado.i && lado.i->uid == a.uid && ! plug (lado.i)->inst) { const auto est = plug (lado.i)->estado; const auto b6 = plug (lado.i)->texto(); const bool at = lado.i->ativo; J::String er; if (porLado (plug (lado.i)->desc, &est, a.uid, er)) { plug (lado.i)->por64 (b6); lado.i->ativo = at; } if (! plug (lado.i)->inst) naoVoltou.add (nomeDoPlugin (a.uid)); } } auto f = motor.achar (a.faixa);
        if (f) if (auto at = std::find_if (f->inserts.begin(), f->inserts.end(), [&] (auto& i) { return i->uid == a.uid; }); at != f->inserts.end() && ! plug (*at)->inst)
        {
            const auto pos = at - f->inserts.begin(); auto i = *at; const auto est = plug (i)->estado; J::String erro; motor.segurar (true); uidAbrindo = a.uid; dobroAbrindo = plug (i)->querDobro; auto n = inserir (*f, plug (i)->desc, &est, erro); uidAbrindo = 0; dobroAbrindo = false; f->inserts.pop_back();
            if (n && plug (n)->inst) { n->uid = a.uid; n->ligado = i->ligado.load(); n->ativo = i->ativo; n->compensar = i->compensar; n->protegido = i->protegido; n->elo = i->elo; plug (n)->por64 (plug (i)->texto()); f->inserts[(size_t) pos] = n; if (i->chave >= 0) porChave (*f, n, i->chave); } else naoVoltou.add (nomeDoPlugin (a.uid)); motor.segurar (false);
        }
        if (f && ! esperando (a.faixa)) f->aguarda = false; if (pend.empty()) { motor.teto = 1.f; for (auto& x : motor.faixas) x->aguarda = false; return false; } return true;
    }
    // Mais processador, menos atraso: o plugin trabalha no dobro da taxa. So vale para os que tem atraso fixo em amostras.
    int latenciaEmDobro (const std::shared_ptr<Insert>& i)      // mede numa copia, sem mexer no som. -1 = nao deu
    {
        auto& o = *plug (i); if (! o.inst || motor.taxa() >= 50000) return -1; o.lerEstado(); const guarda::Abrindo aviso (pastaDados(), i->uid, o.desc.name); J::String e; Plugin p; p.desc = o.desc; p.inst = formatos.createPluginInstance (o.desc, motor.taxa(), 512, e); if (! p.inst) return -1; if (o.estado.getSize()) p.inst->setStateInformation (o.estado.getData(), (int) o.estado.getSize()); p.querMono = o.querMono; p.querChave = o.querChave; p.querDobro = true; p.preparar (motor.taxa(), motor.blocoAtual()); return p.latencia();
    }
    void porDobro (const std::shared_ptr<Insert>& i, bool q) { auto& p = *plug (i); if (p.querDobro == q) return; p.querDobro = q; p.repreparar (motor.taxa(), motor.blocoAtual()); motor.publicar(); sujo = true; }
    void religar (const std::shared_ptr<Insert>& i) { if (! i->falhou) return; plug (i)->repreparar (motor.taxa(), motor.blocoAtual()); i->falhou = false; sujo = true; }      // plugin isolado: limpa por dentro antes de voltar

    // -------- console: 64 canais, 16 grupos, 8 FX, 6 matrizes, 10 DCAs --------
    struct Pagina { J::String nome; std::vector<int> ids; };
    std::array<std::vector<int>, 8> fixas;                           // ordem das faixas em cada pagina fixa
    std::vector<Pagina> paginas; int pagina = 0;                     // paginas montadas pelo tecnico

    // Tudo cru: sem nome, sem cor, sem entrada, canais com o fader fechado.
    void consoleNovo()
    {
        tirarLado(); motor.segurar (true); motor.limpar(); cores.clear(); autotrim = {}; paginas.clear(); pagina = 0; atalhos = {}; esperas.clear(); paraLer.clear(); tomNaoFoi.clear(); roteiro.clear(); base.clear(); vozes.clear(); rotAtual = -1; rotCala = false; motor.master->caca = false; soltarCorte (*motor.master, -1); cenas.clear(); cenaAtual = -1; antesDaCena.reset(); for (auto& f : { motor.master }) f->safe = false; for (auto& d : motor.dca) d->safe = false; for (auto& d : motor.dca) { d->nome.clear(); d->oculta = false; } motor.master->nome.clear(); soloPA = false; hist.clear(); refaz.clear(); fotoAtual.reset(); motor.master->limLig = true; motor.master->limDb = -1.f; motor.master->mono = false; motor.master->alinhar = false;
        paginas = { { "Show", {} } }; for (auto& d : motor.dca) paginas[0].ids.push_back (d->id);
        for (int i = 1; i <= 64; ++i) motor.adicionar (Tipo::canal, {}, i)->fader = 0.f;
        for (int i = 1; i <= 16; ++i) motor.adicionar (Tipo::bus, {}, 100 + i);
        for (int i = 1; i <= 8; ++i)  motor.adicionar (Tipo::fx, {}, 200 + i);
        for (int i = 1; i <= 6; ++i)  motor.adicionar (Tipo::matriz, {}, 300 + i)->limLig = true;
        for (int p = 0; p < 8; ++p) { fixas[(size_t) p].clear(); auto [a, b] = limites (p); for (int i = a; i <= b; ++i) fixas[(size_t) p].push_back (i); }
        motor.segurar (false); sujo = true;
    }
    // -------- adicionar e excluir faixas --------
    static std::pair<int, int> limites (int pagina)      // ids que cabem em cada pagina fixa
    { if (pagina < 4) return { pagina * 16 + 1, pagina * 16 + 16 }; const int q[] { 208, 116, 306, 410 }, a[] { 201, 101, 301, 401 }; return { a[pagina - 4], q[pagina - 4] }; }
    static int casa (int id) { return id > 400 ? 7 : id > 300 ? 6 : id > 200 ? 4 : id > 100 ? 5 : (id - 1) / 16; }      // pagina onde a faixa nasce
    std::vector<int>* listaDa (int p) { return p < 8 ? &fixas[(size_t) p] : p - 8 < (int) paginas.size() ? &paginas[(size_t) (p - 8)].ids : nullptr; }
    // Arrastar: na mesma pagina muda a ordem. Canal entre paginas fixas muda de lugar; grupo, FX, matriz e DCA continuam tambem na pagina deles.
    // 'indice' = antes de qual posicao soltar, contando como a pagina esta na tela.
    void colocar (int id, int de, int para, int indice)
    {
        auto* v = listaDa (para); if (! v || ! existe (id)) return; auto i = std::find (v->begin(), v->end(), id); indice = J::jlimit (0, (int) v->size(), indice);
        if (i != v->end()) { if (i - v->begin() < indice) --indice; v->erase (i); } v->insert (v->begin() + indice, id); sujo = true; if (de == para || para >= 8) return;
        for (int p = 0; p < 8; ++p) if (p != para && (id <= 64 || (p == de && p != casa (id)))) { auto& o = fixas[(size_t) p]; o.erase (std::remove (o.begin(), o.end(), id), o.end()); }
    }
    bool podeTirar (int id, int p) const { return p >= 8 || (id > 100 && casa (id) != p); }
    bool existe (int id) const { auto f = motor.achar (id); return f && ! f->oculta; }
    int livre (int pagina) const { auto [a, b] = limites (pagina); for (int i = a; i <= b; ++i) if (! existe (i)) return i; return 0; }
    void criar (int id)
    {
        if (existe (id)) return; sujo = true; if (id > 400) { if (auto d = motor.achar (id)) d->oculta = false; naCasa (id); return; }
        const auto t = id > 300 ? Tipo::matriz : id > 200 ? Tipo::fx : id > 100 ? Tipo::bus : Tipo::canal; auto f = motor.adicionar (t, {}, id); if (t == Tipo::canal) f->fader = 0.f; f->limLig = t == Tipo::matriz;
        naCasa (id); auto peso = [] (const FaixaPtr& x) { return x->id; }; std::stable_sort (motor.faixas.begin(), motor.faixas.end(), [&] (auto& x, auto& y) { return peso (x) < peso (y); });
    }
    void naCasa (int id) { auto& v = fixas[(size_t) casa (id)]; for (auto& o : fixas) if (&o == &v || id <= 64) if (std::find (o.begin(), o.end(), id) != o.end()) return; int k = (int) v.size(); for (int i = 0; i < (int) v.size(); ++i) if (casa (v[(size_t) i]) == casa (id) && v[(size_t) i] > id) { k = i; break; } v.insert (v.begin() + k, id); }
    void excluir (int id)
    {
        auto f = motor.achar (id); if (! f || f == motor.master) return;
        if (f->tipo == Tipo::dca) { const unsigned bit = 1u << (id - 401); for (auto& x : motor.faixas) x->dcas &= ~bit; f->fader = 1.f; f->mudo = false; f->solo = false; f->nome.clear(); f->oculta = true; motor.refazerSolo(); } else motor.remover (id);
        cores.erase (id); autotrim.med.erase (id); autotrim.desfazer.erase (id); for (auto& p : paginas) p.ids.erase (std::remove (p.ids.begin(), p.ids.end(), id), p.ids.end()); for (auto& v : fixas) v.erase (std::remove (v.begin(), v.end(), id), v.end()); sujo = true;
    }
    void entradasEmSequencia (bool ligar) { motor.segurar (true); for (auto& f : motor.faixas) if (f->tipo == Tipo::canal) motor.definirEntrada (*f, ligar ? f->id - 1 : -1); motor.segurar (false); sujo = true; }
    J::Colour cor (int id) const { auto i = cores.find (id); return i == cores.end() ? Cor::neutro : i->second; }

    // -------- levar plugin de uma faixa para outra --------
    // 'pos' = antes de qual espaco soltar, contando como a faixa esta na tela. Devolve o plugin que ficou no destino, ou nada.
    std::shared_ptr<Insert> levarPlugin (const std::shared_ptr<Insert>& i, Faixa& de, Faixa& para, int pos, bool copiar, J::String& erro)
    {
        auto at = std::find (de.inserts.begin(), de.inserts.end(), i); if (at == de.inserts.end() || para.tipo == Tipo::dca) return {}; const bool mesma = &de == &para; const int k = (int) (at - de.inserts.begin()); pos = J::jlimit (0, (int) para.inserts.size(), pos);
        if ((copiar || ! mesma) && (int) para.inserts.size() >= 8) { erro = J::String::fromUTF8 ("O canal de destino já tem 8 plugins."); return {}; }
        if (! copiar)                                    // o mesmo plugin muda de lugar: ajuste, atalho e cena continuam com ele
        {
            if (mesma && (pos == k || pos == k + 1)) return i; if (mesma && pos > k) --pos; de.inserts.erase (de.inserts.begin() + k); if (i->chave >= 0 && ! motor.podeChave (para.id, i->chave)) i->chave = -1; para.inserts.insert (para.inserts.begin() + pos, i); if (! mesma && plug (i)->querMono != para.mono) { plug (i)->querMono = para.mono; plug (i)->repreparar (motor.taxa(), motor.blocoAtual()); } motor.publicar(); sujo = true; return i;
        }
        plug (i)->lerEstado(); const auto est = plug (i)->estado; motor.segurar (true); dobroAbrindo = plug (i)->querDobro; auto n = inserir (para, plug (i)->desc, &est, erro); dobroAbrindo = false; if (! n || (! plug (n)->inst && plug (i)->inst)) { if (n) para.inserts.pop_back(); motor.segurar (false); if (erro.isEmpty()) erro = J::String::fromUTF8 ("O plugin não abriu outra cópia."); return {}; }
        n->ligado = i->ligado.load(); n->ativo = i->ativo; n->compensar = i->compensar; n->protegido = i->protegido; if (i->chave >= 0) porChave (para, n, i->chave); para.inserts.pop_back(); para.inserts.insert (para.inserts.begin() + pos, n); motor.segurar (false); sujo = true; return n;
    }

    // -------- side chain e canal mono --------
    bool porChave (Faixa& f, const std::shared_ptr<Insert>& i, int fonte)
    {
        auto& p = *plug (i); if (fonte >= 0 && (! p.aceitaChave() || ! motor.podeChave (f.id, fonte))) return false; const bool q = fonte >= 0; if (p.querChave != q) { p.querChave = q; p.repreparar (motor.taxa(), motor.blocoAtual()); if (q && ! p.usaChave()) { p.querChave = false; p.repreparar (motor.taxa(), motor.blocoAtual()); return false; } }
        const bool ok = motor.definirChave (f, i, fonte); sujo = true; return ok;
    }
    void porMono (Faixa& f, bool s) { if (f.mono == s) return; f.mono = s; for (auto& i : f.inserts) { plug (i)->querMono = s; plug (i)->repreparar (motor.taxa(), motor.blocoAtual()); } motor.publicar(); sujo = true; }

    // -------- mover e copiar canal --------
    static bool livre (const Faixa& f) { return f.nome.empty() && f.inserts.empty() && f.envios.empty() && f.entradaL < 0; }
    // Mover troca so os numeros: a faixa, os plugins e o som continuam os mesmos, sem recarregar nada. Se o destino estiver ocupado, os dois trocam de lugar.
    bool moverCanal (int a, int b)
    {
        auto x = motor.achar (a), y = motor.achar (b); if (! x || ! y || a == b || x->tipo != Tipo::canal || y->tipo != Tipo::canal) return false;
        auto outro = [a, b] (int i) { return i == a ? b : i == b ? a : i; }; auto naLista = [&] (std::vector<int>& v) { for (int& i : v) i = outro (i); };
        auto noMapa = [a, b] (auto& mp) { auto na = mp.extract (a), nb = mp.extract (b); if (na) { na.key() = b; mp.insert (std::move (na)); } if (nb) { nb.key() = a; mp.insert (std::move (nb)); } };
        auto noXml = [&] (J::XmlElement* e) { if (e) for (auto* q : e->getChildWithTagNameIterator ("FAIXA")) { q->setAttribute ("id", outro (q->getIntAttribute ("id"))); for (auto* z : q->getChildWithTagNameIterator ("INSERT")) if (z->hasAttribute ("chave")) z->setAttribute ("chave", outro (z->getIntAttribute ("chave"))); } };
        std::swap (x->id, y->id); std::iter_swap (std::find (motor.faixas.begin(), motor.faixas.end(), x), std::find (motor.faixas.begin(), motor.faixas.end(), y));
        paraTodos ([&] (auto& i) { if (i->chave >= 0) i->chave = outro (i->chave); }); for (auto& mm : midi.mapas) if (mm.alvo != Midi::atalho) mm.id = outro (mm.id); superficie.trocarIds (outro); noMapa (cores); noMapa (autotrim.med); noMapa (autotrim.desfazer); for (auto& pg : paginas) naLista (pg.ids); for (auto& at : atalhos) if (at.tipo == Atalho::mutar) naLista (at.alvos);
        for (auto& q : roteiro) { naLista (q.canta); noMapa (q.vol); naLista (q.mod); naLista (q.fora); } noMapa (base); for (auto& v : vozes) v.canal = outro (v.canal);
        for (auto& c : cenas) noXml (c.x.get()); noXml (antesDaCena.get()); if (faixaLimpa) faixaLimpa->setAttribute ("id", outro (faixaLimpa->getIntAttribute ("id")));
        motor.publicar(); if (! cenas.empty()) salvarCenas(); sujo = true; salvar (false); return true;      // sessao e cenas gravadas juntas
    }
    // Copiar: tudo menos a entrada, para o mesmo microfone nao dobrar no P.A. A copia nasce mutada. Devolve os plugins que nao abriram.
    J::StringArray copiarCanal (int a, int b)
    {
        J::StringArray falta; auto x = motor.achar (a), y = motor.achar (b); if (! x || ! y || a == b || x->tipo != Tipo::canal || y->tipo != Tipo::canal) return falta;
        const int l = y->entradaL, r = y->entradaR; const auto nome = y->nome; resetar (*y); motor.segurar (true); y->mudo = true; y->entradaL = l; y->entradaR = r;
        y->nome = ! nome.empty() ? nome : x->nome.empty() ? std::string() : x->nome + " 2"; if (cores.count (a)) cores[b] = cores[a]; y->trim = x->trim.load(); y->pan = x->pan.load(); y->fase = x->fase.load(); y->alvoDb = x->alvoDb.load(); y->usarAuto = x->usarAuto.load(); y->dcas = x->dcas.load(); y->fader = x->fader.load(); y->basico.copiar (x->basico); y->mono = x->mono; y->limLig = x->limLig.load(); y->limDb = x->limDb.load(); motor.definirAtraso (*y, x->atrasoMs);
        motor.definirSaida (b, x->saida); for (auto& e : x->envios) if (auto n = motor.envio (b, e->destino, true)) { n->nivel = e->nivel.load(); n->pre = e->pre.load(); }
        for (auto& i : std::vector<std::shared_ptr<Insert>> (x->inserts)) { J::String erro; if (! levarPlugin (i, *x, *y, (int) y->inserts.size(), true, erro)) falta.add (plug (i)->desc.name); }
        motor.segurar (false); sujo = true; return falta;
    }

    // -------- limpar faixa --------
    std::unique_ptr<J::XmlElement> faixaLimpa;           // para desfazer a ultima limpeza
    void guardarFaixa (const Faixa& f) { for (auto& i : f.inserts) plug (i)->lerEstado(); faixaLimpa.reset(); auto x = paraXml(); for (auto* e : x->getChildWithTagNameIterator ("FAIXA")) if (e->getIntAttribute ("id") == f.id) faixaLimpa = std::make_unique<J::XmlElement> (*e); }
    void tirarPlugins (Faixa& f) { guardarFaixa (f); f.inserts.clear(); motor.publicar(); sujo = true; }
    void resetar (Faixa& f)                              // volta a nascer: so o numero
    {
        guardarFaixa (f); motor.segurar (true); f.nome.clear(); cores.erase (f.id); f.inserts.clear(); f.envios.clear(); f.saida = 0; f.fader = f.tipo == Tipo::canal ? 0.f : 1.f; f.trim = 1.f; f.pan = 0.f; f.mudo = false; f.solo = false; f.fase = false; f.alvoDb = -12.f; f.usarAuto = true; f.dcas = 0u; f.safe = false; f.seg = 0; f.basico.zerar(); f.caca = false; soltarCorte (f, -1); f.mono = false; f.alinhar = false; f.atrasoMs = 0.f; if (f.tipo != Tipo::master && f.tipo != Tipo::matriz) f.saidaFis = -1;
        if (f.tipo == Tipo::canal) { f.entradaL = -1; f.entradaR = -1; } if (f.tipo == Tipo::dca) for (auto& x : motor.faixas) x->dcas &= ~(1u << (f.id - 401)); autotrim.med.erase (f.id); motor.segurar (false); sujo = true;
    }
    int desfazerLimpeza()                                // devolve a faixa que voltou, ou -1
    {
        if (! faixaLimpa) return -1; auto e = std::move (faixaLimpa); auto f = motor.achar (e->getIntAttribute ("id")); if (! f || f->oculta) return -1; J::StringArray falta; int topo = 0; motor.segurar (true); f->inserts.clear(); f->envios.clear(); porFaixa (*e, *f, falta, topo); porRotas (*e); uidTopo = std::max (uidTopo, topo); motor.segurar (false); sujo = true; return f->id;
    }

    // -------- canal pronto: o rack inteiro e o ajuste do canal, para usar em qualquer canal ou sessao --------
    static J::File pastaProntos() { return pastaDados().getChildFile ("canais-prontos"); } static J::File arqPronto (const J::String& n) { return pastaProntos().getChildFile (J::File::createLegalFileName (n).trim() + ".canal"); }
    J::StringArray prontos; void lerProntos() { prontos.clear(); for (auto& f : pastaProntos().findChildFiles (J::File::findFiles, false, "*.canal")) prontos.add (f.getFileNameWithoutExtension()); prontos.sortNatural(); }
    std::unique_ptr<J::XmlElement> xmlDaFaixa (const Faixa& f) { for (auto& i : f.inserts) plug (i)->lerEstado(); auto x = paraXml(); for (auto* e : x->getChildWithTagNameIterator ("FAIXA")) if (e->getIntAttribute ("id") == f.id) return std::make_unique<J::XmlElement> (*e); return {}; }
    bool salvarPronto (const Faixa& f, const J::String& nome)      // entrada, saida, volume, mute, mandadas e DCA sao do lugar, nao do canal: ficam de fora
    {
        auto e = xmlDaFaixa (f); const auto arq = arqPronto (nome); if (! e || f.tipo == Tipo::dca || arq.getFileNameWithoutExtension().isEmpty()) return false; e->setTagName ("CANALPRONTO"); e->setAttribute ("versao", 1); for (auto* k : { "id", "tipo", "saida", "fis", "dcas", "oculta", "safe", "fader", "mudo", "eL", "eR", "atraso", "alinhar", "lim", "limDb", "caca", "cortes" }) e->removeAttribute (k); e->deleteAllChildElementsWithTagName ("ENVIO");
        for (auto* p : e->getChildWithTagNameIterator ("INSERT")) { if (const int c = p->getIntAttribute ("chave", -1); c >= 0) if (auto q = motor.achar (c)) p->setAttribute ("chaveDe", J::String::fromUTF8 (rotulo (*q).c_str())); for (auto* k : { "uid", "chave", "elo" }) p->removeAttribute (k); }
        pastaProntos().createDirectory(); const bool ok = gravarSeguro (*e, arq); lerProntos(); return ok;
    }
    struct Aplicado { bool ok = false; J::StringArray falta, chaves; };      // chaves: plugins que tinham side chain
    Aplicado porPronto (int id, const J::String& nome)
    {
        Aplicado r; auto f = motor.achar (id); auto x = J::parseXML (arqPronto (nome)); if (! f || f->oculta || f->tipo == Tipo::dca || ! x || ! x->hasTagName ("CANALPRONTO") || x->getIntAttribute ("versao") != 1) return r; guardarFaixa (*f); if (! faixaLimpa) return r; J::XmlElement e (*faixaLimpa); const auto antes = e.getStringAttribute ("nome");
        e.deleteAllChildElementsWithTagName ("INSERT"); e.deleteAllChildElementsWithTagName ("BASICO"); e.removeAttribute ("mono"); for (int k = 0; k < x->getNumAttributes(); ++k) if (x->getAttributeName (k) != "versao") e.setAttribute (x->getAttributeName (k), x->getAttributeValue (k)); if (antes.isNotEmpty()) e.setAttribute ("nome", antes);
        int n = 0; for (auto* c : x->getChildIterator()) { if (c->hasTagName ("INSERT")) { if (++n > 8) continue; if (c->hasAttribute ("chaveDe")) if (auto* d = c->getFirstChildElement()) r.chaves.add (d->getStringAttribute ("name") + " (" + c->getStringAttribute ("chaveDe") + ")"); } e.addChildElement (new J::XmlElement (*c)); }
        int topo = 0; const bool safe = f->safe; motor.segurar (true); f->inserts.clear(); f->envios.clear(); porFaixa (e, *f, r.falta, topo); f->safe = safe; porRotas (e); autotrim.med.erase (id); motor.segurar (false); sujo = true; r.ok = true; return r;
    }
    bool apagarPronto (const J::String& n) { const bool ok = arqPronto (n).moveToTrash(); lerProntos(); return ok; }

    unsigned nCaca = 0;
    // -------- roteiro do culto: a ordem do dia. Nao guarda musica de uma semana para a outra: tom e quem canta sao de cada culto --------
    struct Momento { J::String nome, cena, nota, duvida; int tom = -1; double bpm = 0; std::vector<int> canta; std::array<J::String, 3> voz; std::map<int, float> vol; std::vector<int> mod, fora; };      // voz: ministro, back 1, back 2 (pessoas); vol: fader salvo no ensaio, por canal
    struct Voz { J::String nome; int canal = -1; J::String antes; }; std::vector<Voz> vozes;      // cada pessoa com o seu microfone, o culto inteiro. antes: o nome que o canal tinha
    std::vector<Momento> roteiro; std::map<int, float> base; int rotAtual = -1;      // mod: faders que o tecnico escolheu para esta musica; fora: voz que ele desmarcou; base: onde cada escolhido estava antes, para voltar quando a musica passa
    bool rotCala = false; float rotSuave = 1.5f; struct Marca { J::String nome; double t; }; std::vector<Marca> marcas; J::File pastaMarcas;
    int acharCena (const J::String& n) const { for (int i = 0; i < (int) cenas.size(); ++i) if (cenas[(size_t) i].nome == n) return i; return -1; }
    J::String nomeDoMomento (int k) const { if (k < 0 || k >= (int) roteiro.size()) return {}; auto& a = roteiro[(size_t) k]; return a.nome.isNotEmpty() ? a.nome : a.cena.isNotEmpty() ? a.cena : "Momento " + J::String (k + 1); }
    static const char* funcao (int i) { static const char* n[] { "Ministro", "Back 1", "Back 2" }; return n[i]; }
    int canalDa (const J::String& p) const { for (auto& v : vozes) if (v.nome.equalsIgnoreCase (p)) return v.canal; return -1; }
    void devolverNome (Voz& v) { if (auto f = motor.achar (v.canal)) f->nome = v.antes.toStdString(); v.canal = -1; v.antes.clear(); }
    void porVoz (const J::String& p0, int canal)         // da um microfone a pessoa; -1 = sem microfone
    {
        const auto p = p0.trim().substring (0, 40); if (p.isEmpty()) return; Voz* v = nullptr; for (auto& x : vozes) if (x.nome.equalsIgnoreCase (p)) v = &x; if (! v) { vozes.push_back ({ p, -1, {} }); v = &vozes.back(); }
        auto f = motor.achar (canal); if (! f || f->tipo != Tipo::canal) canal = -1; if (v->canal != canal) { if (v->canal >= 0) devolverNome (*v); if (canal >= 0) { for (auto& x : vozes) if (x.canal == canal) devolverNome (x); v->canal = canal; v->antes = J::String::fromUTF8 (f->nome.c_str()); } } nomearVozes(); sujo = true;
    }
    void tirarVoz (const J::String& p) { for (size_t i = 0; i < vozes.size(); ++i) if (vozes[i].nome.equalsIgnoreCase (p)) { devolverNome (vozes[i]); vozes.erase (vozes.begin() + (long) i); break; } for (auto& a : roteiro) for (auto& x : a.voz) if (x.equalsIgnoreCase (p)) x.clear(); sujo = true; }
    void nomearVozes() { const Momento* a = rotAtual >= 0 && rotAtual < (int) roteiro.size() ? &roteiro[(size_t) rotAtual] : nullptr; for (auto& v : vozes) if (auto f = motor.achar (v.canal)) { auto n = v.nome; if (a) for (int i = 0; i < 3; ++i) if (a->voz[(size_t) i].equalsIgnoreCase (v.nome)) { n = J::String (funcao (i)) + ": " + v.nome; break; } f->nome = n.toStdString(); } }
    // PDF do roteiro: le, mostra para conferir, e so entra quando o tecnico manda
    std::vector<Momento> lido; J::String lidoDe;
    J::String lerPdf (const J::File& f, const J::String& nome)
    {
        lido.clear(); lidoDe = nome; std::vector<::roteiro::Palavra> p; J::String e; if (! ::roteiro::palavrasDoPdf (f, p, e)) return e; for (auto& i : ::roteiro::entender (p)) { Momento a; a.nome = i.nome.substring (0, 80); a.nota = i.nota.substring (0, 200); a.tom = i.tom; a.bpm = i.bpm; for (size_t k = 0; k < i.quem.size() && k < 3; ++k) a.voz[k] = i.quem[k].substring (0, 40); a.duvida = i.duvida.joinIntoString (J::String::fromUTF8 ("   •   ")); lido.push_back (a); if (lido.size() >= 80) break; }
        return lido.empty() ? J::String::fromUTF8 ("Li o PDF, mas não achei músicas nem horários nele. Pode ser um formato que ainda não conheço.") : J::String();
    }
    int usarLido (const std::set<int>& quais, bool trocar)
    {
        if (lido.empty()) return 0; fez ("importar roteiro"); if (trocar) { roteiro.clear(); rotAtual = -1; } int n = 0; for (int i = 0; i < (int) lido.size(); ++i) if (quais.count (i)) { auto& a = lido[(size_t) i]; for (auto& v : a.voz) if (v.isNotEmpty() && ! std::any_of (vozes.begin(), vozes.end(), [&] (auto& z) { return z.nome.equalsIgnoreCase (v); })) vozes.push_back ({ v, -1, {} }); roteiro.push_back (a); ++n; } lido.clear(); nomearVozes(); sujo = true; return n;
    }
    J::String semMicrofone() { J::StringArray s; for (auto& v : vozes) if (v.canal < 0) s.add (v.nome); return s.joinIntoString (", "); }
    void resolver (Momento& a, const char* qual) { auto t = J::StringArray::fromTokens (a.duvida.replace (J::String::fromUTF8 ("   •   "), "\n"), "\n", ""); for (int i = t.size(); --i >= 0;) if (t[i].startsWith (qual)) t.remove (i); a.duvida = t.joinIntoString (J::String::fromUTF8 ("   •   ")).trim(); sujo = true; }
    void porSuave (double s) { rotSuave = std::isfinite (s) ? (float) J::jlimit (0.0, 10.0, s) : 1.5f; sujo = true; }
    static J::String txtSuave (float s) { return s <= 0 ? J::String ("na hora") : J::String (s, s == std::floor (s) ? 0 : 1).replace (".", ",") + " s"; }
    void limparRoteiro() { for (auto& v : vozes) if (v.canal >= 0) devolverNome (v); vozes.clear(); roteiro.clear(); base.clear(); rotAtual = -1; sujo = true; }
    static bool tem (const std::vector<int>& v, int i) { return std::find (v.begin(), v.end(), i) != v.end(); }
    std::vector<int> micsDe (const Momento& a) { std::vector<int> v; for (auto& p : a.voz) if (const int c = canalDa (p); c >= 0) v.push_back (c); return v; }
    std::vector<int> escolhidos (const Momento& a) { std::vector<int> v; for (int c : micsDe (a)) if (! tem (a.fora, c)) v.push_back (c); for (int c : a.mod) if (! tem (v, c) && motor.achar (c)) v.push_back (c); return v; }
    bool podeModular (const Faixa& f) const { return f.tipo != Tipo::master && ! f.oculta && (f.tipo != Tipo::canal || batizado (f) || f.entradaL >= 0); }
    void escolher (int k, const std::vector<int>& q)     // os faders desta musica: canal, grupo, efeito, matriz ou DCA
    {
        if (k < 0 || k >= (int) roteiro.size()) return; fez (U8 ("faders da música")); auto& a = roteiro[(size_t) k]; const auto mics = micsDe (a); a.mod.clear(); a.fora.clear(); for (int c : mics) if (! tem (q, c)) a.fora.push_back (c);
        for (int c : q) if (c > 0 && ! tem (mics, c) && ! tem (a.mod, c)) if (auto f = motor.achar (c)) { a.mod.push_back (c); if (k == rotAtual) base.emplace (c, f->fader.load()); } const auto e = escolhidos (a); for (auto z = a.vol.begin(); z != a.vol.end();) z = tem (e, z->first) ? std::next (z) : a.vol.erase (z); sujo = true;
    }
    bool faltaSalvar (const Momento& a) { for (int c : a.mod) if (! a.vol.count (c) && motor.achar (c)) return true; return false; }
    static J::String U8 (const char* x) { return J::String::fromUTF8 (x); }
    int salvarVolumes (int k)                            // no ensaio: guarda os faders das vozes desta musica; devolve quantos
    { if (k < 0 || k >= (int) roteiro.size()) return 0; auto& a = roteiro[(size_t) k]; std::map<int, float> n; for (int c : escolhidos (a)) if (auto f = motor.achar (c)) n[c] = f->fader.load(); if (n.empty()) return 0; a.vol = n; sujo = true; return (int) n.size(); }
    bool volumeMudou (int k) { if (k < 0 || k >= (int) roteiro.size()) return false; for (auto& [c, g] : roteiro[(size_t) k].vol) if (auto f = motor.achar (c); f && ! f->safe && std::abs (J::Decibels::gainToDecibels (f->fader.load()) - J::Decibels::gainToDecibels (g)) > .25) return true; return false; }
    J::String textoVol (const Momento& a) { J::StringArray s; for (auto& [c, g] : a.vol) if (auto f = motor.achar (c)) { J::String n = J::String::fromUTF8 (rotulo (*f).c_str()); for (auto& v : vozes) if (v.canal == c) n = v.nome; s.add (n + " " + txtVol (g)); } for (int c : a.mod) if (! a.vol.count (c)) if (auto f = motor.achar (c)) s.add (J::String::fromUTF8 (rotulo (*f).c_str()) + ": falta salvar"); return s.joinIntoString (", "); } static J::String txtVol (float g) { return g < 1e-4f ? J::String::fromUTF8 ("-∞") : J::String (J::Decibels::gainToDecibels (g), 1) + " dB"; }
    J::String quemCanta (const Momento& a) { J::StringArray s; for (auto& p : a.voz) if (p.isNotEmpty()) s.add (p + (canalDa (p) < 0 ? J::String::fromUTF8 (" (sem microfone)") : J::String())); for (int id : a.canta) if (auto f = motor.achar (id); f && ! f->oculta) s.add (J::String::fromUTF8 (rotulo (*f).c_str())); if (s.size() > 3) { const int n = s.size(); s.removeRange (2, n); s.add ("mais " + J::String (n - 2)); } return s.joinIntoString (", "); }
    void apagarMomento (int k) { if (k < 0 || k >= (int) roteiro.size()) return; roteiro.erase (roteiro.begin() + k); if (rotAtual == k) rotAtual = k - 1; else if (rotAtual > k) --rotAtual; sujo = true; }
    struct Foi { bool ok = false; J::String aviso; };
    Foi irMomento (int k)
    {
        if (k < 0 || k >= (int) roteiro.size()) return {}; struct Suave { motor::Motor& m; float s; Suave (motor::Motor& x, float y) : m (x), s (y) { if (s > 0) m.niveis (1); } ~Suave() { if (s > 0) m.niveis (2, s); } } suave (motor, rotSuave); auto U = [] (const char* s) { return J::String::fromUTF8 (s); }; const auto a = roteiro[(size_t) k]; fez ("roteiro: " + nomeDoMomento (k)); J::StringArray av; const auto esc = escolhidos (a);
        for (auto z = base.begin(); z != base.end();) if (tem (esc, z->first)) ++z; else { if (auto f = motor.achar (z->first); f && ! f->safe) f->fader = z->second; z = base.erase (z); }      // o que subiu so para a musica que passou volta ao lugar
        if (a.cena.isNotEmpty()) { const int c = acharCena (a.cena); if (c < 0) av.add ("A cena " + a.cena + U (" não existe mais.")); else if (c != cenaAtual) { if (const int f = carregarCena (c); f > 0) av.add (J::String (f) + U (" plugins da cena não estão mais no canal.")); } }      // a mesma cena que ja esta no ar nao e chamada de novo: nao perde o que voce mexeu
        if (a.tom >= 0) { Atalho t; t.tipo = Atalho::tom; t.valor = a.tom; tomNaoFoi.clear(); if (! aplicarTom (t) && tomNaoFoi.empty()) av.add (U ("Nenhum afinador na mesa para mudar o tom.")); } if (a.bpm > 0) relogio.bpm = a.bpm;
        std::set<int> abre (a.canta.begin(), a.canta.end()); J::StringArray semMic; for (auto& p : a.voz) if (p.isNotEmpty()) { if (const int c = canalDa (p); c >= 0) { abre.insert (c); if (auto f = motor.achar (c); f && f->safe) av.add (p + U (" está em SAFE: o volume não muda.")); } else semMic.add (p); } if (semMic.size()) av.add ("Sem microfone: " + semMic.joinIntoString (", ") + ".");
        if (! abre.empty()) { if (rotCala) { std::set<int> todasV; for (auto& o : roteiro) todasV.insert (o.canta.begin(), o.canta.end()); for (auto& v : vozes) if (v.canal >= 0) todasV.insert (v.canal); for (int id : todasV) if (! abre.count (id)) if (auto f = motor.achar (id)) f->mudo = true; } for (int id : abre) if (auto f = motor.achar (id)) f->mudo = false; }
        for (int i = 0; i < 3; ++i) if (const int c = canalDa (a.voz[(size_t) i]); c >= 0 && tem (esc, c)) if (auto f = motor.achar (c); f && ! f->safe)      // volume: o salvo nesta musica; se nao ha, o da mesma pessoa na mesma funcao em outra; se nao ha, nao mexe
        {
            if (auto z = a.vol.find (c); z != a.vol.end()) { f->fader = z->second; continue; } const int n = (int) roteiro.size(); for (int d = 1; d < n; ++d) { bool foi = false; for (int j : { k - d, k + d }) if (! foi && j >= 0 && j < n) { auto& o = roteiro[(size_t) j]; if (auto z = o.vol.find (c); z != o.vol.end() && o.voz[(size_t) i].equalsIgnoreCase (a.voz[(size_t) i])) { f->fader = z->second; foi = true; } } if (foi) break; }
        }
        const auto mics = micsDe (a); for (int c : a.mod) if (! tem (mics, c)) if (auto f = motor.achar (c)) { const auto n = U (rotulo (*f).c_str()); if (f->safe) { av.add (n + U (" está em SAFE: o volume não muda.")); continue; } base.emplace (c, f->fader.load()); if (auto z = a.vol.find (c); z != a.vol.end()) f->fader = z->second; if (f->mudo) av.add (n + U (" está no mute.")); }
        rotAtual = k; nomearVozes(); sujo = true; marcar (nomeDoMomento (k)); Foi r; r.ok = true; r.aviso = av.joinIntoString (" "); return r;
    }
    void marcar (const J::String& n)                     // gravando: a troca vira um trecho da gravacao, ja com o nome
    {
        if (! gravador.gravando()) return; const auto p = gravador.pastaAtual(); if (p != pastaMarcas) { pastaMarcas = p; marcas.clear(); } marcas.push_back ({ n, gravador.agora() }); J::XmlElement x ("TRECHOS"); for (size_t i = 0; i < marcas.size(); ++i) { auto* e = x.createNewChildElement ("TRECHO"); e->setAttribute ("nome", marcas[i].nome); e->setAttribute ("a", marcas[i].t); e->setAttribute ("b", i + 1 < marcas.size() ? marcas[i + 1].t : 1e7); } gravarSeguro (x, p.getChildFile ("trechos.xml"));
    }
    void guardarRoteiro (J::XmlElement& x) const { if (roteiro.empty() && vozes.empty() && ! rotCala && rotSuave == 1.5f) return; auto* r = x.createNewChildElement ("ROTEIRO"); for (auto& v : vozes) { auto* e = r->createNewChildElement ("V"); e->setAttribute ("nome", v.nome); e->setAttribute ("canal", v.canal); if (v.antes.isNotEmpty()) e->setAttribute ("antes", v.antes); } r->setAttribute ("em", rotAtual); if (rotCala) r->setAttribute ("cala", 1); r->setAttribute ("suave", rotSuave); for (auto& a : roteiro) { auto* e = r->createNewChildElement ("M"); e->setAttribute ("nome", a.nome); if (a.cena.isNotEmpty()) e->setAttribute ("cena", a.cena); if (a.nota.isNotEmpty()) e->setAttribute ("nota", a.nota); if (a.duvida.isNotEmpty()) e->setAttribute ("duvida", a.duvida); if (a.tom >= 0) e->setAttribute ("tom", a.tom); if (a.bpm > 0) e->setAttribute ("bpm", a.bpm); J::StringArray c; for (int i : a.canta) c.add (J::String (i)); if (c.size()) e->setAttribute ("canta", c.joinIntoString (" ")); for (int i = 0; i < 3; ++i) if (a.voz[(size_t) i].isNotEmpty()) e->setAttribute ("voz" + J::String (i), a.voz[(size_t) i]); J::StringArray w; for (auto& [id, g] : a.vol) w.add (J::String (id) + ":" + J::String (g, 5)); if (w.size()) e->setAttribute ("vol", w.joinIntoString (" ")); auto ids = [&] (const char* n, const std::vector<int>& v) { J::StringArray t; for (int i : v) t.add (J::String (i)); if (t.size()) e->setAttribute (n, t.joinIntoString (" ")); }; ids ("mod", a.mod); ids ("fora", a.fora); } J::StringArray bs; for (auto& [id, g] : base) bs.add (J::String (id) + ":" + J::String (g, 5)); if (bs.size()) r->setAttribute ("base", bs.joinIntoString (" ")); }
    void lerRoteiro (const J::XmlElement& x) { roteiro.clear(); base.clear(); vozes.clear(); rotAtual = -1; rotCala = false; rotSuave = 1.5f; auto* r = x.getChildByName ("ROTEIRO"); if (! r) return; rotCala = r->getBoolAttribute ("cala"); porSuave (r->getDoubleAttribute ("suave", 1.5)); for (auto* e : r->getChildWithTagNameIterator ("V")) if (const auto n = e->getStringAttribute ("nome"); n.isNotEmpty()) vozes.push_back ({ n, e->getIntAttribute ("canal", -1), e->getStringAttribute ("antes") }); for (auto* e : r->getChildWithTagNameIterator ("M")) { Momento a; a.nome = e->getStringAttribute ("nome"); a.cena = e->getStringAttribute ("cena"); a.nota = e->getStringAttribute ("nota"); a.duvida = e->getStringAttribute ("duvida"); a.tom = J::jlimit (-1, 24, e->getIntAttribute ("tom", -1)); a.bpm = e->getDoubleAttribute ("bpm"); if (a.bpm < 30 || a.bpm > 300) a.bpm = 0; for (auto& s : J::StringArray::fromTokens (e->getStringAttribute ("canta"), false)) if (s.getIntValue() > 0) a.canta.push_back (s.getIntValue()); for (int i = 0; i < 3; ++i) a.voz[(size_t) i] = e->getStringAttribute ("voz" + J::String (i)); for (auto& s : J::StringArray::fromTokens (e->getStringAttribute ("vol"), false)) if (const int c = s.getIntValue(); c > 0 && s.contains (":")) a.vol[c] = J::jlimit (0.f, 3.2f, s.fromFirstOccurrenceOf (":", false, false).getFloatValue()); auto ids = [&] (const char* n, std::vector<int>& v) { for (auto& s : J::StringArray::fromTokens (e->getStringAttribute (n), false)) if (const int c = s.getIntValue(); c > 0 && ! tem (v, c)) v.push_back (c); }; ids ("mod", a.mod); ids ("fora", a.fora); roteiro.push_back (a); } for (auto& s : J::StringArray::fromTokens (r->getStringAttribute ("base"), false)) if (const int c = s.getIntValue(); c > 0 && s.contains (":")) base[c] = J::jlimit (0.f, 3.2f, s.fromFirstOccurrenceOf (":", false, false).getFloatValue()); rotAtual = J::jlimit (-1, (int) roteiro.size() - 1, r->getIntAttribute ("em", -1)); }

    // -------- cacar microfonia: uma linha propria escuta os canais ligados e faz o corte, mesmo com a tela ocupada --------
    struct Caca : J::Thread
    {
        struct Um { FaixaPtr f; motor::Farejador q; }; std::map<int, std::unique_ptr<Um>> v; J::CriticalSection tr; std::atomic<double> sr { 48000 }; struct Aviso { int id; float hz, db; }; std::vector<Aviso> novos; std::atomic<bool> mudou { false };
        Caca() : Thread ("caca microfonia") {} ~Caca() override { stopThread (2000); }
        void ver (const std::vector<FaixaPtr>& fs) { const J::ScopedLock g (tr); std::set<int> tem; for (auto& f : fs) if (f->caca || f->cortes.quantos()) { tem.insert (f->id); auto& u = v[f->id]; if (! u || u->f != f) { u = std::make_unique<Um>(); u->f = f; } f->cortes.ouvir = f->caca.load(); } else f->cortes.ouvir = false; for (auto i = v.begin(); i != v.end();) i = tem.count (i->first) ? std::next (i) : v.erase (i); if (! v.empty() && ! isThreadRunning()) startThread (Priority::high); if (v.empty() && isThreadRunning()) signalThreadShouldExit(); }
        void run() override { while (! threadShouldExit()) { { const J::ScopedLock g (tr); const auto t = J::Time::getMillisecondCounter(); for (auto& [id, u] : v) { if (u->f->caca) if (const float hz = u->q.olhar (u->f->cortes, sr); hz > 0) if (const float db = u->q.cortar (u->f->cortes, hz, t); db < 0) { novos.push_back ({ id, hz, db }); mudou = true; } const int n = u->f->cortes.quantos(); motor::Farejador::soltar (u->f->cortes, t); if (n != u->f->cortes.quantos()) mudou = true; } } wait (20); } }
        float cortar (const FaixaPtr& f, float hz) { const J::ScopedLock g (tr); auto& u = v[f->id]; if (! u || u->f != f) { u = std::make_unique<Um>(); u->f = f; } mudou = true; return u->q.cortar (f->cortes, hz, J::Time::getMillisecondCounter(), true); }
    } caca;
    void porCaca (const FaixaPtr& f, bool on) { f->caca = on; caca.ver (todas()); sujo = true; }
    float cortarAqui (const FaixaPtr& f, float hz) { const float d = caca.cortar (f, hz); caca.ver (todas()); sujo = true; return d; }
    void soltarCorte (Faixa& f, int k) { const J::ScopedLock g (caca.tr); for (int i = 0; i < motor::Cortes::N; ++i) if (k < 0 || k == i) { auto& u = f.cortes.v[(size_t) i]; u.db = 0; u.hz = 0; u.fixo = false; } sujo = true; }
    void prenderCorte (Faixa& f, int k, bool s) { if (k >= 0 && k < motor::Cortes::N) { auto& u = f.cortes.v[(size_t) k]; u.fixo = s; u.t = J::Time::getMillisecondCounter(); sujo = true; } }
    static J::String textoCortes (const Faixa& f) { J::StringArray s; for (auto& u : f.cortes.v) if (u.hz > 0) s.add (J::String (u.hz.load(), 1) + ":" + J::String (u.db.load(), 1) + ":" + (u.fixo ? "1" : "0")); return s.joinIntoString (" "); }
    static void lerCortes (const J::XmlElement& e, Faixa& f) { f.caca = e.getBoolAttribute ("caca"); auto s = J::StringArray::fromTokens (e.getStringAttribute ("cortes"), false); for (int i = 0; i < motor::Cortes::N; ++i) { auto& u = f.cortes.v[(size_t) i]; auto p = J::StringArray::fromTokens (s[i], ":", ""); const float hz = p[0].getFloatValue(); if (hz >= 20 && hz <= 20000) { u.db = J::jlimit (motor::Cortes::fundo, 0.f, p[1].getFloatValue()); u.fixo = p[2] == "1"; u.t = J::Time::getMillisecondCounter(); u.hz = hz; } else { u.db = 0; u.hz = 0; u.fixo = false; } } }
    int cortesNaMesa() { int n = 0; for (auto& f : todas()) n += f->cortes.quantos(); return n; }

    // -------- volume do P.A. em LUFS, o dia inteiro. O dia vira as 5 da manha, para vigilia e reveillon nao partirem no meio --------
    motor::Volume vol; J::String volDia; J::uint32 tVol = 0; static J::File pastaVolume() { return pastaDados().getChildFile ("volume"); } static J::Time agoraVol() { return J::Time::getCurrentTime() - J::RelativeTime::hours (5); }
    void passoVolume()
    {
        const auto h = agoraVol(); const auto d = h.formatted ("%Y-%m-%d"); if (d != volDia) { if (volDia.isNotEmpty()) salvarVolume(); volDia = d; vol.zerar(); lerVolume(); } vol.ler (motor.volume, h.getHours() * 60 + h.getMinutes(), temSom && ! gravador.tocando() && ! motor.sinal.ativo() && ! testando); if (vol.mudou && J::Time::getMillisecondCounter() - tVol > 30000) salvarVolume();
    }
    void salvarVolume() { tVol = J::Time::getMillisecondCounter(); vol.mudou = false; if (vol.dia < -100 && vol.curva.empty()) return; J::XmlElement x ("VOLUME"); x.setAttribute ("maior", vol.maior); J::String h, c; for (int i = 0; i < motor::Volume::H; ++i) if (vol.hist[(size_t) i]) h << i << ":" << (int) vol.hist[(size_t) i] << " "; for (auto& q : vol.curva) c << q.min << ":" << J::String (q.lu, 1) << " "; x.setAttribute ("h", h); x.setAttribute ("c", c); pastaVolume().createDirectory(); gravarSeguro (x, pastaVolume().getChildFile (volDia + ".xml")); }
    void lerVolume() { auto x = J::parseXML (pastaVolume().getChildFile (volDia + ".xml")); if (! x || ! x->hasTagName ("VOLUME")) return; vol.maior = (float) x->getDoubleAttribute ("maior", -120); for (auto& s : J::StringArray::fromTokens (x->getStringAttribute ("h"), false)) if (const int i = s.getIntValue(), n = s.fromFirstOccurrenceOf (":", false, false).getIntValue(); i >= 0 && i < motor::Volume::H && n > 0) vol.hist[(size_t) i] = (unsigned) n; for (auto& s : J::StringArray::fromTokens (x->getStringAttribute ("c"), false)) if (s.contains (":")) vol.curva.push_back ({ s.getIntValue(), s.fromFirstOccurrenceOf (":", false, false).getFloatValue() }); vol.contar(); vol.mudou = false; }
    J::String avisoSinal() { auto U = [] (const char* s) { return J::String::fromUTF8 (s); }; auto& f = *motor.master; return ! temSom ? U ("Sem placa tocando: nada vai sair.") : f.mudo ? U ("O MASTER está mutado: solte o MUTE para ouvir.") : f.fader < .001f ? U ("O fader do MASTER está fechado: suba para ouvir.") : f.saidaFis < 0 ? U ("O MASTER está sem saída. Veja em Rotas > Saídas.") : J::String(); }

    // -------- patch: quais entradas da placa vao em cada canal e por onde cada coisa sai. Um arquivo por igreja --------
    static J::File pastaPatches() { return pastaDados().getChildFile ("patches"); } static J::File arqPatch (const J::String& n) { return pastaPatches().getChildFile (J::File::createLegalFileName (n).trim() + ".patch"); }
    J::StringArray patches; J::String patchAtual; void lerPatches() { patches.clear(); for (auto& f : pastaPatches().findChildFiles (J::File::findFiles, false, "*.patch")) patches.add (f.getFileNameWithoutExtension()); patches.sortNatural(); }
    std::unique_ptr<J::XmlElement> xmlPatch()
    {
        auto x = std::make_unique<J::XmlElement> ("PATCH"); x->setAttribute ("versao", 1); x->setAttribute ("fone", motor.foneFis.load());
        for (auto& f : todas()) { if (f->tipo == Tipo::dca) continue; auto* e = x->createNewChildElement ("F"); e->setAttribute ("id", f->id); e->setAttribute ("nome", J::String::fromUTF8 (rotulo (*f).c_str())); if (f->tipo == Tipo::canal) { e->setAttribute ("eL", f->entradaL); e->setAttribute ("eR", f->entradaR); } e->setAttribute ("fis", f->saidaFis.load()); if (f->tipo != Tipo::canal) { e->setAttribute ("atraso", J::String (f->atrasoMs.load(), 2)); e->setAttribute ("alinhar", f->alinhar ? 1 : 0); } } x->setAttribute ("n", x->getNumChildElements()); return x;
    }
    bool salvarPatch (const J::String& nome)
    {
        const auto arq = arqPatch (nome); if (arq.getFileNameWithoutExtension().isEmpty()) return false; auto x = xmlPatch(); if (auto* d = placa.getCurrentAudioDevice()) { x->setAttribute ("placa", d->getName()); x->setAttribute ("entradas", d->getInputChannelNames().size()); x->setAttribute ("saidas", d->getOutputChannelNames().size()); }
        pastaPatches().createDirectory(); const bool ok = gravarSeguro (*x, arq); if (ok) { patchAtual = arq.getFileNameWithoutExtension(); sujo = true; } lerPatches(); return ok;
    }
    static J::String infoPatch (const J::String& n) { auto x = J::parseXML (arqPatch (n)); if (! x) return "arquivo com defeito"; int c = 0; for (auto* e : x->getChildWithTagNameIterator ("F")) c += e->getIntAttribute ("eL", -1) >= 0; const auto p = x->getStringAttribute ("placa"); return (p.isEmpty() ? J::String() : p + ", ") + J::String (c) + " canais com entrada"; }
    struct Trocado { bool ok = false; J::String aviso; };
    Trocado porPatch (const J::String& nome)                // so entradas, saidas e delay de saida. Plugins, faders, cenas, nomes e mutes ficam
    {
        auto x = J::parseXML (arqPatch (nome)); if (! x || ! x->hasTagName ("PATCH") || x->getNumChildElements() < 1 || x->getNumChildElements() != x->getIntAttribute ("n")) return {}; /* arquivo cortado: nao mexe em nada */ auto U = [] (const char* s) { return J::String::fromUTF8 (s); }; fez ("patch: " + nome); motor.segurar (true); std::set<int> tem; auto* d = placa.getCurrentAudioDevice(); const int ne = d ? d->getInputChannelNames().size() : 256, ns = d ? d->getOutputChannelNames().size() : 256; int foraE = 0, foraS = 0;
        for (auto* e : x->getChildWithTagNameIterator ("F"))
        {
            auto f = motor.achar (e->getIntAttribute ("id")); if (! f || f->tipo == Tipo::dca) continue; tem.insert (f->id); if (f->tipo == Tipo::canal && e->hasAttribute ("eL")) { const int l = J::jlimit (-1, 255, e->getIntAttribute ("eL", -1)), r = J::jlimit (-1, 255, e->getIntAttribute ("eR", -1)); motor.definirEntrada (*f, l, l < 0 ? -1 : r); foraE += std::max (l, r) >= ne; }
            f->saidaFis = J::jlimit (-1, 254, e->getIntAttribute ("fis", -1)); foraS += f->saidaFis >= ns; if (f->tipo != Tipo::canal) { motor.definirAtraso (*f, (float) e->getDoubleAttribute ("atraso")); motor.definirAlinhar (*f, e->getBoolAttribute ("alinhar")); }
        }
        for (auto& f : motor.faixas) if (f->tipo == Tipo::canal && ! tem.count (f->id)) motor.definirEntrada (*f, -1, -1);      // canal criado depois do patch: sem entrada, para nao ficar com a do outro lugar
        motor.foneFis = J::jlimit (-1, 254, x->getIntAttribute ("fone", -1)); if (motor.foneFis < 0 && motor.master->saidaFis >= 0) motor.limparSolo(); motor.segurar (false); patchAtual = arqPatch (nome).getFileNameWithoutExtension(); sujo = true; Trocado t; t.ok = true; J::StringArray a; const auto p = x->getStringAttribute ("placa"); if (d && p.isNotEmpty() && p != d->getName()) a.add (U ("Este patch foi feito com a placa ") + p + U (" e agora está aberta a ") + d->getName() + ".");
        if (foraE) a.add (J::String (foraE) + (foraE == 1 ? " canal usa" : " canais usam") + U (" entrada que esta placa não tem.")); if (foraS) a.add (J::String (foraS) + (foraS == 1 ? U (" saída não existe") : U (" saídas não existem")) + " nesta placa."); if (const int q = cortesNaMesa()) a.add (U ("Há ") + J::String (q) + (q == 1 ? " corte" : " cortes") + U (" de microfonia de antes. Se mudou de lugar, solte em cada canal.")); t.aviso = a.joinIntoString (" "); return t;
    }
    bool patchMudou() { if (patchAtual.isEmpty()) return false; auto x = J::parseXML (arqPatch (patchAtual)); if (! x) return true; auto y = xmlPatch(); auto k = [] (const J::XmlElement& z) { J::String s; s << z.getIntAttribute ("fone", -1) << ";"; for (auto* e : z.getChildWithTagNameIterator ("F")) { const int l = e->getIntAttribute ("eL", -1), f = e->getIntAttribute ("fis", -1); if (l >= 0 || f >= 0) s << e->getIntAttribute ("id") << ":" << l << "," << e->getIntAttribute ("eR", -1) << "," << f << "," << J::String (e->getDoubleAttribute ("atraso"), 2) << (e->getBoolAttribute ("alinhar") ? "a;" : ";"); } return s; }; return k (*x) != k (*y); }
    bool apagarPatch (const J::String& n) { const bool ok = arqPatch (n).moveToTrash() || arqPatch (n).deleteFile(); if (n == patchAtual) { patchAtual.clear(); sujo = true; } lerPatches(); return ok; }
    bool renomearPatch (const J::String& a, const J::String& b) { const auto z = arqPatch (b); if (b.isEmpty() || z.getFileNameWithoutExtension().isEmpty() || z.existsAsFile() || ! arqPatch (a).moveFileTo (z)) return false; if (a == patchAtual) { patchAtual = z.getFileNameWithoutExtension(); sujo = true; } lerPatches(); return true; }
    void ligarSequencia (const std::vector<int>& ids, int ent, int total) { motor.segurar (true); for (int id : ids) if (auto f = motor.achar (id); f && f->tipo == Tipo::canal) { const int st = f->entradaR >= 0; if (ent < 0 || ent + st >= total) break; motor.definirEntrada (*f, ent, st ? ent + 1 : -1); ent += 1 + st; } motor.segurar (false); sujo = true; }
    // medidor de cada entrada da placa: so mede enquanto alguem olha
    std::array<std::atomic<float>, 256> picoE {}; std::atomic<bool> medeE { false }; J::uint32 tOlhaE = 0; std::array<float, 256> visE {}; std::array<J::uint32, 256> comSom {}, somDe {}; void verEntradas() { tOlhaE = J::Time::getMillisecondCounter(); medeE = true; }
    struct Achar { bool on = false; J::uint32 t = 0, tq = 0; int qual = -1; std::array<float, 256> base {}, sobe {}; std::set<int> nao; bool calma() const { return J::Time::getMillisecondCounter() - t < 1200; } } achar; void acharComecar() { achar = {}; achar.on = true; achar.t = J::Time::getMillisecondCounter(); achar.base.fill (-60.f); verEntradas(); } void acharNao() { if (achar.qual >= 0) achar.nao.insert (achar.qual); achar.qual = -1; achar.tq = 0; achar.sobe.fill (0.f); }
    bool orfa (int i) const { return comSom[(size_t) i] && comSom[(size_t) i] - somDe[(size_t) i] > 700 && J::Time::getMillisecondCounter() - comSom[(size_t) i] < 3000; }      // som de verdade, nao um estalo
    void passoEntradas()
    {
        const auto t = J::Time::getMillisecondCounter(); if (! medeE) return; if (t - tOlhaE > 4000) { medeE = false; achar.on = false; visE.fill (0.f); comSom.fill (0); return; }
        for (size_t i = 0; i < 256; ++i) { const float p = picoE[i].exchange (0.f); visE[i] = std::max (p, visE[i] * .86f); const float db = p > 1e-6f ? 20 * std::log10 (p) : -120.f; if (db > -50) { if (t - comSom[i] > 1500) somDe[i] = t; comSom[i] = t; } if (! achar.on) continue; if (achar.calma()) achar.base[i] = std::max (achar.base[i], db); else if (achar.qual < 0 && ! achar.nao.count ((int) i)) { const float s = db - achar.base[i]; if (s > 12 && db > -45) { achar.sobe[i] = std::max (achar.sobe[i], s); if (! achar.tq) achar.tq = t; } } }
        if (achar.on && achar.qual < 0 && achar.tq && t - achar.tq > 900) { size_t k = 0; for (size_t i = 1; i < 256; ++i) if (achar.sobe[i] > achar.sobe[k]) k = i; achar.qual = (int) k; }      // espera um instante: o que mais subiu ganha, nao o primeiro vazamento
    }
    static bool batizado (const Faixa& f) { return ! f.nome.empty() && f.nome != "CH " + std::to_string (f.id); }      // "CH 29" e nome de fabrica
    J::StringArray avisosPatch()
    {
        auto U = [] (const char* s) { return J::String::fromUTF8 (s); }; J::StringArray v, orf, sem, dup, fora; std::map<int, J::StringArray> uso; auto* d = placa.getCurrentAudioDevice(); const int ne = d ? d->getInputChannelNames().size() : 256; auto junta = [] (J::StringArray a) { const int n = a.size(); if (n > 5) { a.removeRange (5, n); a.add ("mais " + J::String (n - 5)); } return a.joinIntoString (", "); };
        for (auto& f : motor.faixas) if (f->tipo == Tipo::canal && ! f->oculta) { const auto n = U (rotulo (*f).c_str()); if (f->entradaL < 0) { if (batizado (*f)) sem.add (n); } else { uso[f->entradaL].add (n); if (f->entradaR >= 0) uso[f->entradaR].add (n); if (std::max (f->entradaL, f->entradaR) >= ne) fora.add (n); } } for (int i = 0; i < std::min (256, ne); ++i) if (orfa (i) && ! uso.count (i)) orf.add (J::String (i + 1)); for (auto& [i, a] : uso) if (a.size() > 1) dup.add (J::String (i + 1) + " (" + a.joinIntoString (" e ") + ")");
        if (fora.size()) v.add (U ("Entrada que a placa não tem: ") + junta (fora)); if (orf.size()) v.add ("Com som e sem canal: " + junta (orf)); if (dup.size()) v.add ("Entrada em dois canais: " + junta (dup)); if (sem.size()) v.add ("Sem entrada: " + junta (sem)); return v;
    }

    // -------- conferencia antes do culto --------
    enum Nota { erro, olhar, info, certo }; struct Ponto { Nota n; J::String t, d; int id = -1; };
    std::map<int, float> confPico; J::uint32 confDe = 0, confAte = 0; float cpuPicoConf = 0;       // so mede enquanto alguem olha
    void conferindo (bool recomecar = false) { const auto t = J::Time::getMillisecondCounter(); if (recomecar || ! confAte || t > confAte) { confPico.clear(); confDe = t; cpuPicoConf = 0; } confAte = t + 8000; }
    void passoConf() { if (! confAte || J::Time::getMillisecondCounter() > confAte) return; for (auto& f : motor.faixas) if (f->tipo == Tipo::canal) { auto& p = confPico[f->id]; p = std::max ({ p, f->vis[0], f->vis[1] }); } if (J::Time::getMillisecondCounter() - confDe > 1500) cpuPicoConf = std::max (cpuPicoConf, (float) placa.getCpuUsage()); }
    enum { irPlaca = 9001, irEntradas, irFalhas, irFaders };      // pontos que levam a uma janela, e nao a um canal
    std::vector<Ponto> conferir()
    {
        std::vector<Ponto> v; auto U = [] (const char* s) { return J::String::fromUTF8 (s); }; auto nome = [&] (const Faixa& f) { return U (rotulo (f).c_str()); }; auto lista = [] (const J::StringArray& a) { J::StringArray b (a); const int n = b.size(); if (n > 10) { b.removeRange (10, n); b.add ("mais " + J::String (n - 10)); } return b.joinIntoString (", "); }; auto diz = [&] (Nota n, const J::String& t, const J::String& d = {}, int id = -1) { v.push_back ({ n, t, d, id }); };
        const auto fechado = [] (const Faixa& f) { return f.fader < .001f; }; auto* d = placa.getCurrentAudioDevice(); const int ne = d ? d->getInputChannelNames().size() : 0, ns = d ? d->getOutputChannelNames().size() : 0;
        // placa
        if (! d) diz (erro, U ("Nenhuma placa de som"), U ("Clique aqui para escolher."), irPlaca); else if (! certa) diz (erro, U ("A placa não é a de sempre: ") + d->getName(), U ("O som está cortado por segurança. Confira o cabo ou o Dante, ou clique aqui para usar esta."), irPlaca); else if (testando) diz (erro, U ("O teste da sessão está rodando"), U ("O P.A. está mudo até ele acabar.")); else if (! temSom) diz (erro, U ("A placa parou de responder: ") + d->getName(), U ("O som não está passando. Confira o cabo ou o Dante."), irPlaca);
        else { const int b = d->getCurrentBufferSizeSamples(); diz (certo, "Placa: " + d->getName(), J::String (d->getCurrentSampleRate() / 1000, 1) + " kHz, buffer " + J::String (b) + U (". Latência total ") + J::String (latenciaMs(), 1) + " ms.", irPlaca); }
        // saida
        { auto& f = *motor.master; const int s = f.saidaFis; if (f.mudo) diz (erro, U ("O MASTER está mutado"), {}, 0); if (fechado (f)) diz (erro, U ("O fader do MASTER está fechado"), {}, 0); if (s < 0) diz (erro, U ("O MASTER não sai por nenhuma saída da placa"), {}, 0); else if (d && s >= ns) diz (erro, U ("O MASTER sai pela saída ") + J::String (s + 1) + U (", que esta placa não tem"), U ("Ela tem ") + J::String (ns) + U (" saídas."), 0); if (! f.mudo && ! fechado (f) && s >= 0 && s < ns) diz (certo, "MASTER aberto", U ("Saída ") + J::String (s + 1) + "/" + J::String (s + 2) + ", fader em " + J::String (20 * std::log10 (std::max (1e-6f, f.fader.load())), 1) + " dB."); if (! f.limLig) diz (olhar, U ("O limiter final está desligado"), U ("Ele protege o P.A. de um pico."), 0); }
        if (gravador.tocando()) diz (erro, U ("Uma gravação está tocando"), U ("Os microfones estão fora da mesa. Aperte PLAY para parar."));
        { J::StringArray s; int id = -1; for (auto& f : todas()) if (f->solo && ! f->oculta) { s.add (nome (*f)); if (id < 0) id = f->id; } if (s.size()) diz (soloPA && motor.foneFis < 0 ? erro : olhar, "Solo ligado: " + lista (s), motor.foneFis < 0 ? U ("O P.A. pode estar tocando só isso.") : J::String(), id); }
        // entradas
        std::set<int> uso; J::StringArray semSom, estoura, naoTem, dupla, mut; int id1 = -1, id2 = -1, id3 = -1, id4 = -1, com = 0, ligados = 0; std::map<int, FaixaPtr> dono; const bool jaDeu = J::Time::getMillisecondCounter() - confDe > 3000;
        for (auto& f : motor.faixas) if (f->tipo == Tipo::canal && ! f->oculta && f->entradaL >= 0)
        {
            const int a = f->entradaL, b = f->entradaR; if (d && std::max (a, b) >= ne) { naoTem.add (nome (*f) + " (" + J::String (std::max (a, b) + 1) + ")"); if (id1 < 0) id1 = f->id; continue; } for (int e : { a, b }) if (e >= 0) { if (auto q = dono.find (e); q != dono.end() && q->second != f) { dupla.addIfNotAlreadyThere (nome (*q->second) + " e " + nome (*f) + " (" + J::String (e + 1) + ")"); if (id4 < 0) id4 = f->id; } dono[e] = f; }
            if (f->mudo) mut.add (nome (*f)); ++ligados; const auto p = confPico.count (f->id) ? confPico[f->id] : 0.f; if (p >= .004f) ++com; else { semSom.add (nome (*f)); if (id2 < 0) id2 = f->id; } if (p > .97f) { estoura.add (nome (*f)); if (id3 < 0) id3 = f->id; }
        }
        if (naoTem.size()) diz (erro, U ("Entrada que esta placa não tem: ") + lista (naoTem), U ("Ela tem ") + J::String (ne) + U (" entradas. Esses canais ficam mudos."), id1); if (estoura.size()) diz (erro, U ("Estourando na entrada: ") + lista (estoura), U ("Baixe o ganho na mesa. O trim daqui não resolve."), id3); if (dupla.size()) diz (olhar, "Dois canais na mesma entrada: " + lista (dupla), {}, id4);
        if (! ligados && naoTem.isEmpty()) diz (erro, U ("Nenhum canal tem entrada"), U ("Clique aqui para escolher as entradas."), irEntradas); else if (ligados && d) { if (semSom.size()) diz (olhar, "Ainda sem som: " + lista (semSom), J::String (com) + " de " + J::String (ligados) + (jaDeu ? U (" canais já deram som. Toque ou fale em cada um: ele sai desta lista na hora.") : J::String (" canais. Ouvindo...")), id2); else diz (certo, U ("Todos os canais com entrada deram som"), J::String (ligados) + (ligados == 1 ? " canal." : " canais.")); }
        // caminho
        { J::StringArray s, z; int a = -1, b = -1; std::set<int> usa; for (auto& f : motor.faixas) if (f->tipo == Tipo::canal && f->entradaL >= 0) for (int k = f->saida, n = 0; k > 0 && n < 20 && usa.insert (k).second; ++n) { auto q = motor.achar (k); if (! q) break; k = q->saida; } for (int k : usa) if (auto q = motor.achar (k)) { if (q->mudo) { s.add (nome (*q)); if (a < 0) a = k; } else if (fechado (*q)) { z.add (nome (*q)); if (b < 0) b = k; } }
          for (auto& q : motor.dca) if (! q->oculta) { bool tem = false; for (auto& f : motor.faixas) tem |= (f->dcas >> (q->id - 401) & 1u) != 0; if (tem && q->mudo) { s.add ("DCA " + nome (*q)); if (a < 0) a = q->id; } else if (tem && fechado (*q)) { z.add ("DCA " + nome (*q)); if (b < 0) b = q->id; } }
          if (s.size()) diz (olhar, "Mutado no caminho do P.A.: " + lista (s), {}, a); if (z.size()) diz (olhar, "Fader fechado no caminho do P.A.: " + lista (z), {}, b); if (s.isEmpty() && z.isEmpty()) diz (certo, "Grupos e DCAs abertos"); if (mut.size()) diz (info, "Canais mutados: " + lista (mut), U ("Só para lembrar.")); }
        // plugins
        { J::StringArray f1, f2; int a = -1, b = -1, n = 0; for (auto& f : todas()) for (auto& i : f->inserts) { ++n; if (! plug (i)->inst) { f1.add (plug (i)->desc.name + " em " + nome (*f)); if (a < 0) a = f->id; } else if (i->falhou) { f2.add (plug (i)->desc.name + " em " + nome (*f)); if (b < 0) b = f->id; } }
          if (pend.size()) diz (olhar, "Abrindo os plugins: faltam " + J::String ((int) pend.size())); else if (f1.size()) diz (erro, U ("Plugin que não abriu: ") + lista (f1), modoSeguro ? U ("O programa abriu em modo seguro, sem plugins. Feche e abra de novo.") : U ("O som passa sem ele."), a); if (f2.size()) diz (erro, "Plugin isolado por defeito: " + lista (f2), U ("Clique na luz dele para religar."), b); if (n && f1.isEmpty() && f2.isEmpty() && pend.empty()) diz (certo, "Plugins abertos", J::String (n) + (n == 1 ? " plugin." : " plugins.")); }
        // folga
        if (d && temSom) { const int c = J::roundToInt (cpuPicoConf * 100), fa = falhasNoMinuto(); if (c >= 85) diz (erro, "Processador no limite: " + J::String (c) + "%", U ("Aumente o buffer ou deixe plugins inativos."), irFalhas); else if (c >= 65) diz (olhar, "Processador alto: " + J::String (c) + "%", U ("Com a banda toda tocando pode passar do ponto."), irFalhas); else diz (certo, "Processador com folga: " + J::String (c) + "%"); if (fa > 0) diz (olhar, J::String (fa) + (fa == 1 ? " falha" : " falhas") + U (" de áudio no último minuto"), U ("Clique aqui para ver a causa."), irFalhas); }
        if (const auto fq = superficie.faltando(); fq.size()) diz (olhar, U ("Faders desligados: ") + fq.joinIntoString (", "), U ("O controlador não está conectado. A mesa segue funcionando pela tela."), irFaders);
        // disco e energia
        { int n = 0; for (auto& f : motor.faixas) if (f->tipo == Tipo::canal && f->entradaL >= 0 && ! semGravar.count (f->id)) ++n; n += gravPA ? 2 : 0; if (n && ! gravador.gravando()) { const double h = gravador.cabe (ondeGravar(), n) / 3600; diz (h < 3 ? olhar : certo, h < .1 ? U ("Sem espaço para gravar") : U ("Espaço para gravar: ") + (h < 1 ? J::String ((int) (h * 60)) + " min" : J::String ((int) h) + " h"), ondeGravar().getFullPathName()); } else if (gravador.gravando()) diz (certo, "Gravando"); }
        if (naoGravou) diz (erro, U ("A sessão não está sendo salva"), U ("O disco recusou o arquivo. Confira o espaço livre.")); if (! naTomada()) diz (olhar, U ("O Mac está na bateria"), U ("Ligue o carregador: na bateria ele fica mais lento."));
        std::stable_sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.n < b.n; }); return v;
    }

    // -------- cenas --------
    // Guarda e volta: fader, mute, pan, fase, saida, envios, DCA, plugin ligado e ajuste do plugin. Nao mexe em nome, cor, entrada, trim nem em qual plugin esta no canal.
    std::unique_ptr<J::XmlElement> tirarCena() { if (cenaComPlugins) paraTodos ([] (auto& i) { plug (i)->lerEstado(); }); auto x = paraXml(); for (auto* t : { "FIXA", "PAGINA", "ATALHO", "CENA" }) x->deleteAllChildElementsWithTagName (t); return x; }
    void gravarCena (int k, const J::String& nome) { auto x = tirarCena(); if (k < 0 || k >= (int) cenas.size()) { cenas.push_back ({ nome, std::move (x), Escopo::padrao }); k = (int) cenas.size() - 1; } else cenas[(size_t) k].x = std::move (x); cenaAtual = k; salvarCenas(); }
    bool cenaMexe (const Faixa& f, int e) const { return ! f.safe && ! f.oculta && (f.tipo == Tipo::dca ? (e & Escopo::dcas) != 0 : f.tipo == Tipo::master || f.tipo == Tipo::matriz ? (e & Escopo::saidas) != 0 : true); }
    int aplicarCena (const J::XmlElement& x, int esc = Escopo::tudo)             // devolve quantos plugins da cena nao estao mais no lugar
    {
        int fora = 0; esperas.clear(); eloPausa = J::Time::getMillisecondCounter() + 1500; motor.segurar (true);      // cada plugin fica como a cena mandou
        std::map<int, std::vector<std::shared_ptr<Envio>>> velhos; std::vector<J::XmlElement*> es;
        for (auto* e : x.getChildWithTagNameIterator ("FAIXA")) if (auto f = motor.achar (e->getIntAttribute ("id")); f && cenaMexe (*f, esc)) { es.push_back (e); if (! (esc & Escopo::rotas)) continue; velhos[f->id] = std::move (f->envios); f->envios.clear(); if (f->tipo == Tipo::canal || f->tipo == Tipo::bus || f->tipo == Tipo::fx) f->saida = -1; }
        for (auto* e : es)
        {
            auto f = motor.achar (e->getIntAttribute ("id")); if (esc & Escopo::fader) f->fader = (float) e->getDoubleAttribute ("fader", 1); if (esc & Escopo::pan) { f->pan = (float) e->getDoubleAttribute ("pan"); f->fase = e->getBoolAttribute ("fase"); } if (esc & Escopo::mudo) f->mudo = e->getBoolAttribute ("mudo"); if (esc & Escopo::dca) f->dcas = (unsigned) e->getIntAttribute ("dcas");
            if (esc & Escopo::rotas) motor.definirSaida (f->id, e->getIntAttribute ("saida"));
            if (esc & Escopo::rotas) for (auto* p : e->getChildWithTagNameIterator ("ENVIO"))
            {
                const int d = p->getIntAttribute ("para"); if (! motor.podeEnviar (f->id, d)) continue; std::shared_ptr<Envio> v; for (auto& o : velhos[f->id]) if (o->destino == d) v = o;      // reaproveita: o som nao pisca
                if (! v) { v = std::make_shared<Envio>(); v->destino = d; } v->nivel = (float) p->getDoubleAttribute ("nivel"); v->pre = p->getBoolAttribute ("pre"); f->envios.push_back (v);
            }
            if (! (esc & Escopo::plugins)) continue; size_t k = 0; porBasico (*e, *f);
            for (auto* p : e->getChildWithTagNameIterator ("INSERT"))
            {
                J::PluginDescription d; if (auto* c = p->getFirstChildElement()) d.loadFromXml (*c); const int uid = p->getIntAttribute ("uid"); std::shared_ptr<Insert> i; for (auto& o : f->inserts) if (o->uid == uid && plug (o)->desc.name == d.name) i = o; if (! i && k < f->inserts.size() && plug (f->inserts[k])->desc.name == d.name) i = f->inserts[k]; ++k;
                if (! i || plug (i)->desc.name != d.name) { ++fora; continue; } if (i->protegido) continue; i->ligado = p->getBoolAttribute ("ligado", true); i->ativo = p->getBoolAttribute ("ativo", true); i->compensar = p->getBoolAttribute ("comp", true);
                if (cenaComPlugins) { J::MemoryBlock m; const auto b6 = p->getStringAttribute ("estado"); if (b6 != plug (i)->texto()) m.fromBase64Encoding (b6); if (m.getSize() && plug (i)->desc.createIdentifierString() == d.createIdentifierString()) { if (m != plug (i)->estado) plug (i)->porEstado (m); } }      // so mexe no plugin que mudou
            }
        }
        motor.segurar (false); sujo = true; return fora;
    }
    int carregarCena (int k) { if (k < 0 || k >= (int) cenas.size() || ! cenas[(size_t) k].x) return -1; antesDaCena = tirarCena(); const int f = aplicarCena (*cenas[(size_t) k].x, cenas[(size_t) k].escopo); cenaAtual = k; for (auto& [c, g] : base) if (auto x = motor.achar (c)) g = x->fader; return f; }
    bool desfazerCena() { if (! antesDaCena) return false; auto a = std::move (antesDaCena); aplicarCena (*a); cenaAtual = -1; for (auto& [c, g] : base) if (auto x = motor.achar (c)) g = x->fader; return true; }
    J::File arqCenas() const { return pastaDados().getChildFile ("cenas.xml"); }
    void porCenas (J::XmlElement& x) const { for (auto& c : cenas) if (c.x) { auto* e = x.createNewChildElement ("CENA"); e->setAttribute ("nome", c.nome); if (c.escopo != Escopo::padrao) e->setAttribute ("escopo", c.escopo); e->addChildElement (new J::XmlElement (*c.x)); } }
    bool salvarCenas() { J::XmlElement x ("CENAS"); porCenas (x); if (auto velho = J::parseXML (arqCenas()); velho && velho->hasTagName ("CENAS")) arqCenas().copyFileTo (arqCenas().withFileExtension ("anterior.xml")); sujo = true; return gravarSeguro (x, arqCenas()); }
    bool exportarCenas (const J::File& f, int k = -1)    // -1 = todas
    { J::XmlElement x ("CENAS"); x.setAttribute ("mesapa", 1); for (int i = 0; i < (int) cenas.size(); ++i) if (cenas[(size_t) i].x && (k < 0 || k == i)) { auto* e = x.createNewChildElement ("CENA"); e->setAttribute ("nome", cenas[(size_t) i].nome); e->setAttribute ("escopo", cenas[(size_t) i].escopo); e->addChildElement (new J::XmlElement (*cenas[(size_t) i].x)); } return gravarSeguro (x, f); }
    int importarCenas (const J::File& f)                 // entram no fim da lista, sem mexer no som; -1 = arquivo que nao e de cena
    {
        auto x = J::parseXML (f); if (! x || (! x->hasTagName ("CENAS") && ! x->hasTagName ("MESA"))) return -1; int n = 0;
        for (auto* e : x->getChildWithTagNameIterator ("CENA")) if (auto* c = e->getFirstChildElement(); c && c->hasTagName ("MESA")) { auto nome = e->getStringAttribute ("nome", "Cena"); auto tem = [&] (const J::String& s) { for (auto& o : cenas) if (o.nome == s) return true; return false; }; auto base = nome; for (int i = 2; tem (nome); ++i) nome = base + " (" + J::String (i) + ")"; cenas.push_back ({ nome, std::make_unique<J::XmlElement> (*c), e->getIntAttribute ("escopo", Escopo::padrao) }); ++n; }
        if (n) salvarCenas(); return n;
    }
    void lerCenas (const J::XmlElement& x) { cenas.clear(); for (auto* e : x.getChildWithTagNameIterator ("CENA")) if (auto* c = e->getFirstChildElement()) cenas.push_back ({ e->getStringAttribute ("nome"), std::make_unique<J::XmlElement> (*c), e->getIntAttribute ("escopo", Escopo::padrao) }); }

    // -------- atalhos --------
    std::vector<std::shared_ptr<Insert>> insertsDe (const Atalho& a) { std::vector<std::shared_ptr<Insert>> v; paraTodos ([&] (auto& i) { if (std::find (a.alvos.begin(), a.alvos.end(), i->uid) != a.alvos.end()) v.push_back (i); }); return v; }
    bool aceso (const Atalho& a)
    {
        if (a.tipo == Atalho::plugins) { auto v = insertsDe (a); if (v.empty()) return false; for (auto& i : v) if (! i->ligado || ! i->ativo) return false; return true; }
        if (a.tipo == Atalho::mutar) { bool tem = false; for (int id : a.alvos) if (auto f = motor.achar (id); f && ! f->oculta) { tem = true; if (! f->mudo) return false; } return tem; }
        if (a.tipo == Atalho::tom) { auto v = afinadores (a); for (auto& i : v) if (! noTom (*plug (i), a)) return false; return ! v.empty(); }
        return a.tipo == Atalho::cena ? cenaAtual == a.valor && ! cenas.empty() : a.tipo == Atalho::pagina && pagina == a.valor;
    }
    // -------- tom do afinador --------
    std::vector<std::shared_ptr<Insert>> afinadores (const Atalho& a)      // sem escolha = todos os afinadores da mesa, inclusive os que entrarem depois
    { std::vector<std::shared_ptr<Insert>> v; paraTodos ([&] (auto& i) { if (plug (i)->inst && plug (i)->afina().afinador() && (a.alvos.empty() || std::find (a.alvos.begin(), a.alvos.end(), i->uid) != a.alvos.end())) v.push_back (i); }); return v; }
    static bool noTom (Plugin& p, const Atalho& a) { auto& x = p.afina(); return a.valor == 100 ? p.desc.name == a.dono && std::abs (x.raiz->getValue() - a.raiz) < .005f && std::abs (x.esc->getValue() - a.esc) < .005f : x.ver() == a.valor; }
    static bool porTom (Plugin& p, const Atalho& a) { auto& x = p.afina(); if (a.valor == 100) { if (p.desc.name != a.dono) return false; x.esc->setValue (a.esc); x.raiz->setValue (a.raiz); return true; } if (! x.pode (a.valor)) return false; x.por (a.valor); return true; }
    struct Espera { std::shared_ptr<Insert> i; Atalho a; J::uint32 t; int vezes; }; std::vector<Espera> esperas; std::vector<std::shared_ptr<Insert>> tomNaoFoi, paraLer; J::uint32 eloPausa = 0, tLer = 0;
    static bool pegou (Plugin& p, const Atalho& a) { auto& x = p.afina(); auto bate = [&] (auto* q) { return std::abs (tom::real (*p.inst, *q) - q->getValue()) < .01f; }; return bate (x.esc) && (a.valor == 0 || bate (x.raiz)); }
    int aplicarTom (const Atalho& a)                     // devolve quantos afinadores receberam
    {
        esperas.clear(); int n = 0; const auto t = J::Time::getMillisecondCounter(); for (auto& i : afinadores (a)) if (porTom (*plug (i), a)) { esperas.push_back ({ i, a, t, 0 }); ++n; } else tomNaoFoi.push_back (i); return n;
    }
    bool gravarTom (Atalho& a) { auto v = afinadores (a); if (v.empty()) return false; auto& p = *plug (v[0]); auto& x = p.afina(); a.valor = 100; a.raiz = x.raiz->getValue(); a.esc = x.esc->getValue(); a.dono = p.desc.name; a.txt = x.texto(); return true; }
    void guardarDepois (const std::shared_ptr<Insert>& i, J::uint32 t) { tLer = t; if (std::find (paraLer.begin(), paraLer.end(), i) == paraLer.end()) paraLer.push_back (i); }
    void passoTom (J::uint32 t)                          // confere se pegou e manda de novo se nao; depois guarda o ajuste
    {
        for (size_t k = 0; k < esperas.size();)
        {
            auto& e = esperas[k]; if (t - e.t < 120) { ++k; continue; } if (e.vezes > 0 && noTom (*plug (e.i), e.a) && pegou (*plug (e.i), e.a)) guardarDepois (e.i, t); else if (++e.vezes < 5) { porTom (*plug (e.i), e.a); e.t = t; ++k; continue; } else tomNaoFoi.push_back (e.i); esperas.erase (esperas.begin() + (long) k);
        }
        if (! paraLer.empty() && t - tLer > 1500) { plug (paraLer.back())->lerEstado(); paraLer.pop_back(); sujo = true; }      // um por vez, com a mao parada
    }

    // -------- plugins vinculados --------
    static bool iguais (const std::shared_ptr<Insert>& a, const std::shared_ptr<Insert>& b) { return plug (a)->desc.createIdentifierString() == plug (b)->desc.createIdentifierString(); }
    std::vector<std::shared_ptr<Insert>> osIguais (const std::shared_ptr<Insert>& i) { std::vector<std::shared_ptr<Insert>> v; paraTodos ([&] (auto& o) { if (iguais (i, o)) v.push_back (o); }); return v; }
    int noElo (int e) { int n = 0; if (e) paraTodos ([&] (auto& o) { n += o->elo == e; }); return n; }
    void limparElos() { std::map<int, int> n; paraTodos ([&] (auto& o) { ++n[o->elo]; }); paraTodos ([&] (auto& o) { if (o->elo && n[o->elo] < 2) o->elo = 0; }); }
    void vincular (const std::shared_ptr<Insert>& i, const std::vector<int>& uids)      // nada muda no som na hora; so passam a andar juntos
    {
        int e = i->elo, mx = 0; paraTodos ([&] (auto& o) { mx = std::max (mx, o->elo); }); if (! e) e = mx + 1; for (auto& o : osIguais (i)) { const bool on = std::find (uids.begin(), uids.end(), o->uid) != uids.end(); if (on) { o->elo = e; plug (o)->visto.clear(); } else if (o->elo == e) o->elo = 0; } limparElos(); sujo = true;
    }
    void igualar (const std::shared_ptr<Insert>& i) { if (! i->elo) return; plug (i)->lerEstado(); const auto est = plug (i)->estado; paraTodos ([&] (auto& o) { if (o != i && o->elo == i->elo) plug (o)->porEstado (est); }); eloPausa = J::Time::getMillisecondCounter() + 1000; sujo = true; }
    void passoElos (J::uint32 t)
    {
        std::map<int, std::vector<std::shared_ptr<Insert>>> g; paraTodos ([&] (auto& i) { if (i->elo && plug (i)->inst) g[i->elo].push_back (i); }); const bool so = (J::int32) (eloPausa - t) > 0;
        for (auto& [e, v] : g)
        {
            if (v.size() < 2) continue;
            for (auto& i : v)
            {
                auto& p = *plug (i); auto& ps = p.inst->getParameters(); if ((int) p.visto.size() != ps.size()) { p.visto.resize ((size_t) ps.size()); p.quieto.assign ((size_t) ps.size(), 0); for (int k = 0; k < ps.size(); ++k) p.visto[(size_t) k] = ps[k]->getValue(); continue; }
                for (int k = 0; k < ps.size(); ++k)
                {
                    const float x = ps[k]->getValue(); auto& w = p.visto[(size_t) k]; if (std::abs (x - w) < 1e-5f) continue; w = x; if (so || ! ps[k]->isAutomatable() || (J::int32) (p.quieto[(size_t) k] - t) > 0) continue;
                    guardarDepois (i, t); for (auto& o : v) if (o != i) { auto& q = *plug (o); auto& qs = q.inst->getParameters(); if (qs.size() != ps.size() || q.visto.size() != p.visto.size()) continue; qs[k]->setValue (x); q.visto[(size_t) k] = qs[k]->getValue(); q.quieto[(size_t) k] = t + 400; guardarDepois (o, t); }      // quieto: o eco do outro nao volta
                }
            }
        }
    }
    void alternar (const Atalho& a)
    {
        if (a.tipo == Atalho::plugins) { auto v = insertsDe (a); bool algum = false; for (auto& i : v) algum |= i->ligado && i->ativo; bool mexeu = false; for (auto& i : v) { i->ligado = ! algum; if (! algum && ! i->ativo) { i->ativo = true; mexeu = true; } } if (mexeu) motor.publicar(); }
        if (a.tipo == Atalho::mutar) { const bool m = ! aceso (a); for (int id : a.alvos) if (auto f = motor.achar (id)) f->mudo = m; }
        sujo = true;
    }
    double tocarTempo (J::uint32 t = J::Time::getMillisecondCounter())
    { if (! toques.empty() && t - toques.back() > 2200) toques.clear(); toques.push_back (t); if (toques.size() > 6) toques.erase (toques.begin()); if (toques.size() > 1) { relogio.bpm = std::round (J::jlimit (30.0, 300.0, 60000.0 * (double) (toques.size() - 1) / std::max (1u, toques.back() - toques.front())) * 10) / 10; sujo = true; } return relogio.bpm; }

    // -------- sessao --------
    std::vector<FaixaPtr> todas() const { auto v = motor.faixas; v.push_back (motor.master); for (auto& d : motor.dca) v.push_back (d); return v; }
    std::unique_ptr<J::XmlElement> paraXml (bool comCenas = false) const
    {
        auto x = std::make_unique<J::XmlElement> ("MESA"); x->setAttribute ("versao", 2); x->setAttribute ("cru", 1); x->setAttribute ("pagina", pagina); x->setAttribute ("bpm", relogio.bpm.load()); x->setAttribute ("cena", cenaAtual); if (patchAtual.isNotEmpty()) x->setAttribute ("patch", patchAtual); x->setAttribute ("cenaPlugins", cenaComPlugins); if (motor.foneFis >= 0) x->setAttribute ("fone", motor.foneFis.load()); if (soloPA) x->setAttribute ("noPA", 1);      // o solo em si nunca e salvo: a mesa sempre abre sem solo
        for (auto& f : todas())
        {
            auto* e = x->createNewChildElement ("FAIXA");
            e->setAttribute ("id", f->id); e->setAttribute ("tipo", (int) f->tipo); e->setAttribute ("nome", J::String::fromUTF8 (f->nome.c_str()));
            e->setAttribute ("saida", f->saida); e->setAttribute ("fis", f->saidaFis.load()); if (cores.count (f->id)) e->setAttribute ("cor", cores.at (f->id).toString()); e->setAttribute ("dcas", (int) f->dcas.load()); if (f->oculta) e->setAttribute ("oculta", 1); if (f->safe) e->setAttribute ("safe", 1); if (f->caca) e->setAttribute ("caca", 1); if (const auto k = textoCortes (*f); k.isNotEmpty()) e->setAttribute ("cortes", k);
            e->setAttribute ("trim", f->trim.load()); e->setAttribute ("fader", f->fader.load()); e->setAttribute ("pan", f->pan.load());
            e->setAttribute ("mudo", f->mudo.load()); e->setAttribute ("fase", f->fase.load()); e->setAttribute ("alvo", f->alvoDb.load()); e->setAttribute ("auto", f->usarAuto.load()); e->setAttribute ("eL", f->entradaL.load()); e->setAttribute ("eR", f->entradaR.load());
            if (f->tipo == Tipo::master || f->tipo == Tipo::matriz || f->limLig) { e->setAttribute ("lim", f->limLig.load()); e->setAttribute ("limDb", f->limDb.load()); } if (f->atrasoMs > 0) e->setAttribute ("atraso", f->atrasoMs.load()); if (f->alinhar) e->setAttribute ("alinhar", 1); if (f->mono) e->setAttribute ("mono", 1);
            { J::XmlElement* q = nullptr; auto& in = Basico::info(); for (int k = 0; k < Basico::total; ++k) if (const float v = f->basico.p[(size_t) k]; v != in[(size_t) k].padrao) { if (! q) q = e->createNewChildElement ("BASICO"); q->setAttribute (in[(size_t) k].chave, v); } }
            for (auto& v : f->envios) { auto* p = e->createNewChildElement ("ENVIO"); p->setAttribute ("para", v->destino); p->setAttribute ("nivel", v->nivel.load()); p->setAttribute ("pre", v->pre.load()); }
            for (auto& i : f->inserts)
            {
                auto* p = e->createNewChildElement ("INSERT"); p->setAttribute ("ligado", i->ligado.load()); p->setAttribute ("ativo", i->ativo); p->setAttribute ("comp", i->compensar); if (plug (i)->querDobro) p->setAttribute ("dobro", 1); p->setAttribute ("uid", i->uid.load()); if (i->chave >= 0) p->setAttribute ("chave", i->chave); if (i->protegido) p->setAttribute ("prot", 1); if (i->elo) p->setAttribute ("elo", i->elo);
                p->setAttribute ("estado", plug (i)->texto()); p->addChildElement (plug (i)->desc.createXml().release());
            }
        }
        for (int k = 0; k < 16; ++k) { auto& a = atalhos[(size_t) k]; if (a.tipo == Atalho::nada && ! a.tecla.vale() && a.nome.isEmpty()) continue; auto* e = x->createNewChildElement ("ATALHO"); e->setAttribute ("n", k); e->setAttribute ("nome", a.nome); if (a.temCor) e->setAttribute ("cor", a.cor.toString()); e->setAttribute ("tipo", a.tipo); e->setAttribute ("valor", a.valor); J::StringArray s; for (int i : a.alvos) s.add (J::String (i)); e->setAttribute ("alvos", s.joinIntoString (" ")); if (a.tipo == Atalho::tom && a.valor == 100) { e->setAttribute ("raiz", a.raiz); e->setAttribute ("esc", a.esc); e->setAttribute ("dono", a.dono); e->setAttribute ("txt", a.txt); } e->setAttribute ("cod", a.tecla.cod); e->setAttribute ("mods", a.tecla.mods); e->setAttribute ("tecla", a.tecla.nome); }
        if (lado.i) { auto* e = x->createNewChildElement ("LADO"); e->setAttribute ("uid", lado.i->uid.load()); e->setAttribute ("pos", lado.posFader.load()); e->setAttribute ("ativo", lado.i->ativo); e->setAttribute ("estado", plug (lado.i)->texto()); e->addChildElement (plug (lado.i)->desc.createXml().release()); }
        guardarRoteiro (*x); if (comCenas) porCenas (*x); midi.guardar (*x); superficie.guardar (*x);
        for (int p = 0; p < 8; ++p) { auto* e = x->createNewChildElement ("FIXA"); J::StringArray s; for (int i : fixas[(size_t) p]) s.add (J::String (i)); e->setAttribute ("n", p); e->setAttribute ("ids", s.joinIntoString (" ")); }
        for (auto& pg : paginas) { auto* e = x->createNewChildElement ("PAGINA"); e->setAttribute ("nome", pg.nome); J::StringArray s; for (int i : pg.ids) s.add (J::String (i)); e->setAttribute ("ids", s.joinIntoString (" ")); }
        return x;
    }
    bool salvar (bool comPlugins)
    {
        if (comPlugins) paraTodos ([] (auto& i) { plug (i)->lerEstado(); });
        if (comPlugins && valida (arquivo)) arquivo.copyFileTo (arquivo.withFileExtension ("anterior.xml"));
        const bool ok = gravarSeguro (*paraXml(), arquivo); if (ok) sujo = false; if (ok && J::Time::currentTimeMillis() - tHist > 600000) historico(); naoGravou = ! ok; return ok;
    }
    // Copias datadas da sessao, uma a cada 10 minutos de mudanca. Ficam as 40 ultimas.
    J::int64 tHist = 0; bool naoGravou = false; static J::File pastaHist() { return pastaDados().getChildFile ("historico"); }
    static J::Array<J::File> copias() { auto v = pastaHist().findChildFiles (J::File::findFiles, false, "sessao *.xml"); std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.getFileName() > b.getFileName(); }); return v; }
    void historico() { tHist = J::Time::currentTimeMillis(); if (! valida (arquivo)) return; pastaHist().createDirectory(); arquivo.copyFileTo (pastaHist().getChildFile ("sessao " + J::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S") + ".xml")); auto v = copias(); for (int i = 40; i < v.size(); ++i) v[i].deleteFile(); }
    // Abre a sessao; se o arquivo estiver com defeito, guarda ele a parte e usa a copia boa mais nova.
    J::StringArray abrirSegura()
    {
        const auto q = guarda::lerQuedas (pastaDados()); if (recuperando) { quarentena = guarda::suspeitos (q); modulosFora = guarda::modulosRuins (q); } J::StringArray f; bool boa = valida (arquivo);
        if (arquivo.existsAsFile() && ! boa) { auto d = pastaDados().getChildFile ("sessao-com-defeito " + J::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S") + ".xml"); arquivo.moveFileTo (d); }
        if (boa) f = abrir (arquivo); else { J::Array<J::File> c { arquivo.withFileExtension ("anterior.xml") }; c.addArray (copias()); std::sort (c.begin(), c.end(), [] (auto& a, auto& b) { return a.getLastModificationTime() > b.getLastModificationTime(); }); for (auto& x : c) if (valida (x)) { f = abrir (x, true); boa = true; recado = J::String::fromUTF8 ("O arquivo da sessão estava com defeito. Abri a cópia de ") + x.getLastModificationTime().formatted ("%d/%m %H:%M") + "."; break; } }
        if (boa) { salvar (false); historico(); } fotoAtual.reset (paraXml().release()); return f;
    }
    bool recuperando = false;
    // -------- desfazer --------
    std::vector<std::shared_ptr<J::XmlElement>> hist, refaz; std::shared_ptr<J::XmlElement> fotoAtual;
    static bool ignora (const J::XmlElement& a, const J::XmlElement& b) { auto x = std::make_unique<J::XmlElement> (a), y = std::make_unique<J::XmlElement> (b); for (auto* k : { "pagina", "cena", "bpm" }) { x->removeAttribute (k); y->removeAttribute (k); } for (auto* z : { x.get(), y.get() }) { for (auto* e : z->getChildWithTagNameIterator ("FAIXA")) { e->removeAttribute ("caca"); e->removeAttribute ("cortes"); } if (auto* r = z->getChildByName ("ROTEIRO")) r->removeAttribute ("em"); } return x->isEquivalentTo (y.get(), true); }
    void fotografar() { std::shared_ptr<J::XmlElement> n (paraXml().release()); if (fotoAtual && ! ignora (*fotoAtual, *n)) { hist.push_back (fotoAtual); if (hist.size() > 60) hist.erase (hist.begin()); refaz.clear(); } fotoAtual = n; }
    bool desfazer() { fotografar(); if (hist.empty()) return false; auto a = hist.back(); hist.pop_back(); refaz.push_back (fotoAtual); voltarPara (*a); fotoAtual.reset (paraXml().release()); return true; }
    bool refazerPasso() { if (refaz.empty()) return false; fotografar(); if (refaz.empty()) return false; auto a = refaz.back(); refaz.pop_back(); hist.push_back (fotoAtual); voltarPara (*a); fotoAtual.reset (paraXml().release()); return true; }
    void voltarPara (const J::XmlElement& x)            // sem parar o som: o que ja existe e reaproveitado, so muda o que mudou
    {
        esperas.clear(); eloPausa = J::Time::getMillisecondCounter() + 1500; motor.segurar (true); std::map<int, std::shared_ptr<Insert>> velhos; paraTodos ([&] (auto& i) { velhos[i->uid] = i; }); J::StringArray faltam; int topo = 0; std::set<int> tem;
        for (auto* e : x.getChildWithTagNameIterator ("FAIXA")) { const int id = e->getIntAttribute ("id"); tem.insert (id); if (! motor.achar (id)) criar (id); } std::vector<int> fora; for (auto& f : motor.faixas) if (! tem.count (f->id)) fora.push_back (f->id); for (int i : fora) motor.remover (i);
        for (auto* e : x.getChildWithTagNameIterator ("FAIXA")) if (auto f = motor.achar (e->getIntAttribute ("id"))) { cores.erase (f->id); f->inserts.clear(); porFaixa (*e, *f, faltam, topo, &velhos); }
        for (auto* e : x.getChildWithTagNameIterator ("FAIXA")) { auto f = motor.achar (e->getIntAttribute ("id")); if (! f) continue; auto en = std::move (f->envios); f->envios.clear(); for (auto* p : e->getChildWithTagNameIterator ("ENVIO")) for (auto& o : en) if (o->destino == p->getIntAttribute ("para")) f->envios.push_back (o); if (f->tipo != Tipo::dca) porRotas (*e); }
        porChaves (x); uidTopo = std::max (uidTopo, topo); const int pg = pagina; porResto (x); pagina = std::min (pg, 7 + (int) paginas.size()); motor.segurar (false); sujo = true;
    }
    static bool valida (const J::File& arq) { auto x = J::parseXML (arq); return x && x->hasTagName ("MESA") && x->getIntAttribute ("versao") == 2; }
    static void porBasico (const J::XmlElement& e, Faixa& f) { auto& in = Basico::info(); auto* q = e.getChildByName ("BASICO"); for (int k = 0; k < Basico::total; ++k) f.basico.por (k, q ? (float) q->getDoubleAttribute (in[(size_t) k].chave, in[(size_t) k].padrao) : in[(size_t) k].padrao); }
    void porFaixa (const J::XmlElement& e, Faixa& f, J::StringArray& faltam, int& topo, std::map<int, std::shared_ptr<Insert>>* velhos = nullptr)      // valores e plugins de uma faixa, sem as rotas
    {
            f.nome = e.getStringAttribute ("nome").toStdString(); if (e.hasAttribute ("cor")) cores[f.id] = J::Colour::fromString (e.getStringAttribute ("cor")); f.dcas = (unsigned) e.getIntAttribute ("dcas"); f.saidaFis = e.getIntAttribute ("fis", -1); f.oculta = e.hasAttribute ("oculta"); f.safe = e.hasAttribute ("safe");
            if (! velhos) lerCortes (e, f);      // desfazer nao solta corte de microfonia
            f.trim = (float) e.getDoubleAttribute ("trim", 1); f.fader = (float) e.getDoubleAttribute ("fader", 1); f.pan = (float) e.getDoubleAttribute ("pan");
            f.mudo = e.getBoolAttribute ("mudo"); f.fase = e.getBoolAttribute ("fase"); f.alvoDb = (float) e.getDoubleAttribute ("alvo", -12); f.usarAuto = e.getBoolAttribute ("auto", true); f.entradaL = e.getIntAttribute ("eL", -1); f.entradaR = e.getIntAttribute ("eR", -1);
            f.limLig = e.getBoolAttribute ("lim", f.tipo == Tipo::master || f.tipo == Tipo::matriz); f.limDb = (float) e.getDoubleAttribute ("limDb", -1); f.mono = e.getBoolAttribute ("mono"); f.alinhar = e.getBoolAttribute ("alinhar"); motor.definirAtraso (f, (float) e.getDoubleAttribute ("atraso")); if (f.alinhar) motor.definirAlinhar (f, true); porBasico (e, f);
            if (f.tipo == Tipo::canal || f.tipo == Tipo::bus || f.tipo == Tipo::fx) f.saida = -1;       // solta tudo antes de religar
            for (auto* p : e.getChildWithTagNameIterator ("INSERT"))
            {
                J::PluginDescription d; if (auto* c = p->getFirstChildElement()) d.loadFromXml (*c);
                J::MemoryBlock m; const auto b6 = p->getStringAttribute ("estado"); J::String erro; const int u0 = p->getIntAttribute ("uid"); std::shared_ptr<Insert> velho; if (velhos) if (auto z = velhos->find (u0); z != velhos->end() && plug (z->second)->desc.createIdentifierString() == d.createIdentifierString()) velho = z->second;
                if (velho) { f.inserts.push_back (velho); if (b6 != plug (velho)->texto()) { m.fromBase64Encoding (b6); plug (velho)->porEstado (m); } if (const bool db = p->getBoolAttribute ("dobro"); plug (velho)->querMono != f.mono || plug (velho)->querDobro != db) { plug (velho)->querMono = f.mono; plug (velho)->querDobro = db; plug (velho)->repreparar (motor.taxa(), motor.blocoAtual()); } }
                else m.fromBase64Encoding (b6); uidAbrindo = u0; dobroAbrindo = p->getBoolAttribute ("dobro");
                if (auto i = velho ? velho : inserir (f, d, &m, erro)) { if (! velho) plug (i)->por64 (b6); i->chave = -1; i->protegido = p->getBoolAttribute ("prot"); i->ligado = p->getBoolAttribute ("ligado", true); i->ativo = p->getBoolAttribute ("ativo", true); i->compensar = p->getBoolAttribute ("comp", true); i->elo = p->getIntAttribute ("elo"); if (const int u = p->getIntAttribute ("uid"); u > 0) { i->uid = u; topo = std::max (topo, u); } if (! plug (i)->inst && (! aosPoucos || plug (i)->foraDaqui || modoSeguro)) faltam.add (d.name + (plug (i)->foraDaqui ? J::String::fromUTF8 (" (derrubou o programa)") : J::String())); } uidAbrindo = 0; dobroAbrindo = false;
            }
    }
    void porRotas (const J::XmlElement& e)
    {
        const int id = e.getIntAttribute ("id"); motor.definirSaida (id, e.getIntAttribute ("saida"));
        for (auto* p : e.getChildWithTagNameIterator ("ENVIO")) if (auto v = motor.envio (id, p->getIntAttribute ("para"), true)) { v->nivel = (float) p->getDoubleAttribute ("nivel"); v->pre = p->getBoolAttribute ("pre"); }
    }
    void porChaves (const J::XmlElement& x) { for (auto* e : x.getChildWithTagNameIterator ("FAIXA")) if (auto f = motor.achar (e->getIntAttribute ("id"))) for (auto* p : e->getChildWithTagNameIterator ("INSERT")) { const int c = p->getIntAttribute ("chave", -1); for (auto& i : f->inserts) if (i->uid == p->getIntAttribute ("uid")) { if (plug (i)->inst) { if (c >= 0 || plug (i)->querChave) porChave (*f, i, c); } else i->chave = c; } } }
    J::StringArray abrir (const J::File& arq, bool daqui = false)               // devolve plugins que nao carregaram
    {
        J::StringArray faltam; if (! valida (arq)) { faltam.add (J::String::fromUTF8 ("arquivo de sessão inválido")); return faltam; }
        auto x = J::parseXML (arq); consoleNovo(); motor.segurar (true); pagina = x->getIntAttribute ("pagina");
        int topo = 0; std::vector<J::XmlElement*> es; for (auto* e : x->getChildWithTagNameIterator ("FAIXA")) es.push_back (e);
        { std::set<int> tem; for (auto* e : es) tem.insert (e->getIntAttribute ("id")); std::vector<int> fora; for (auto& f : motor.faixas) if (! tem.count (f->id)) fora.push_back (f->id); for (int i : fora) motor.remover (i); }      // canais excluidos continuam excluidos
        for (auto* e : es)
        {
            auto f = motor.achar (e->getIntAttribute ("id")); if (! f) continue;
            porFaixa (*e, *f, faltam, topo);
        }
        for (auto* e : es)
        {
            porRotas (*e);
        }
        porChaves (*x); uidTopo = std::max (topo, uidTopo);
        if (x->getChildByName ("CENA")) lerCenas (*x); else if (daqui || arq == arquivo) { auto c = J::parseXML (arqCenas()); if (arqCenas().existsAsFile() && (! c || ! c->hasTagName ("CENAS"))) { arqCenas().moveFileTo (pastaDados().getChildFile ("cenas-com-defeito.xml")); c = J::parseXML (arqCenas().withFileExtension ("anterior.xml")); recado << J::String::fromUTF8 (" O arquivo das cenas estava com defeito e voltou da cópia anterior."); } if (c && c->hasTagName ("CENAS")) lerCenas (*c); }
        porResto (*x); motor.segurar (false); sujo = false; return faltam;
    }
    void porResto (const J::XmlElement& xr)                 // tempo, atalhos, paginas e ordem
    {
        lerLado (xr); lerRoteiro (xr);
        auto* x = &xr; patchAtual = x->getStringAttribute ("patch"); atalhos = {}; soloPA = x->getBoolAttribute ("noPA"); superficie.ler (*x); midi.fora = superficie.meus(); midi.ler (*x); relogio.bpm = x->getDoubleAttribute ("bpm", 120); motor.foneFis = x->getIntAttribute ("fone", -1); cenaComPlugins = x->getBoolAttribute ("cenaPlugins", true);
        for (auto* e : x->getChildWithTagNameIterator ("ATALHO")) { const int k = e->getIntAttribute ("n", -1); if (k < 0 || k > 15) continue; auto& a = atalhos[(size_t) k]; a.nome = e->getStringAttribute ("nome"); a.temCor = e->hasAttribute ("cor"); if (a.temCor) a.cor = J::Colour::fromString (e->getStringAttribute ("cor")); a.tipo = e->getIntAttribute ("tipo"); a.valor = e->getIntAttribute ("valor"); a.raiz = (float) e->getDoubleAttribute ("raiz"); a.esc = (float) e->getDoubleAttribute ("esc"); a.dono = e->getStringAttribute ("dono"); a.txt = e->getStringAttribute ("txt"); for (auto& s : J::StringArray::fromTokens (e->getStringAttribute ("alvos"), false)) a.alvos.push_back (s.getIntValue()); a.tecla = { e->getIntAttribute ("cod", -1), e->getIntAttribute ("mods"), e->getStringAttribute ("tecla") }; }
        cenaAtual = x->getIntAttribute ("cena", -1); if (cenaAtual >= (int) cenas.size()) cenaAtual = -1;
        if (x->getChildByName ("FIXA")) for (auto& v : fixas) v.clear();
        for (auto* e : x->getChildWithTagNameIterator ("FIXA")) { const int p = e->getIntAttribute ("n", -1); if (p >= 0 && p < 8) for (auto& s : J::StringArray::fromTokens (e->getStringAttribute ("ids"), false)) if (existe (s.getIntValue())) fixas[(size_t) p].push_back (s.getIntValue()); }
        for (auto& v : fixas) v.erase (std::remove_if (v.begin(), v.end(), [this] (int i) { return ! existe (i); }), v.end());
        for (auto& f : motor.faixas) naCasa (f->id); for (auto& d : motor.dca) if (! d->oculta) naCasa (d->id);      // ninguem fica sem pagina
        paginas.clear(); for (auto* e : x->getChildWithTagNameIterator ("PAGINA")) { Pagina p { e->getStringAttribute ("nome"), {} }; for (auto& t : J::StringArray::fromTokens (e->getStringAttribute ("ids"), false)) if (motor.achar (t.getIntValue())) p.ids.push_back (t.getIntValue()); paginas.push_back (p); }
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
        auto& f = *motor.master; for (int i = 0; i < 2; ++i) { f.vis[i] = f.entrada[i].pegar(); f.vis[2 + i] = f.saidaM[i].pegar(); } passoConf(); passoEntradas(); passoVolume(); if (++nCaca % 8 == 0) caca.ver (todas());
    }
    template <class F> void paraTodos (F fn) { for (auto& f : motor.faixas) for (auto& i : f->inserts) fn (i); for (auto& i : motor.master->inserts) fn (i); if (lado.i) fn (lado.i); }

    double latenciaMs() const
    {
        auto* d = placa.getCurrentAudioDevice(); if (! d) return 0;
        return 1000.0 * (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples() + motor.latenciaPlugins()) / d->getCurrentSampleRate();
    }
    double ms (int amostras) const { return 1000.0 * amostras / motor.taxa(); }
    double latenciaPlacaMs() const { auto* d = placa.getCurrentAudioDevice(); return d ? 1000.0 * (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples()) / d->getCurrentSampleRate() : 0; }
    // Falhas: total desde que zerou e quantas no ultimo minuto
    struct Falhas { int base = 0, visto = 0, baseEst = 0; std::vector<std::pair<J::uint32, int>> hist; J::Time ultima; bool teve = false; } fal;
    void lerFalhas (int agora, J::uint32 t) { if (agora < fal.visto) { fal.base = 0; fal.visto = 0; fal.hist.clear(); } if (agora > fal.visto) { fal.hist.push_back ({ t, agora - fal.visto }); fal.ultima = J::Time::getCurrentTime(); fal.teve = true; fal.visto = agora; } while (! fal.hist.empty() && t - fal.hist.front().first > 60000) fal.hist.erase (fal.hist.begin()); }
    int falhasNoMinuto() const { int s = 0; for (auto& h : fal.hist) s += h.second; return s; }
    int falhasTotal() const { return std::max (0, fal.visto - fal.base); }
    void zerarFalhas() { fal.base = fal.visto; fal.hist.clear(); fal.teve = false; fal.baseEst = estouros; culpados.clear(); diario.clear(); atrasos = 0; piorBloco = 0.f; }
    int falhasDeAudio() const { return std::max (0, placa.getXRunCount()); }

    // -------- audio --------
    void audioDeviceAboutToStart (J::AudioIODevice* d) override
    {
        int k = 0; auto a = d->getActiveInputChannels(); for (int c = 0; c <= a.getHighestBit() && k < 256; ++c) if (a[c]) mapaE[(size_t) k++] = c; nE = k;
        k = 0; auto b = d->getActiveOutputChannels(); for (int c = 0; c <= b.getHighestBit() && k < 256; ++c) if (b[c]) mapaS[(size_t) k++] = c; nS = k;
        if (ajustandoPlaca && (aceita || desejada.isEmpty() || temPlaca (desejada))) { desejada = d->getName(); aceita = false; }      // a placa escolhida sumiu com a janela aberta: nao aceita a troca automatica
        certa = desejada.isNotEmpty() && d->getName().contains (desejada);
        caca.sr = d->getCurrentSampleRate(); lado.preparar (d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples()); relogio.taxa = d->getCurrentSampleRate(); motor.preparar (d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples()); tAntes = 0; { const bool gr = gravador.gravando(), to = gravador.tocando(); if (to) gravPos = gravador.posicao(); gravador.taxa (d->getCurrentSampleRate()); if (gr && ! gravador.gravando()) { retomar = true; msgGrav = J::String::fromUTF8 ("A placa de som mudou no meio da gravação. O que foi gravado está salvo, e a gravação continua sozinha quando a placa voltar."); } if (to && ! gravador.tocando()) msgGrav = J::String::fromUTF8 ("A placa de som mudou e parei de tocar a gravação."); } equipe.comecar (ajudantes(), d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples(), d->getWorkgroup());
    }
    bool temPlaca (const J::String& n) { for (auto* t : placa.getAvailableDeviceTypes()) if (t->getDeviceNames (false).contains (n) || t->getDeviceNames (true).contains (n)) return true; return false; }
    // Janela da placa. Se a de sempre ja nao estava ligada quando a janela abriu, o que a pessoa escolher vale.
    void ajustePlaca (bool on) { ajustandoPlaca = on; aceita = on && (desejada.isEmpty() || ! temPlaca (desejada)); }
    void aceitarPlaca() { auto* d = placa.getCurrentAudioDevice(); if (! d) return; desejada = d->getName(); certa = true; aceita = false; if (auto x = placa.createStateXml()) gravarSeguro (*x, pastaDados().getChildFile ("placa.xml")); if (aoMudar) aoMudar(); }      // botao "Usar esta placa"
    J::String placaDeSempre() const { return desejada; }
    void esquecerPlaca() { desejada = {}; certa = false; aceita = false; }      // so para os testes
    void audioDeviceStopped() override {}
    std::atomic<int> estouros { 0 }, atrasos { 0 }; std::atomic<float> piorBloco { 0.f };      // blocos em que a mesa nao terminou a tempo, e o mais demorado (1 = todo o tempo do bloco); atrasos: o Mac chamou tarde
    struct Ocorrencia { J::int64 quando = 0; float carga = 0, uso = 0; int uid = 0; bool sistema = false; };
    J::AbstractFifo filaOc { 128 }; std::array<Ocorrencia, 128> ocs; J::int64 tAntes = 0;      // so a thread de audio escreve
    void ocorreu (float carga, bool sis) { const auto e = filaOc.write (1); if (e.blockSize1) ocs[(size_t) e.startIndex1] = { J::Time::currentTimeMillis(), carga, motor.maiorUso, sis ? 0 : motor.maiorUid, sis }; }
    void audioDeviceIOCallbackWithContext (const float* const* in, int ni, float* const* out, int no, int n, const J::AudioIODeviceCallbackContext&) override
    {
        const J::ScopedNoDenormals sem; const auto t0 = J::Time::getHighResolutionTicks(); guarda::blocos->fetch_add (1, std::memory_order_relaxed);
        const double por = relogio.taxa / std::max (1, n) / (double) J::Time::getHighResolutionTicksPerSecond();      // ticks -> parte do bloco
        if (tAntes && (double) (t0 - tAntes) * por > 2.5) { atrasos.fetch_add (1, std::memory_order_relaxed); ocorreu ((float) ((double) (t0 - tAntes) * por), true); } tAntes = t0;
        for (int c = 0; c < no; ++c) if (out[c]) J::FloatVectorOperations::clear (out[c], n);
        if (! certa) return;                               // caiu para outra placa: silencio, nunca microfonia
        const float* e[256] {}; for (int k = 0; k < std::min (ni, nE); ++k) if (mapaE[(size_t) k] < 256) e[mapaE[(size_t) k]] = in[k];
        float* s[256] {}; for (int k = 0; k < std::min (no, nS); ++k) if (mapaS[(size_t) k] < 256) s[mapaS[(size_t) k]] = out[k];
        gravador.antes (e, 256, n); if (medeE.load (std::memory_order_relaxed)) for (size_t k = 0; k < 256; ++k) if (e[k]) { const auto q = J::FloatVectorOperations::findMinAndMax (e[k], n); const float p = std::max (std::abs (q.getStart()), std::abs (q.getEnd())); if (p > picoE[k].load (std::memory_order_relaxed)) picoE[k].store (p, std::memory_order_relaxed); }
        motor.processar (e, 256, s, 256, n); if (gravador.gravando()) { const int pa = motor.master->saidaFis; gravador.depois (pa >= 0 && pa < 256 ? s[pa] : nullptr, pa >= 0 && pa < 255 ? s[pa + 1] : nullptr, n); } relogio.pos.fetch_add (n, std::memory_order_relaxed);
        const float u = (float) ((double) (J::Time::getHighResolutionTicks() - t0) * por); if (u > 1.f) { estouros.fetch_add (1, std::memory_order_relaxed); ocorreu (u, false); } if (u > piorBloco.load (std::memory_order_relaxed)) piorBloco.store (u, std::memory_order_relaxed);
    }
    // -------- diario de falhas: quem pesou, quando e em que situacao --------
    std::map<int, int> culpados; J::StringArray diario; J::String acao; J::uint32 tAcao = 0; int gravadas = 0;
    void fez (const J::String& s) { acao = s; tAcao = J::Time::getMillisecondCounter(); }      // ultima coisa que o tecnico fez, para achar a causa
    J::String nomeDoPlugin (int uid) { J::String r; for (auto& f : todas()) for (auto& i : f->inserts) if (i->uid == uid) r = plug (i)->desc.name + " em " + J::String::fromUTF8 (rotulo (*f).c_str()); if (r.isEmpty() && lado.i && lado.i->uid == uid) r = plug (lado.i)->desc.name + J::String::fromUTF8 (" na saída à parte"); return r.isEmpty() ? J::String ("plugin que saiu da mesa") : r; }
    void lerOcorrencias()
    {
        const auto e = filaOc.read (filaOc.getNumReady()); std::map<J::String, int> v; float pior = 0; auto um = [&] (const Ocorrencia& o) { pior = std::max (pior, o.carga); J::String s; if (o.sistema) s = J::String::fromUTF8 ("o Mac atrasou a chamada da placa"); else if (o.uid) { ++culpados[o.uid]; s = J::String::fromUTF8 ("mais pesado: ") + nomeDoPlugin (o.uid); } else s = "sem plugin envolvido"; ++v[s]; };
        for (int i = 0; i < e.blockSize1; ++i) um (ocs[(size_t) (e.startIndex1 + i)]); for (int i = 0; i < e.blockSize2; ++i) um (ocs[(size_t) (e.startIndex2 + i)]); if (v.empty()) return;
        J::String l = J::Time::getCurrentTime().formatted ("%d/%m %H:%M:%S") + "  bloco em " + J::String (J::roundToInt (pior * 100)) + "%  "; for (auto& [s, n] : v) l << s << (n > 1 ? " x" + J::String (n) : J::String()) << "; "; if (acao.isNotEmpty() && J::Time::getMillisecondCounter() - tAcao < 6000) l << "logo depois de: " << acao;
        diario.add (l); while (diario.size() > 200) diario.remove (0); if (++gravadas < 3000) { auto f = pastaDados().getChildFile ("falhas.txt"); if (f.getSize() > 400000) f.moveFileTo (pastaDados().getChildFile ("falhas-antigas.txt")); f.appendText (l + "\n"); }
    }
    // O que dizer ao tecnico depois de uma queda. Vazio = nada novo para contar.
    std::shared_ptr<Insert> culpado; J::String avisoQueda, tituloQueda; int nQueda = 0;
    void contarQueda (const guarda::Queda& q)
    {
        auto U = [] (const char* s) { return J::String::fromUTF8 (s); }; J::StringArray n; culpado.reset(); for (int u : q.uids) { bool tem = false; paraTodos ([&] (auto& i) { if (i->uid == u) { tem = true; if (q.uids.size() == 1) culpado = i; } }); if (tem) n.add (nomeDoPlugin (u)); } if (n.isEmpty() && q.nome.isNotEmpty()) n.add (q.nome);
        const bool fora = culpado && plug (culpado)->foraDaqui; const auto hora = J::Time (q.quando).formatted ("%H:%M:%S"); const auto guardado = U (" Ele ficou de fora para o som continuar. Os ajustes estão guardados."); J::String s; tituloQueda = U ("O programa fechou sozinho às ") + hora;
        if (n.size() == 1 && q.fase == "abrindo") { tituloQueda = U ("Plugin que fechou o programa: ") + n[0]; s = U ("Ele derrubou o programa às ") + hora + U (", na hora de abrir.") + (fora ? guardado : J::String()); }
        else if (n.size() == 1 && q.fase == "travou") { tituloQueda = "Plugin que travou: " + n[0]; s = U ("Ele parou de responder às ") + hora + U (" e a mesa precisou reabrir.") + (fora ? guardado : J::String()); }
        else if (q.fase == "tela") { tituloQueda = U ("A tela do Mac tinha travado"); s = U ("Alguém reabriu o programa pelo iPad às ") + hora + "."; }
        else if (n.size() == 1) { tituloQueda = U ("Provável culpado: ") + n[0]; s = U ("O programa fechou sozinho às ") + hora + U (", enquanto este plugin processava o som.") + (fora ? U (" Foi a segunda vez.") + guardado : U (" Ele voltou funcionando. Se cair de novo por causa dele, fica de fora sozinho.")); }
        else if (q.modulo.isNotEmpty()) { tituloQueda = U ("Provável culpado: ") + q.modulo; s = U ("O programa fechou sozinho às ") + hora + U (" dentro do código deste plugin") + (q.modulo.containsIgnoreCase ("WaveShell") ? U (" (WaveShell é o pacote que roda todos os plugins da Waves)") : J::String()) + (n.size() > 1 ? U (". Estavam processando: ") + n.joinIntoString (", ") : J::String()) + "."; }
        else if (n.size() > 1) s = U ("Provavelmente foi um destes plugins, que processavam o som juntos: ") + n.joinIntoString (", ") + ".";
        else s = U ("Não deu para apontar um plugin: nenhum estava processando o som nessa hora.");
        avisoQueda = s; ++nQueda;
    }
    J::String relatorio()
    {
        auto* d = placa.getCurrentAudioDevice(); J::String s; s << "Rack Live " << VERSAO_APP << "  " << J::Time::getCurrentTime().formatted ("%d/%m/%Y %H:%M") << "\n" << J::SystemStats::getDeviceDescription() << "  " << J::SystemStats::getCpuModel() << "  " << J::SystemStats::getOperatingSystemName() << "\n";
        s << "Placa: " << (d ? d->getName() + "  " + J::String (J::roundToInt (d->getCurrentSampleRate())) + " Hz  buffer " + J::String (d->getCurrentBufferSizeSamples()) : J::String ("nenhuma")) << "\n" << J::String::fromUTF8 ("Núcleos: ") << motor.ajudantes + 1 << (motor.dividindo() ? " (dividindo)" : "") << "  CPU " << J::String (placa.getCpuUsage() * 100, 1) << "%  pior bloco " << J::String (J::roundToInt (piorBloco * 100)) << "%\n";
        s << "Falhas da placa: " << falhasTotal() << "  mesa passou do tempo: " << estouros - fal.baseEst << "  Mac atrasou: " << atrasos.load() << "\n"; std::vector<std::pair<int, int>> c (culpados.begin(), culpados.end()); std::sort (c.begin(), c.end(), [] (auto& a, auto& b) { return a.second > b.second; }); for (size_t i = 0; i < std::min<size_t> (8, c.size()); ++i) s << "  " << c[i].second << "x  " << nomeDoPlugin (c[i].first) << "\n";
        for (auto& q : guarda::lerQuedas (pastaDados(), J::Time::currentTimeMillis(), 604800000)) { J::StringArray n; for (int u : q.uids) n.add (nomeDoPlugin (u)); s << J::String::fromUTF8 ("Fechou sozinho: ") << J::Time (q.quando).formatted ("%d/%m %H:%M:%S") << "  " << q.fase << "  " << q.nome << " " << n.joinIntoString (", ") << " " << q.modulo << "\n"; }
        s << "\n"; for (int i = std::max (0, diario.size() - 60); i < diario.size(); ++i) s << diario[i] << "\n"; return s;
    }

private:
    void changeListenerCallback (J::ChangeBroadcaster*) override
    {
        if (ajustandoPlaca && placa.getCurrentAudioDevice() && certa) { const auto q = placa.getAudioDeviceSetup(); desejada = q.outputDeviceName.isNotEmpty() ? q.outputDeviceName : q.inputDeviceName; }
        if (placa.getCurrentAudioDevice() && certa) if (auto x = placa.createStateXml()) gravarSeguro (*x, pastaDados().getChildFile ("placa.xml"));
        if (aoMudar) aoMudar();
    }
    void timerCallback() override
    {
        motor.recolher();
        int soma = 0; paraTodos ([&] (auto& i) { soma = soma * 31 + i->proc->latencia(); });
        if (soma != ultimaLat) { ultimaLat = soma; motor.publicar(); }      // plugin mudou de latencia
        const auto t = J::Time::getMillisecondCounter(); int lidos = 0; paraTodos ([&] (auto& i) { if (lidos < 3 && plug (i)->naHora (t)) { ++lidos; if (plug (i)->lerEstado()) sujo = true; } });      // girou um controle na tela do plugin: guarda sozinho
        if (sujo) { fotografar(); salvar (false); } lerOcorrencias(); midi.fora = superficie.meus(); midi.procurar(); passoGravacao();
        auto* d = placa.getCurrentAudioDevice();
        if ((! ajustandoPlaca || ! certa) && desejada.isNotEmpty() && (d == nullptr || ! d->isPlaying() || ! certa))
            for (auto* t : placa.getAvailableDeviceTypes())                 // a placa voltou? reabre sozinho
            {
                t->scanForDevices();
                if (t->getDeviceNames (false).contains (desejada) || t->getDeviceNames (true).contains (desejada))
                { if (auto x = J::parseXML (pastaDados().getChildFile ("placa.xml"))) placa.initialise (256, 256, x.get(), false); break; }
            }
    }
    public: Midi midi; Superficie superficie; Gravador gravador; private: std::array<int, 256> mapaE {}, mapaS {}; int nE = 0, nS = 0, ultimaLat = 0; J::String desejada; bool aceita = false; std::atomic<bool> certa { false };
};
