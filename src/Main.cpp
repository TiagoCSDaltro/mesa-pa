#include <juce_gui_extra/juce_gui_extra.h>
#include "Remoto.h"
#include <csignal>
#include <unistd.h>
#if JUCE_LINUX
 #include "../testes/PlacaFalsa.h"
#endif

static J::File executavel() { return J::File::getSpecialLocation (J::File::currentExecutableFile); }

struct App : J::JUCEApplication
{
    struct Janela : J::DocumentWindow
    {
        Janela (Mesa& m) : DocumentWindow ("Rack Live " VERSAO_APP, Cor::fundo, allButtons)
        { setUsingNativeTitleBar (true); setContentOwned (new Tela (m), false); setResizable (true, false); auto area = J::Desktop::getInstance().getDisplays().getPrimaryDisplay() ? J::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userBounds.toNearestInt().reduced (6, 20) : J::Rectangle<int> (0, 0, 1440, 880); centreWithSize (std::min (1600, area.getWidth()), std::min (960, area.getHeight())); setVisible (true); }
        void closeButtonPressed() override
        {
            J::NativeMessageBox::showOkCancelBox (J::MessageBoxIconType::WarningIcon, U ("Fechar o Rack Live?"), U ("O som do P.A. para na hora."), nullptr,
                J::ModalCallbackFunction::create ([] (int r) { if (r) quit(); }));
        }
    };
    std::unique_ptr<Mesa> mesa; std::unique_ptr<Janela> janela; std::unique_ptr<Remoto> remoto; std::unique_ptr<J::InterProcessLock> unica; std::unique_ptr<J::LookAndFeel> visual;
    int codigo = 0;

    const J::String getApplicationName() override { return "Rack Live"; }
    const J::String getApplicationVersion() override { return VERSAO_APP; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const J::String&) override
    {
        auto a = getCommandLineParameterArray();
        if (a.size() == 4 && a[0] == "--varrer") { varrer (a[1], a[2], J::File (a[3])); return; }
        if (a.size() >= 2 && a[0] == "--vigia")  { vigiar (a[1].getIntValue()); return; }

        unica = std::make_unique<J::InterProcessLock> ("mesa-pa-principal" + J::String (pastaDados().getFullPathName().hashCode()));
        if (! unica->enter (3000)) { quit(); return; }
        Cor::carregar(); visual = std::make_unique<Visu>(); J::LookAndFeel::setDefaultLookAndFeel (visual.get());
        const int quedas = a.size() >= 2 && a[0] == "--recuperado" ? a[1].getIntValue() : 0; const bool teste = a.contains ("--teste") || a.contains ("--teste-mac");
        if (! teste)      // o vigia comeca antes dos plugins: se um deles derrubar a mesa ao abrir, ela volta sem ele
        {
            guarda::comecar (pastaDados());  pastaDados().getChildFile ("abrindo").create();
            // Sessao pesada passa de 30 s abrindo: avisa o atualizador (o antigo desiste em 40 s) que o programa esta vivo. Se um plugin cair, o vigia cuida.
            J::Thread::launch ([d = pastaDados()] { J::Thread::sleep (30000); if (d.getChildFile ("abrindo").existsAsFile()) d.getChildFile ("abriu-ok").create(); });
            J::ChildProcess v; v.start (J::StringArray { executavel().getFullPathName(), "--vigia", J::String (getpid()) }, 0);
        }
        mesa = std::make_unique<Mesa>(); mesa->recuperando = quedas > 0; mesa->retomar = quedas > 0 && Mesa::arqGravando().existsAsFile(); if (! quedas && ! teste) Mesa::arqGravando().deleteFile(); mesa->modoSeguro = quedas > 0 && guarda::modoSeguro (guarda::lerQuedas (pastaDados()));
        // Conta a queda uma vez so, tenha a mesa voltado sozinha ou aberta na mao depois.
        std::unique_ptr<guarda::Queda> queda; if (! teste) { auto visto = pastaDados().getChildFile ("queda-avisada.txt"); auto v = guarda::lerQuedas (pastaDados(), J::Time::currentTimeMillis(), 7 * 86400000ll); if (! v.empty() && v.back().quando > visto.loadFileAsString().getLargeIntValue()) { queda = std::make_unique<guarda::Queda> (v.back()); visto.replaceWithText (J::String (v.back().quando)); } }
        J::StringArray faltam; if (teste) { if (mesa->arquivo.existsAsFile()) faltam = mesa->abrir (mesa->arquivo); } else faltam = mesa->abrirSegura();
       #if JUCE_MAC
        if (a.contains ("--teste-mac")) { codigo = testarMac (*mesa); setApplicationReturnValue (codigo); quit(); return; }
       #endif
        if (a.contains ("--teste")) { codigo = testar (*mesa); setApplicationReturnValue (codigo); quit(); return; }
        J::Desktop::getInstance().setScreenSaverEnabled (false);
        janela = std::make_unique<Janela> (*mesa); auto* tela = dynamic_cast<Tela*> (janela->getContentComponent());
        remoto = std::make_unique<Remoto> (*mesa, *tela); tela->aposNiveis = [this] { remoto->passo(); }; tela->abrirIpad = [this] { return new JanelaSolta ("iPad e celular", new PainelRemoto (*remoto), false); };

       #if JUCE_MAC
        J::RuntimePermissions::request (J::RuntimePermissions::recordAudio, [this] (bool) { if (mesa) mesa->abrirPlaca(); });
       #else
        if (J::SystemStats::getEnvironmentVariable ("MESA_PLACA_FALSA", {}).isNotEmpty()) mesa->placa.addAudioDeviceType (std::make_unique<TipoFalso> (pastaDados().getChildFile ("placa-ligada")));
        mesa->abrirPlaca();
       #endif
        if (J::SystemStats::getEnvironmentVariable ("MESA_AUTOTESTE", {}).isNotEmpty()) J::Timer::callAfterDelay (3000, [tela] { tela->abrirTeste(); if (auto* p = dynamic_cast<PainelTeste*> (tela->jTeste->getContentComponent())) { p->seg = 10; p->iniciar(); } });      // so nos testes
        if (queda) { mesa->contarQueda (*queda); tela->mostrarQueda(); }
        pastaDados().getChildFile ("abrindo").deleteFile(); pastaDados().getChildFile ("abriu-ok").create(); auto voltou = pastaDados().getChildFile ("voltou-versao");
        if (voltou.existsAsFile()) { voltou.deleteFile(); tela->avisar (U ("A versão nova não abriu neste Mac. Voltei para a anterior, com sua sessão intacta.")); }
        else if (mesa->modoSeguro) tela->avisar (U ("MODO SEGURO: o programa caiu várias vezes seguidas e abriu sem plugins para o som continuar. Os ajustes estão guardados."));
        else if (mesa->recado.isNotEmpty()) tela->avisar (mesa->recado.trim());
        else if (quedas && faltam.size()) tela->avisar (U ("O programa caiu e voltou sozinho. Ficou de fora: ") + faltam.joinIntoString (", ") + U (". O som passa direto e os ajustes estão guardados."));
        else if (quedas) tela->avisar (U ("O programa caiu e voltou sozinho com a última sessão."));
        else if (faltam.size()) tela->avisar (U ("Não carregou: ") + faltam.joinIntoString (", ") + U (". O som passa direto e os ajustes estão guardados."));
    }
    void systemRequestedQuit() override { if (janela) janela->closeButtonPressed(); else quit(); }
    void shutdown() override
    {
        if (janela) if (auto* q = dynamic_cast<Tela*> (janela->getContentComponent())) { q->aposNiveis = nullptr; q->abrirIpad = nullptr; q->jIpad.deleteAndZero(); } remoto.reset();
        if (mesa && ! mesa->modoSeguro && janela) mesa->salvar (true);
        const bool foiAberto = janela != nullptr; if (foiAberto) Mesa::arqGravando().deleteFile(); guarda::acabar (pastaDados()); janela.reset(); mesa.reset(); J::LookAndFeel::setDefaultLookAndFeel (nullptr); visual.reset(); unica.reset();
        if (foiAberto) Atualizador::acertarNome();
    }

    // Processo separado: se um plugin derrubar a varredura, a mesa nao cai junto.
    void varrer (const J::String& formato, const J::String& id, const J::File& saida)
    {
       #if JUCE_MAC
        J::Process::setDockIconVisible (false);
       #endif
        J::AudioPluginFormatManager fm; J::addDefaultFormatsToManager (fm); J::XmlElement x ("ACHADOS");
        for (auto* f : fm.getFormats()) if (f->getName() == formato)
        { J::OwnedArray<J::PluginDescription> d; f->findAllTypesForFile (d, id); for (auto* p : d) x.addChildElement (p->createXml().release()); }
        x.writeTo (saida); quit();
    }
    // Processo separado que observa a mesa e a reabre se ela cair.
    void vigiar (int pid)
    {
       #if JUCE_MAC
        J::Process::setDockIconVisible (false);
       #endif
        if (const int n = guarda::vigiar (pastaDados(), pid); n > 0 && n <= 9)
        {
            J::ChildProcess c; J::StringArray arg;
           #if JUCE_MAC
            arg = { "/usr/bin/open", "-n", J::File::getSpecialLocation (J::File::currentApplicationFile).getFullPathName(), "--args", "--recuperado", J::String (n) };
           #else
            arg = { executavel().getFullPathName(), "--recuperado", J::String (n) };
           #endif
            c.start (arg, 0); J::Thread::sleep (500);
        }
        quit();
    }
    #if JUCE_MAC
static int testarMac (Mesa& m)                                      // roda no Mac do GitHub: plugins da Apple dentro do rack
{
    int ruins = 0; auto ok = [&] (bool c, const J::String& n) { printf ("%s %s\n", c ? "ok   " : "FALHA", n.toRawUTF8()); fflush (stdout); ruins += ! c; }; auto espera = [] (int ms) { J::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    m.consoleNovo(); m.motor.preparar (48000, 512); Tela t (m); t.setSize (1440, 820); t.addToDesktop (J::ComponentPeer::windowHasTitleBar); t.setVisible (true); t.setTopLeftPosition (0, 40); espera (500); auto dir = pastaDados(); auto salva = [&] (const char* n) { if (auto* p = t.getPeer()) { auto im = Encaixe::fotoDaJanela (p->getNativeHandle()); ok (im.isValid(), "foto da janela " + J::String (im.getWidth()) + "x" + J::String (im.getHeight())); if (im.isValid()) { im = im.rescaled (820, im.getHeight() * 820 / im.getWidth(), J::Graphics::highResamplingQuality).convertedToFormat (J::Image::RGB); auto f = dir.getChildFile (n); f.deleteFile(); J::FileOutputStream o (f); J::JPEGImageFormat j; j.setQuality (.3f); j.writeImageToStream (im, o); } } };
    auto f = m.motor.achar (1); f->nome = "Bumbo"; J::AudioUnitPluginFormat au; for (auto* id : { "aufx,greq", "aumf,mrev", "aufx,mcmp", "aufx,nbeq", "aufx,dcmp" })
    {
        J::OwnedArray<J::PluginDescription> d; const auto s = J::String (id); au.findAllTypesForFile (d, "AudioUnit:Effects/" + s + ",appl"); if (d.isEmpty()) { printf ("       nao tem %s\n", id); continue; } J::String e; auto i = m.inserir (*f, *d[0], nullptr, e); if (! i) printf ("       %s: %s\n", id, e.toRawUTF8());
    }
    ok (f->inserts.size() >= 2, "plugins da Apple: " + J::String (f->inserts.size())); if (f->inserts.empty()) return ruins; t.abrirCanal (1); espera (900); auto* rk = t.rack(); ok (rk != nullptr, "abre o rack"); if (! rk) return ruins;
    for (auto& i : std::vector<std::shared_ptr<Insert>> (f->inserts))
    {
        const auto n = plug (i)->desc.name; if (rk->sel != i) rk->escolher (i); espera (2600); if (! rk->ed) { ok (false, n + " nao abriu"); continue; } auto* ed = rk->ed->editor();
        ok (rk->area.contains (rk->ed->getBounds()), n + " " + J::String (ed->getWidth()) + "x" + J::String (ed->getHeight()) + " dentro do rack, zoom " + J::String (rk->ed->zoom(), 2)); ok (rk->ed->conferir().isEmpty(), "mouse: " + rk->ed->conferir()); ok (Fotos::arq (plug (i)->desc).existsAsFile(), "foto de " + n);
    }
    { auto& i0 = f->inserts[0]; auto fo = Fotos::arq (plug (i0)->desc); rk->largar(); fo.deleteFile(); t.fotografarEscondido (i0); espera (3000); ok (fo.existsAsFile() && ! t.escondida, "foto escondida, sem abrir na tela"); rk->escolher (f->inserts.back()); espera (400); }
    t.setSize (900, 560); espera (700); if (rk->ed) { ok (rk->ed->zoom() < 1 && rk->area.contains (rk->ed->getBounds()), "janela pequena: encolhe para " + J::String (rk->ed->zoom(), 2)); ok (rk->ed->conferir().isEmpty(), "mouse no zoom: " + rk->ed->conferir()); } t.atualizar(); espera (300); salva ("mac1.jpg");
    auto x = rk->sel; rk->escolher (x); ok (! rk->ed, "clicar de novo fecha"); rk->escolher (x); espera (600); rk->soltar(); espera (600); ok (t.aberto (x.get()) && ! rk->ed, "abrir externo"); espera (500); rk->abriu = 0; rk->escolher (x); ok (! t.aberto (x.get()), "clicar de novo fecha o externo"); espera (200);
    {   // espelho do iPad: quadro da tela e toque que mexe no plugin, com a tela escondida e com ela no rack
        t.setSize (1440, 820); auto igual = [&] (std::shared_ptr<Insert> i, const char* onde) { Encaixe::Alvo al; ok (t.espelhar (i, al), J::String ("espelho ") + onde); espera (1200); if (! t.espelhar (i, al)) return; J::MemoryBlock j; int w = 0, h = 0; const auto t0 = J::Time::getMillisecondCounterHiRes(); const bool q = Encaixe::quadro (al, 1200, j, w, h); ok (q && j.getSize() > 2000, "quadro " + J::String (w) + "x" + J::String (h) + ", " + J::String ((int) j.getSize()) + " bytes em " + J::String (J::Time::getMillisecondCounterHiRes() - t0, 1) + " ms");
            pastaDados().getChildFile ("espelho.jpg").replaceWithData (j.getData(), j.getSize()); auto& ps = plug (i)->inst->getParameters(); std::vector<float> a; for (auto* p : ps) a.push_back (p->getValue()); auto mudou = [&] { int n = 0; for (int k = 0; k < ps.size(); ++k) n += std::abs (ps[k]->getValue() - a[(size_t) k]) > 1e-4f; return n; }; int tentou = 0;
            for (double y : { .3, .5, .7, .85, .15 }) for (double x : { .15, .3, .5, .7, .85 }) { if (mudou()) break; ++tentou; Encaixe::toque (al, x, y, 0); espera (40); for (int z = 1; z <= 6; ++z) { Encaixe::toque (al, x + .01 * z, y - .025 * z, 1); espera (25); } Encaixe::toque (al, x + .06, y - .15, 2); espera (120); } ok (mudou() > 0, J::String ("toque mexe no plugin ") + onde + ": " + J::String (mudou()) + " controle(s), " + J::String (tentou) + " tentativa(s)"); };
        auto e1 = f->inserts[0]; rk->largar(); igual (e1, "escondido"); rk->escolher (e1); espera (700); igual (e1, "no rack"); t.fecharEspelho(); printf ("       programa na frente: %d\n", (int) J::Process::isForegroundProcess());
    }
    {   // nucleos, com prioridade de audio
        Equipe eq (m.motor); eq.comecar (Equipe::automatico() ? Equipe::automatico() : 2, 48000, 64, {}); ok (m.motor.ajudantes > 0, "ajudantes: " + J::String (m.motor.ajudantes) + " de " + J::String (Equipe::bons()) + " nucleos"); m.motor.sempre = true; m.motor.preparar (48000, 64); for (int c = 2; c <= 9; ++c) { auto z = m.motor.achar (c); m.motor.definirEntrada (*z, 0); J::String e; m.inserir (*z, plug (f->inserts.back())->desc, nullptr, e); } m.motor.definirEntrada (*f, 0); std::vector<float> in (64, .01f), o1 (64), o2 (64); const float* es[1] { in.data() }; float* ss[2] { o1.data(), o2.data() }; auto mede = [&] { for (int b = 0; b < 500; ++b) m.motor.processar (es, 1, ss, 2, 64); const auto t0 = J::Time::getMillisecondCounterHiRes(); for (int b = 0; b < 4000; ++b) m.motor.processar (es, 1, ss, 2, 64); return (J::Time::getMillisecondCounterHiRes() - t0) / 4000 * 1000; }; const double varios = mede(); const bool dv = m.motor.dividindo(); eq.parar(); const double um = mede(); ok (dv && std::isfinite (o1[0]), "9 canais com plugin: 1 nucleo " + J::String (um, 0) + " us, varios " + J::String (varios, 0) + " us por bloco de 1333"); m.motor.sempre = false;
    }
    t.setSize (1440, 820); rk->escolher (f->inserts[0]); espera (900); t.atualizar(); salva ("mac2.jpg"); t.removeFromDesktop(); printf ("%d falha(s)\n", ruins); return ruins;
}
#endif
static int testar (Mesa&);
};

static void nomear (Mesa& m, int id, const char* n, int cor = 0) { if (auto f = m.motor.achar (id)) { f->nome = n; m.cores[id] = J::Colour (paleta()[(size_t) cor].cor); } }
static void montarExemplo (Mesa& m)      // so para os testes
    {
        nomear (m, 101, "CAIXA"); nomear (m, 102, "BATERIA"); nomear (m, 103, "BAT PARAL", 0); nomear (m, 104, "BAIXO"); nomear (m, 105, "VIOLÃO", 9); nomear (m, 106, "GUITARRAS"); nomear (m, 107, "TECLAS", 3); nomear (m, 108, "VS"); nomear (m, 109, "VOZES", 4); nomear (m, 110, "VOZ PARAL", 4);
        nomear (m, 201, "Rev Voz"); nomear (m, 202, "Delay Voz"); nomear (m, 203, "Rev Caixa"); nomear (m, 204, "Rev Tons");
        for (int g : { 101, 103 }) m.motor.definirSaida (g, 102);
        m.motor.definirSaida (110, 109); m.motor.achar (103)->fader = 0.f; m.motor.achar (110)->fader = 0.f;      // paralelas comecam fechadas
        struct C { int id; const char* n; int g, dca; };
        for (auto& c : std::vector<C> { { 1, "Bumbo", 102, 0 }, { 2, "Caixa Cima", 101, 0 }, { 3, "Esteira", 101, 0 }, { 4, "Chimbal", 102, 0 }, { 5, "Tom 1", 102, 0 }, { 6, "Tom 2", 102, 0 }, { 7, "Surdo", 102, 0 }, { 8, "Over E", 102, 0 }, { 9, "Over D", 102, 0 },
            { 17, "Baixo", 104, 1 }, { 18, "Violão", 105, 1 }, { 19, "Guitarra 1", 106, 1 }, { 20, "Guitarra 2", 106, 1 }, { 21, "Teclado", 107, 1 }, { 22, "VS", 108, 1 },
            { 33, "Ministro", 109, 2 }, { 34, "Vox 1", 109, 2 }, { 35, "Vox 2", 109, 2 }, { 36, "Vox 3", 109, 2 }, { 37, "Pastor", 0, 3 } })
        {
            nomear (m, c.id, c.n); auto f = m.motor.achar (c.id); m.motor.definirSaida (c.id, c.g); m.motor.definirEntrada (*f, c.id - 1); f->dcas = 1u << c.dca;
            if (c.g == 101 || c.g == 102) m.motor.envio (c.id, 103, true)->nivel = 1.f;
            if (c.g == 109) m.motor.envio (c.id, 110, true)->nivel = 1.f;
        }
        m.motor.achar (8)->pan = -.7f; m.motor.achar (9)->pan = .7f;
        nomear (m, 401, "BATERIA", 0); nomear (m, 402, "BANDA", 6); nomear (m, 403, "VOZES", 4); nomear (m, 404, "PASTOR", 5); nomear (m, 405, "EFEITOS", 2);
        for (int f = 201; f <= 204; ++f) m.motor.achar (f)->dcas = 1u << 4;
        m.paginas = { { "Bateria", { 1, 2, 3, 4, 5, 6, 7, 8, 9, 101, 103, 102, 203, 204 } }, { "Banda", { 17, 18, 19, 20, 21, 22, 104, 105, 106, 107, 108 } }, { "Vozes", { 33, 34, 35, 36, 37, 109, 110, 201, 202 } }, { "Show", { 401, 402, 403, 404, 405, 102, 104, 106, 107, 109, 37, 201, 202 } } };
    }

static void consoleParaSeguro (Mesa& m, const J::PluginDescription& d) { m.consoleNovo(); J::String e; m.inserir (*m.motor.achar (103), d, nullptr, e); m.salvar (true); }
int App::testar (Mesa& m)      // usado so no desenvolvimento: ./"Rack Live" --teste
{
    int ruins = 0; auto ok = [&] (bool c, const char* t) { printf ("%s  %s\n", c ? "ok   " : "FALHA", t); if (! c) ruins++; };
    auto dir = J::File (J::SystemStats::getEnvironmentVariable ("MESA_VST3", {}));
    { ok (Atualizador::maisNova ("v0.2.10", "0.2.9") && ! Atualizador::maisNova ("0.2.9", "0.2.9") && ! Atualizador::maisNova ("v0.1.9", "0.2.0"), "compara versoes"); ok (Atualizador::nomeCerto (J::File ("/tmp/x/Mesa PA.app")).getFileName() == "Rack Live.app" && Atualizador::nomeCerto (J::File ("/tmp/x/Rack Live.app")) == J::File(), "acerta o nome antigo"); pastaDados().getChildFile ("trocar.sh").replaceWithText (Atualizador::roteiro(), false, false, "\n"); }
    if (J::SystemStats::getEnvironmentVariable ("MESA_FEED", {}).isNotEmpty())
    {
        const bool ruim = J::SystemStats::getEnvironmentVariable ("RUIM", {}).isNotEmpty(); Atualizador a; a.procurar (true); a.waitForThreadToExit (15000); ok (a.fase == Atualizador::disponivel && a.versao() == "9.9.9", "acha a versao nova");
        a.baixar(); a.waitForThreadToExit (30000); printf ("       %s\n", a.motivo().toRawUTF8()); if (ruim) ok (a.fase == Atualizador::erro && ! Atualizador::novo().exists(), "arquivo adulterado e recusado"); else ok (a.fase == Atualizador::pronto && Atualizador::novo().exists(), "baixa, confere e prepara");
        return ruins;
    }
    if (dir.exists())
    {
        J::VST3PluginFormat v; auto res = varrerUm (v, dir.getFullPathName()); ok (res.size() == 1, "varredura em processo separado acha o plugin");
        setenv ("PLUG_CRASH", "1", 1); ok (varrerUm (v, dir.getFullPathName()).isEmpty(), "plugin que derruba a varredura nao derruba a mesa"); unsetenv ("PLUG_CRASH");
        if (res.size()) m.lista.addType (res[0]);
    }
    m.consoleNovo(); ok (m.cores.empty() && m.paginas.size() == 1 && m.motor.faixasAtivas() == 1 && rotulo (*m.motor.achar (7)) == "7", "mesa nova vem crua");
    { Tela t (m); t.setSize (1440, 880); auto foto = [&] (const char* n) { auto img = t.createComponentSnapshot (t.getLocalBounds(), true, 1.f); auto f = pastaDados().getChildFile (n); f.deleteFile(); J::FileOutputStream o (f); J::PNGImageFormat().writeImageToStream (img, o); }; t.tema (Cor::baseClaro); foto ("cru.png"); t.tema (Cor::baseEscuro); foto ("cru-escuro.png");
      // arrasta 100 px em faders de alturas diferentes: a alca tem que andar 100 px
      auto anda = [&] (int id, int alt) { FaixaUI u (m, m.motor.achar (id), t); u.setSize (80, alt); u.fader.setValue (0, J::dontSendNotification); auto src = J::Desktop::getInstance().getMainMouseSource(); auto ev = [&] (float y, bool d) { return J::MouseEvent (src, { 20.f, y }, J::ModifierKeys::leftButtonModifier, 1.f, 0, 0, 0, 0, &u.fader, &u.fader, J::Time::getCurrentTime(), { 20.f, 200.f }, J::Time::getCurrentTime(), 1, d); }; const float p0 = u.fader.getPositionOfValue (0); u.fader.mouseDown (ev (200, false)); u.fader.mouseDrag (ev (230, true)); u.fader.mouseDrag (ev (260, true)); const float p1 = u.fader.getPositionOfValue (u.fader.getValue()); u.fader.mouseUp (ev (260, true)); m.motor.achar (id)->fader = 1.f; return p1 - p0; };
      float pior = 0; for (int alt : { 620, 740, 1000 }) for (int id : { 1, 33, 64, 101, 116, 201, 301, 401, 410, 0 }) pior = std::max (pior, std::abs (anda (id, alt) - 60)); printf ("       maior erro: %.2f px\n", pior); ok (pior < 1, "todos os faders acompanham o mouse, em qualquer tamanho de tela");
      m.motor.achar (0)->fader = 1.f; for (int i : { 33, 64 }) m.motor.achar (i)->fader = 0.f; m.motor.achar (1)->fader = 0.f; }
    { m.motor.achar (1)->nome = "Bumbo"; m.motor.definirSaida (1, 101); m.motor.envio (1, 101, false); m.motor.achar (2)->dcas = 1u; m.excluir (1); m.excluir (101); m.excluir (401); m.excluir (208); ok (! m.existe (1) && ! m.existe (401) && m.motor.achar (2)->dcas == 0u && m.livre (0) == 1 && m.livre (7) == 401, "excluir canal, grupo, FX e DCA");
      m.salvar (true); auto a = m.paraXml()->toString(); m.abrir (m.arquivo); ok (a == m.paraXml()->toString() && ! m.existe (1) && ! m.existe (401) && m.existe (2), "excluidos continuam excluidos ao reabrir");
      m.pagina = 0; Tela t (m); t.setSize (1440, 880); t.mostrarCpu (47, 63); auto img = t.createComponentSnapshot (t.getLocalBounds(), true, 1.f); auto f = pastaDados().getChildFile ("excluido.png"); f.deleteFile(); { J::FileOutputStream o (f); J::PNGImageFormat().writeImageToStream (img, o); }
      m.criar (1); m.criar (401); ok (m.existe (1) && m.motor.faixas[0]->id == 1 && m.motor.achar (1)->nome.empty() && m.existe (401), "adicionar de volta, limpo e no lugar certo"); }
    { Mesa& q = m; auto velhos = q.lista.getTypes(); auto poe = [&] (const char* n, const char* f, const char* fm) { J::PluginDescription d; d.name = U (n); d.manufacturerName = f; d.pluginFormatName = fm; d.version = "1.0"; d.fileOrIdentifier = d.name + fm; q.lista.addType (d); };
      for (auto* f : { "AudioUnit", "VST3" }) { poe ("4K B", "Marca Um", f); poe ("Canal 4K E", "Marca Um", f); poe ("Compressor Óptico", "Marca Dois", f); poe ("Equalizador 3 Bandas", "Marca Dois", f); poe ("Reverb Placa", "Marca Tres", f); }
      { J::Image im (J::Image::RGB, 600, 300, true); J::Graphics g (im); g.setGradientFill (J::ColourGradient::vertical (J::Colour (0xff394b5e), 0, J::Colour (0xff1b242e), 300)); g.fillAll(); for (int i = 0; i < 6; ++i) { g.setColour (J::Colour (0xffd9e2ec)); g.fillEllipse (40 + (float) i * 90, 110, 60, 60); g.setColour (J::Colour (0xffe8792b)); g.fillRect (68 + (float) i * 90, 112.f, 4.f, 26.f); } J::PluginDescription d; d.name = "4K B"; d.manufacturerName = "Marca Um"; ok (Fotos::guardar (d, im) && Fotos::pegar (d).isValid() && ! Fotos::vazia (im) && Fotos::vazia (J::Image (J::Image::RGB, 90, 90, true)), "foto do plugin guarda e volta"); }
      BuscaPlugins b (q, [] (J::PluginDescription) {}); auto acha = [&] (const char* s) { b.campo.setText (U (s), false); b.filtrar(); return b.achados.isEmpty() ? J::String() : b.achados[0].name; };
      ok (acha ("4kb") == "4K B" && acha ("4k b") == "4K B" && acha ("optico") == U ("Compressor Óptico") && acha ("marca tres") == "Reverb Placa" && acha ("xyz").isEmpty() && acha ("dois 3") == "Equalizador 3 Bandas", "busca acha por pedaco do nome, sem acento e pela marca");
      acha ("4k"); auto img = b.createComponentSnapshot (b.getLocalBounds(), true, 1.f); auto f = pastaDados().getChildFile ("busca.png"); f.deleteFile(); { J::FileOutputStream o (f); J::PNGImageFormat().writeImageToStream (img, o); } q.lista.clear(); for (auto& d : velhos) q.lista.addType (d); }
    m.consoleNovo(); { using V = std::vector<int>; auto ini = [&] (int p, int n) { auto& v = *m.listaDa (p); return V (v.begin(), v.begin() + n); };
      m.pagina = 0; Tela t (m); t.setSize (1440, 880); t.addToDesktop (0); t.setTopLeftPosition (0, 0); t.setVisible (true); auto espera = [] (int ms) { J::MessageManager::getInstance()->runDispatchLoopUntil (ms); }; espera (100); auto src = J::Desktop::getInstance().getMainMouseSource();
      auto ev = [&] (J::Component& c, J::Point<int> tela, J::Point<int> ini2) { return J::MouseEvent (src, c.getLocalPoint (nullptr, tela).toFloat(), J::ModifierKeys::leftButtonModifier, 1.f, 0, 0, 0, 0, &c, &c, J::Time::getCurrentTime(), c.getLocalPoint (nullptr, ini2).toFloat(), J::Time::getCurrentTime(), 1, true); };
      auto cartao = [&] (int id) { for (auto& c : t.cartoes) if (c->f->id == id) return c.get(); return (FaixaUI*) nullptr; };
      auto leva = [&] (int id, std::vector<J::Point<int>> cam, int parada = 0) { auto* c = cartao (id); const auto a = c->localAreaToGlobal (c->cab).getCentre(); for (auto p : cam) { c->mouseDrag (ev (*c, p, a)); if (parada) { espera (parada); c->mouseDrag (ev (*c, p, a)); } } c->mouseUp (ev (*c, cam.back(), a)); espera (80); };
      auto junto = [&] (int id, bool depois) { auto r = cartao (id)->getScreenBounds(); return J::Point<int> (depois ? r.getRight() - 4 : r.getX() + 4, r.getY() + 60); };
      leva (5, { junto (3, false), junto (2, false) }); ok (ini (0, 5) == V { 1, 5, 2, 3, 4 }, "arrastar canal para a esquerda"); leva (5, { junto (4, true) }); ok (ini (0, 5) == V { 1, 2, 3, 4, 5 }, "arrastar canal para a direita");
      t.irPara (5); espera (80); J::Point<int> aba; for (auto* b : t.botoes) if (b->pag == 1) aba = b->getScreenBounds().getCentre(); { auto* c = cartao (103); const auto a = c->localAreaToGlobal (c->cab).getCentre(); c->mouseDrag (ev (*c, a.translated (0, 40), a)); c->mouseDrag (ev (*c, aba, a)); espera (900); ok (m.pagina == 1, "parar em cima da pagina abre ela"); const auto dst = junto (18, false); c->mouseDrag (ev (*c, dst, a)); if (J::SystemStats::getEnvironmentVariable ("FOTO", {}).isNotEmpty()) { espera (150); J::ChildProcess q; q.start ("import -window root /tmp/arrasto.png"); q.waitForProcessToFinish (5000); } c->mouseUp (ev (*c, dst, a)); espera (80); }
      ok (ini (1, 3) == V { 17, 103, 18 } && ini (5, 3) == V { 101, 102, 103 }, "grupo vai para junto dos canais e continua na pagina Grupos");
      for (auto* b : t.botoes) if (b->pag == 0) aba = b->getScreenBounds().getCentre(); leva (20, { aba }); ok (m.fixas[0].back() == 20 && std::find (m.fixas[1].begin(), m.fixas[1].end(), 20) == m.fixas[1].end(), "soltar no nome da pagina leva o canal para la");
      m.salvar (true); auto x = m.paraXml()->toString(); m.abrir (m.arquivo); ok (x == m.paraXml()->toString() && ini (1, 3) == V { 17, 103, 18 } && m.fixas[0].back() == 20, "ordem fica salva"); m.excluir (20); m.excluir (103); ok (m.fixas[0].back() == 16 && ini (1, 2) == V { 17, 18 }, "excluir tira de todas as paginas"); m.criar (20); ok (ini (1, 4) == V { 17, 18, 19, 20 }, "canal recriado volta para o lugar dele"); t.removeFromDesktop(); }
    if (m.lista.getNumTypes())
    {
        m.consoleNovo(); montarExemplo (m); m.motor.preparar (48000, 64); auto ac = [&] (int i) { return m.motor.achar (i); }; J::String er; auto d = m.lista.getTypes()[0]; auto valor = [] (auto& i) { return plug (i)->inst->getParameters()[0]->getValue(); }; auto poe = [] (auto& i, float v) { plug (i)->inst->getParameters()[0]->setValue (v); };
        auto a = m.inserir (*ac (33), d, nullptr, er), b = m.inserir (*ac (34), d, nullptr, er), c = m.inserir (*ac (1), d, nullptr, er); poe (a, .2f); ac (33)->fader = .5f; m.motor.envio (33, 201, true)->nivel = .7f; auto env = m.motor.envio (33, 201, false); m.gravarCena (-1, "Louvor");
        poe (a, .9f); a->ligado = false; ac (33)->fader = .1f; ac (33)->mudo = true; env->nivel = 0.f; ac (33)->trim = 2.f; ac (34)->safe = true; ac (34)->fader = .33f; m.motor.definirSaida (103, 0); m.gravarCena (-1, "Palavra");
        m.carregarCena (0); ok (std::abs (valor (a) - .2f) < .01f && a->ligado && ac (33)->fader == .5f && ! ac (33)->mudo && std::abs (env->nivel - .7f) < 1e-4f && m.motor.envio (33, 201, false) == env && ac (103)->saida == 102 && ac (33)->trim == 2.f, "cena volta fader, mute, envio, rota e ajuste do plugin, sem mexer no trim"); ok (ac (34)->fader == .33f, "faixa SAFE fica de fora da cena"); m.desfazerCena(); ok (ac (33)->fader == .1f && ac (33)->mudo && std::abs (valor (a) - .9f) < .01f, "desfazer cena"); m.carregarCena (0);
        { auto arq = pastaDados().getChildFile ("Louvor.mesacena"), tds = pastaDados().getChildFile ("todas.mesacena"), lixo = pastaDados().getChildFile ("lixo.mesacena"); lixo.replaceWithText ("oi"); ok (m.exportarCenas (arq, 0) && m.exportarCenas (tds), "cena vai para arquivo"); const float antesF = ac (33)->fader; ok (m.importarCenas (arq) == 1 && m.cenas.size() == 3 && m.cenas[2].nome == "Louvor (2)" && ac (33)->fader == antesF, "cena volta do arquivo sem mexer no som"); ac (33)->fader = .9f; m.carregarCena (2); ok (ac (33)->fader == .5f && std::abs (valor (a) - .2f) < .01f, "cena do arquivo carrega certo"); ok (m.importarCenas (lixo) == -1 && m.importarCenas (tds) == 2 && m.cenas.size() == 5, "arquivo errado e recusado; varias cenas de uma vez"); m.cenas.resize (2); m.cenaAtual = 0; m.salvarCenas(); }
        auto& at = m.atalhos[0]; at.tipo = Atalho::plugins; at.alvos = { a->uid, b->uid }; at.nome = "Afinador"; at.tecla = { 65, 0, "A" }; m.atalhos[1].tipo = Atalho::mutar; m.atalhos[1].alvos = { 201, 202 }; m.atalhos[1].nome = "Reverb voz"; m.atalhos[2].tipo = Atalho::tap; m.atalhos[3].tipo = Atalho::cena; m.atalhos[3].valor = 1; m.atalhos[4].tipo = Atalho::proxima; m.atalhos[4].tecla = { 100, 0, "F5" }; m.atalhos[0].cor = J::Colour (0xff8a5cc7); m.atalhos[0].temCor = true;
        m.pagina = 10; Tela t (m); t.setSize (1440, 880); ok (t.tecla ({ 65, 0, "A" }, false) && ! a->ligado && ! b->ligado && c->ligado, "tecla desliga o grupo de plugins, e so ele"); t.tecla ({ 65, 0, "A" }, true); ok (! a->ligado, "segurar a tecla nao repete"); t.tecla ({ 65, 0, "A" }, false); ok (a->ligado && b->ligado && m.aceso (at), "tecla liga de volta"); ok (! t.tecla ({ 66, 0, "B" }, false), "tecla sem atalho nao faz nada");
        { auto& mi = m.midi; auto msg = [&] (int tp, int n2, float v) { mi.receber ({ tp, 1, n2, v }); }; mi.aprender = std::make_unique<Midi::Mapa>(); mi.aprender->alvo = Midi::fader; mi.aprender->id = 34; msg (Midi::cc, 7, .5f); ok (! mi.aprender && mi.mapas.size() == 1, "MIDI: aprende o fader"); ac (34)->fader = ganho (0); const float f0 = ac (34)->fader; msg (Midi::cc, 7, .2f); ok (ac (34)->fader == f0, "MIDI: fader fisico longe nao da pulo"); msg (Midi::cc, 7, .76f); msg (Midi::cc, 7, .5f); ok (std::abs (dbParaFader (emDb (ac (34)->fader)) - .5) < .01, "MIDI: cruzou, assumiu"); mi.aprender = std::make_unique<Midi::Mapa>(); mi.aprender->alvo = Midi::atalho; mi.aprender->id = 1; msg (Midi::nota, 60, 1); msg (Midi::nota, 60, 1); ok (ac (201)->mudo, "MIDI: nota aciona atalho"); msg (Midi::nota, 60, 1); mi.cenaPorPrograma = true; msg (Midi::programa, 1, 1); ok (m.cenaAtual == 1, "MIDI: Program Change carrega cena"); mi.mapas.clear(); mi.cenaPorPrograma = false; }
        t.executar (1); ok (ac (201)->mudo && ac (202)->mudo && m.aceso (m.atalhos[1]), "atalho muta o reverb da voz"); t.executar (3); ok (m.cenaAtual == 1, "atalho carrega cena"); t.executar (1); m.toques.clear(); for (J::uint32 k = 0; k < 5; ++k) m.tocarTempo (1000 + k * 500); ok (m.relogio.bpm == 120.0, "TAP: 500 ms = 120 BPM");
        m.salvar (true); auto x1 = m.paraXml (true)->toString(); m.abrir (m.arquivo); ok (x1 == m.paraXml (true)->toString() && m.cenas.size() == 2 && m.insertsDe (m.atalhos[0]).size() == 2, "cenas e atalhos voltam ao reabrir"); a = ac (33)->inserts[0];
        {   // mute dos DCAs e contagem de falhas
            std::vector<float> ru (64), oL (64), oR (64); J::Random rn (5); auto roda = [&] (int nb) { for (int b2 = 0; b2 < nb; ++b2) { for (auto& s2 : ru) s2 = rn.nextFloat() * .2f - .1f; const float* e[64]; for (auto& q : e) q = ru.data(); float* s3[2] { oL.data(), oR.data() }; m.motor.processar (e, 64, s3, 2, 64); } }; for (int i = 33; i < 37; ++i) ac (i)->fader = 1.f; ac (33)->mudo = false; roda (300); m.lerNiveis(); ok (ac (109)->vis[2] > .01f, "grupo com som antes do mute");
            t.mudos.apertar (2); roda (300); m.lerNiveis(); m.lerNiveis(); roda (50); m.lerNiveis(); ok (m.motor.dca[2]->mudo && ac (109)->vis[2] < 1e-4f && ac (1)->dcas == 1u, "botao 3 do alto muta tudo do DCA 3"); t.mudos.apertar (2); ok (! m.motor.dca[2]->mudo, "de novo, abre"); m.excluir (405); t.mudos.apertar (4); ok (! m.motor.dca[4]->mudo, "DCA excluido nao responde"); m.criar (405);
            m.lerFalhas (1424, 1000); ok (m.falhasTotal() == 1424 && m.falhasNoMinuto() == 1424, "falhas contadas"); m.lerFalhas (1424, 70000); ok (m.falhasTotal() == 1424 && m.falhasNoMinuto() == 0, "falha antiga sai do ultimo minuto"); m.zerarFalhas(); m.lerFalhas (1427, 71000); ok (m.falhasTotal() == 3 && m.falhasNoMinuto() == 3, "zerar contagem"); m.lerFalhas (0, 72000); ok (m.falhasTotal() == 0, "trocar de placa recomeca a conta"); m.motor.dca[0]->mudo = true;
        }
        {   // solo
            t.solar (ac (33), false); ok (! ac (33)->solo && ! m.motor.temSolo(), "primeiro solo pergunta onde sair, sem calar o P.A."); m.soloPA = true; t.solar (ac (33), false); ok (ac (33)->solo && m.motor.temSolo() && ac (1)->principal->corta && ! ac (33)->principal->corta, "botao de solo"); t.solar (ac (34), true); ok (! ac (33)->solo && ac (34)->solo, "Option: so este"); ok (! m.paraXml()->toString().contains ("solo"), "solo nao e salvo"); t.bSolo.onClick(); ok (! m.motor.temSolo() && ! ac (1)->principal->corta, "botao SOLO do alto tira todos");
        }
        {   // tom do afinador e vinculo
            b = ac (34)->inserts[0]; c = ac (1)->inserts[0];
            ok (tom::nota ("A#/Bb") == 10 && tom::nota ("Bb") == 10 && tom::nota ("B") == 11 && tom::nota ("Db") == 1 && tom::nota ("Chromatic") == -1 && tom::nota ("Cb") == 11 && tom::nota (" F# ") == 6 && tom::nota ("Bypass") == -1 && tom::nota ("H") == -1, "le o nome das notas");
            auto toca = [&] { std::vector<float> z (64), l (64), q (64); const float* e2[64]; for (auto& o : e2) o = z.data(); float* s2[2] { l.data(), q.data() }; for (int k = 0; k < 40; ++k) m.motor.processar (e2, 64, s2, 2, 64); };      // o VST3 so guarda o ajuste com som rodando
            for (auto& o : { a, b, c }) { o->ligado = true; o->ativo = true; } m.motor.publicar(); toca(); plug (b)->lerEstado(); const auto antesT = plug (b)->estado;
            auto par = [] (auto& i, int k) { return plug (i)->inst->getParameters()[k]->getCurrentValueAsText(); }; auto& s1 = m.atalhos[10]; auto& s2 = m.atalhos[11]; auto& s3 = m.atalhos[12]; s1.tipo = s2.tipo = s3.tipo = Atalho::tom; s1.valor = 10; s2.valor = 12; s3.valor = 0; const auto g0 = valor (a);
            t.executar (10); ok (par (a, 2) == "A" && par (a, 1) == "Major" && par (b, 2) == "A" && par (c, 1) == "Major" && m.aceso (s1) && ! m.aceso (s2) && valor (a) == g0, "atalho poe todos os afinadores em La maior, sem mexer no resto"); t.executar (11); ok (par (a, 2) == "B" && par (c, 2) == "B" && m.aceso (s2) && ! m.aceso (s1), "outro atalho: Si maior"); t.executar (12); ok (par (a, 1) == "Chromatic" && m.aceso (s3), "cromatico");
            s1.valor = 13 + 4; s1.alvos = { b->uid }; t.executar (10); ok (par (b, 1) == "Natural Minor" && par (b, 2) == "E" && par (a, 1) == "Chromatic", "Mi menor so no afinador escolhido"); plug (b)->inst->getParameters()[2]->setValue (0.f); auto agora = J::Time::getMillisecondCounter(); m.passoTom (agora + 200); ok (par (b, 2) == "E", "se o plugin nao pegar, manda de novo"); m.passoTom (agora + 400); ok (m.esperas.empty() && m.tomNaoFoi.empty(), "conferiu e parou"); toca(); m.passoTom (agora + 2500); ok (m.paraLer.empty() && plug (b)->estado != antesT, "tom novo entra na sessao salva");
            plug (a)->inst->getParameters()[1]->setValue (.5f); s3.alvos = { a->uid }; ok (m.gravarTom (s3) && s3.valor == 100, "grava o tom do afinador"); t.executar (11); ok (! m.aceso (s3), "outro tom apaga"); t.executar (12); ok (par (a, 1) == "Harmonic Minor" && m.aceso (s3), "volta para a escala gravada");
            const auto x = m.paraXml()->toString(); m.vincular (a, { a->uid, b->uid }); ok (a->elo && a->elo == b->elo && ! c->elo && std::abs (valor (a) - g0) < 1e-6f, "vincular nao mexe no som"); J::uint32 r = agora + 5000; m.passoElos (r); const float vc = valor (c); poe (a, .71f); m.passoElos (r += 60); ok (std::abs (valor (b) - .71f) < .001f && valor (c) == vc, "mexeu em um, o vinculado acompanha; o outro nao"); poe (b, .3f); m.passoElos (r += 60); m.passoElos (r += 500); poe (b, .35f); m.passoElos (r += 60); ok (std::abs (valor (a) - .35f) < .001f, "vale para os dois lados");
            m.carregarCena (0); m.passoElos (J::Time::getMillisecondCounter()); ok (std::abs (valor (a) - .2f) < .01f, "cena manda em cada plugin"); poe (a, .9f); m.eloPausa = 0; m.passoElos (r += 60); toca(); m.igualar (a); toca(); ok (std::abs (valor (b) - valor (a)) < .001f, "igualar agora"); m.salvar (true); auto y = m.paraXml (true)->toString(); m.abrir (m.arquivo); ok (y == m.paraXml (true)->toString() && ac (33)->inserts[0]->elo == ac (34)->inserts[0]->elo && ac (33)->inserts[0]->elo > 0 && m.atalhos[12].valor == 100 && m.atalhos[12].txt.contains ("Harmonic"), "vinculo e tons voltam ao reabrir");
            a = ac (33)->inserts[0]; b = ac (34)->inserts[0]; c = ac (1)->inserts[0]; m.vincular (a, {}); ok (! a->elo && ! b->elo, "desvincular"); m.atalhos[10] = m.atalhos[11] = m.atalhos[12] = {}; poe (a, .2f); a->ligado = b->ligado = true; t.refazer();
        }
        {   // mover e copiar canal
            auto x = ac (33); const auto nome = x->nome; const auto ins = x->inserts; const int ent = x->entradaL, sai = x->saida; const auto env = x->envios.size(); const auto cr = m.cores[33]; const float fd = x->fader; const auto at0 = m.atalhos[14]; m.atalhos[14].tipo = Atalho::mutar; m.atalhos[14].alvos = { 33, 35 }; const auto pg = m.paginas[2].ids; const auto cena0 = m.cenas.size(); m.gravarCena (-1, "mv"); const auto antes = m.paraXml (true)->toString(); ok (Mesa::livre (*ac (60)), "60 esta livre");
            t.moverCanal (33, 60); auto y = ac (60); ok (y == x && y->nome == nome && y->inserts == ins && y->entradaL == ent && y->saida == sai && y->envios.size() == env && m.cores[60] == cr && y->fader == fd, "mover leva tudo, com os mesmos plugins, sem recarregar"); ok (Mesa::livre (*ac (33)) && ! m.cores.count (33) && ac (33)->fader == 0.f, "o canal de onde saiu fica livre");
            auto pn = m.paginas[2].ids; ok (std::find (pn.begin(), pn.end(), 60) != pn.end() && std::find (pn.begin(), pn.end(), 33) == pn.end() && m.atalhos[14].alvos[0] == 60, "pagina e atalho acompanham"); y->fader = .01f; m.carregarCena ((int) m.cenas.size() - 1); ok (std::abs (ac (60)->fader - fd) < 1e-5f && ac (33)->fader == 0.f && ac (60)->envios.size() == env, "cena gravada antes acha o canal no lugar novo");
            { m.salvar (true); const auto k = m.paraXml (true)->toString(); m.abrir (m.arquivo); ok (k == m.paraXml (true)->toString() && ac (60)->nome == nome, "continua movido ao reabrir"); t.refazer(); } t.moverCanal (60, 33); ok (ac (33)->nome == nome && m.paginas[2].ids == pg, "mover de volta"); { const auto n34 = ac (34)->nome; t.moverCanal (33, 34); ok (ac (34)->nome == nome && ac (33)->nome == n34 && ac (33)->inserts.size() == 1, "ocupado: trocam de lugar"); t.moverCanal (34, 33); }
            { t.moverCanal (33, 9999); t.moverCanal (33, 33); }
            auto o = ac (33); poe (o->inserts[0], .44f); o->envios[0]->nivel = .33f; o->envios[0]->pre = true; ac (60)->entradaL = 5; t.copiarCanal (33, 60); auto c2 = ac (60); ok (c2->nome == nome + " 2" && c2->inserts.size() == o->inserts.size() && c2->inserts[0] != o->inserts[0] && c2->inserts[0]->uid != o->inserts[0]->uid && c2->envios.size() == env && c2->envios[0] != o->envios[0] && std::abs (c2->envios[0]->nivel - .33f) < 1e-6f && c2->envios[0]->pre && c2->saida == sai && c2->dcas == o->dcas && m.cores[60] == cr, "copiar leva plugins, envios, saida, DCA e cor"); ok (c2->mudo && c2->entradaL == 5 && ! o->mudo && o->entradaL == ent, "copia nasce mutada e com a entrada dela");
            ok (std::abs (valor (c2->inserts[0]) - .44f) < .01f, "plugin copiado com o ajuste"); poe (c2->inserts[0], .9f); ok (std::abs (valor (o->inserts[0]) - .44f) < .01f, "copia independente do original"); t.desfazerLimpeza(); ok (ac (60)->nome.empty() && ac (60)->inserts.empty() && ac (60)->entradaL == 5, "desfazer a copia"); m.resetar (*ac (60)); ac (60)->entradaL = -1; m.faixaLimpa.reset();
            m.atalhos[14] = at0; m.cenas.resize (cena0); m.cenaAtual = -1; m.salvarCenas(); poe (o->inserts[0], .2f); t.refazer();
        }
        {   // arrastar plugin entre canais
            J::String er2; m.pagina = 8; auto x = m.inserir (*ac (2), d, nullptr, er2); poe (x, .3f); x->ligado = false; m.atalhos[5].tipo = Atalho::plugins; m.atalhos[5].alvos = { x->uid }; t.refazer(); t.addToDesktop (0); t.setTopLeftPosition (0, 0); t.setVisible (true); auto espera = [] (int ms) { J::MessageManager::getInstance()->runDispatchLoopUntil (ms); }; espera (100); auto src = J::Desktop::getInstance().getMainMouseSource();
            auto leva = [&] (int de, int k, int para, int slot, bool opt, const char* ft = nullptr, int aba = -1) { auto& b = t.faixaNaTela (de)->ins[k]; const auto ini = b.getScreenBounds().getCentre(); auto ev = [&] (J::Point<int> p) { return J::MouseEvent (src, b.getLocalPoint (nullptr, p).toFloat(), J::ModifierKeys (J::ModifierKeys::leftButtonModifier | (opt ? J::ModifierKeys::altModifier : 0)), 1.f, 0, 0, 0, 0, &b, &b, J::Time::getCurrentTime(), b.getLocalPoint (nullptr, ini).toFloat(), J::Time::getCurrentTime(), 1, true); };
                b.mouseDrag (ev (ini.translated (12, 5))); if (aba >= 0) { for (auto* q : t.botoes) if (q->pag == aba) b.mouseDrag (ev (q->getScreenBounds().getCentre())); espera (900); } auto* z = t.faixaNaTela (para); const auto fim = z->ins[slot].getScreenBounds().getCentre(); b.mouseDrag (ev (fim)); if (ft && J::SystemStats::getEnvironmentVariable ("FOTO", {}).isNotEmpty()) { t.arrastarPlugin (fim, opt); J::ChildProcess q; espera (20); t.arrastarPlugin (fim, opt); t.repaint(); espera (10); q.start ("import -window root /tmp/" + J::String (ft) + ".png"); q.waitForProcessToFinish (5000); b.mouseDrag (ev (fim)); } b.mouseUp (ev (fim)); espera (80); };
            leva (2, 0, 3, 0, false); ok (ac (2)->inserts.empty() && ac (3)->inserts.size() == 1 && ac (3)->inserts[0] == x && ! x->ligado && std::abs (valor (x) - .3f) < .01f && m.insertsDe (m.atalhos[5]).size() == 1, "arrastar plugin da caixa para a esteira: ajuste e atalho vao junto");
            leva (3, 0, 2, 4, true, "f_plugin"); ok (ac (3)->inserts.size() == 1 && ac (2)->inserts.size() == 1 && ac (2)->inserts[0] != x && std::abs (valor (ac (2)->inserts[0]) - .3f) < .01f && ! ac (2)->inserts[0]->ligado && ac (2)->inserts[0]->uid != x->uid, "com Option copia, com o mesmo ajuste");
            auto y = ac (2)->inserts[0]; poe (y, .7f); ok (std::abs (valor (x) - .3f) < .01f, "a copia e independente"); leva (2, 0, 3, 0, false); ok (ac (3)->inserts.size() == 2 && ac (3)->inserts[0] == y && ac (3)->inserts[1] == x, "soltar em cima de outro entra antes dele"); leva (3, 0, 3, 5, false); ok (ac (3)->inserts[0] == x && ac (3)->inserts[1] == y, "arrastar no mesmo canal muda a ordem");
            leva (3, 1, 33, 7, false, nullptr, 10); ok (ac (33)->inserts.size() == 2 && ac (33)->inserts[1] == y && m.pagina == 10, "plugin vai para canal de outra pagina"); m.motor.tirarInsert (*ac (33), y);
            m.pagina = 8; t.refazer(); espera (80); while (ac (2)->inserts.size() < 8) m.inserir (*ac (2), d, nullptr, er2); t.textos(); leva (3, 0, 2, 3, false); ok (ac (3)->inserts.size() == 1 && ac (2)->inserts.size() == 8, "canal cheio recusa e nada se perde"); ac (2)->inserts.clear(); ac (3)->inserts.clear(); m.atalhos[5] = {}; m.motor.publicar(); t.removeFromDesktop(); m.pagina = 10; t.refazer();
        }
        auto foto = [&] (const char* n) { t.addToDesktop (0); t.setTopLeftPosition (0, 0); t.setVisible (true); J::MessageManager::getInstance()->runDispatchLoopUntil (500); if (J::SystemStats::getEnvironmentVariable ("FOTO", {}).isNotEmpty()) { J::ChildProcess q; q.start ("import -window root /tmp/" + J::String (n) + ".png"); q.waitForProcessToFinish (5000); } };
        t.refazer(); foto ("f_zero"); { Remoto re (m, t); re.porta = 8099; re.senha = "123456"; re.por (true); ok (re.erro.isEmpty(), "rede liga"); { Rede outra; ok (outra.ligar (8099, "1", "2").isNotEmpty(), "porta em uso avisa em vez de travar"); } JanelaSolta q ("iPad e celular", new PainelRemoto (re), false); foto ("f_ipad"); re.por (false); ok (! re.rede.ligada(), "rede desliga"); } t.abrirBasico (33); ac (33)->basico.por (Basico::hpf, 1); ac (33)->basico.por (Basico::eq, 1); ac (33)->basico.por (Basico::g2, -5); ac (33)->basico.por (Basico::g4, 4); ac (33)->basico.por (Basico::comp, 1); foto ("f_basico"); ac (33)->basico.zerar(); t.fecharCanal(); t.porEnvio (201); foto ("f_envio"); t.porEnvio (-1); t.abrirGravador(); foto ("f_gravador"); t.jGrav.deleteAndZero(); t.escolherDestino (33, false); foto ("f_mover"); t.jDest.deleteAndZero(); t.irVista (4); foto ("f_ajustes2"); t.irVista (0); t.solar (ac (33), false); foto ("f_solo"); t.bSolo.onClick(); foto ("f_mesa"); t.irVista (2); foto ("f_cenas"); t.irVista (3); foto ("f_rotas"); t.irVista (4); foto ("f_ajustes"); t.irVista (0); t.editarAtalho (0); foto ("f_atalho"); t.jAtalho.deleteAndZero(); { const int vs[] { 1, 3, 5, 8, 10, 12, 0 }; for (int k = 0; k < 7; ++k) { auto& q = m.atalhos[(size_t) (9 + k)]; q.tipo = Atalho::tom; q.valor = vs[k]; } std::vector<int> us; for (auto& o : m.osIguais (ac (33)->inserts[0])) us.push_back (o->uid); m.vincular (ac (33)->inserts[0], us); t.executar (13); t.textos(); t.editarAtalho (13); foto ("f_tom"); t.jAtalho.deleteAndZero(); m.vincular (ac (33)->inserts[0], {}); for (int k = 9; k < 16; ++k) m.atalhos[(size_t) k] = {}; } m.fal.visto = 1424; m.fal.teve = true; { JanelaSolta q ("Falhas", new PainelFalhas (m), false); foto ("f_falhas"); } m.fal = {}; m.motor.dca[0]->mudo = false;
        ac (33)->envios[0]->nivel = .4f; const auto nome = ac (33)->nome; t.limparFaixa (33, true); ok (ac (33)->nome.empty() && ac (33)->inserts.empty() && ac (33)->envios.empty() && ! m.cores.count (33) && ac (33)->entradaL < 0 && rotulo (*ac (33)) == "33", "resetar canal volta so com o numero"); t.desfazerLimpeza(); ok (ac (33)->nome == nome && ac (33)->inserts.size() == 1 && ac (33)->envios.size() == 2 && ac (33)->saida == 109 && m.insertsDe (m.atalhos[0]).size() == 2, "desfazer traz nome, plugins, envios e atalho de volta"); t.limparFaixa (33, false); ok (ac (33)->inserts.empty() && ac (33)->nome == nome, "apagar so os plugins mantem o resto"); t.desfazerLimpeza();
        m.pagina = 0; t.refazer(); J::MessageManager::getInstance()->runDispatchLoopUntil (100); auto digita = [&] (int id, const char* s2, int c) { auto* fu = t.faixaNaTela (id); if (! fu || ! fu->campo) return false; fu->campo->setText (s2, false); fu->campo->acabar (c); J::MessageManager::getInstance()->runDispatchLoopUntil (120); return true; }; t.faixaNaTela (15)->editarNome(); bool okn = digita (15, "Quinze", 1); okn &= digita (16, "Dezesseis", 1); okn &= m.pagina == 1 && digita (17, "Dezessete", -1); okn &= m.pagina == 0 && digita (16, "x", 9); ok (okn && ac (15)->nome == "Quinze" && ac (16)->nome == "Dezesseis" && ac (17)->nome == "Dezessete", "Tab passa de nome em nome, inclusive para a proxima pagina"); t.removeFromDesktop();
    }
    m.consoleNovo(); montarExemplo (m); m.motor.preparar (48000, 64); auto ac = [&] (int i) { return m.motor.achar (i); };
    ok (m.motor.faixas.size() == 94 && ac (2)->saida == 101 && ac (101)->saida == 102 && ac (103)->saida == 102, "console: 64 canais, 16 grupos, 8 FX, 6 matrizes; caixa > bateria");
    ok (m.motor.faixasAtivas() == 20 + 10 + 1, "canais sem entrada nao gastam processador");
    for (auto& f : m.motor.faixas) if (f->tipo == Tipo::canal && f->entradaL >= 0) f->fader = J::Decibels::decibelsToGain (-3.f - (float) (f->id * 7 % 9)); ac (103)->fader = .3f; m.motor.envio (33, 201, true)->nivel = .5f; m.motor.envio (0, 301, true)->nivel = 1.f; ac (301)->saidaFis = 2;
    J::String erro;
    if (m.lista.getNumTypes())
    {
        auto d = m.lista.getTypes()[0]; auto i = m.inserir (*ac (103), d, nullptr, erro); ok (i != nullptr, "plugin VST3 carrega no grupo paralelo");
        if (i) { plug (i)->inst->getParameters()[0]->setValue (0.25f); m.inserir (*ac (1), d, nullptr, erro); m.motor.publicar(); ok (m.motor.latenciaPlugins() == 200, "latencia do plugin compensada"); }
    }
    std::vector<std::vector<float>> in (64, std::vector<float> (64)); std::vector<std::vector<float>> S (4, std::vector<float> (64)); J::Random r (3);
    auto roda = [&] (int blocos) { for (int b = 0; b < blocos; ++b) { const float* e[64]; for (size_t c = 0; c < 64; ++c) { for (auto& x : in[c]) x = (r.nextFloat() - .5f) * (.12f + .05f * (float) (c % 5)); e[c] = in[c].data(); } float* s[4] { S[0].data(), S[1].data(), S[2].data(), S[3].data() }; m.motor.processar (e, 64, s, 4, 64); } };
    roda (1500); m.lerNiveis(); ok (m.motor.master->vis[2] > 0.01f && std::abs (S[2][10] - S[0][10]) < 1e-3f, "som chega no P.A. e na matriz");
    m.salvar (true); auto antes = m.paraXml()->toString(); auto faltam = m.abrir (m.arquivo); ok (faltam.isEmpty() && antes == m.paraXml()->toString(), "sessao salva e volta identica (rotas, envios, DCAs, paginas)");
    if (m.lista.getNumTypes()) ok (std::abs (plug (ac (103)->inserts[0])->inst->getParameters()[0]->getValue() - .25f) < .01f, "ajuste do plugin volta igual");
    m.motor.preparar (48000, 64); roda (1500);
    { auto f = ac (18); f->alvoDb = -18; auto g = ac (37); g->usarAuto = false; auto& a = m.autotrim; m.lerNiveis(); a.comecar(); for (int i = 0; i < 40; ++i) { roda (10); m.lerNiveis(); } a.terminar (m.motor); ok (f->trim == 1.f, "AutoTrim so mede: nada muda antes de aplicar");
      a.aplicar (m.motor); roda (100); m.lerNiveis(); roda (400); m.lerNiveis(); ok (std::abs (emDb (f->vis[0]) + 18) < 0.5 && g->trim == 1.f, "AutoTrim: chega no alvo e respeita canal fora"); }
    ac (4)->mudo = true; if (ac (1)->inserts.size()) ac (1)->inserts[0]->ligado = false;
    { Tela t (m); t.setSize (1440, 880); auto foto = [&] (J::Component& c, const char* n) { auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.f); auto f = pastaDados().getChildFile (n); f.deleteFile(); J::FileOutputStream o (f); J::PNGImageFormat().writeImageToStream (img, o); };
      for (int p : { 8, 11, 7, 1, 4 }) { m.pagina = p; t.refazer(); for (int i = 0; i < 12; ++i) { roda (4); t.atualizar(); } foto (t, ("tela" + J::String (p) + ".png").toRawUTF8()); }
      PainelEnvios pe (m, ac (2)); foto (pe, "envios.png"); PainelAuto pa (m, [] {}); foto (pa, "auto.png"); m.pagina = 8; { auto f = m.motor.achar (1); auto d = f->inserts[0]->proc.get(); (void) d; J::String er; auto k = m.inserir (*f, plug (f->inserts[0])->desc, nullptr, er); k->compensar = false; auto z = m.inserir (*f, plug (f->inserts[0])->desc, nullptr, er); z->ativo = false; m.motor.publicar(); t.tema (Cor::baseEscuro); t.abrirCanal (1); J::MessageManager::getInstance()->runDispatchLoopUntil (150); for (int i = 0; i < 12; ++i) { roda (20); t.atualizar(); } auto& rk = *t.rack(); { const auto w0 = rk.ed->editor()->getWidth(), h0 = rk.ed->editor()->getHeight(); rk.ed->editor()->setResizeLimits (10, 10, 4000, 4000); rk.ed->editor()->setSize (2400, 1900); ok (rk.ed && rk.area.contains (rk.ed->getBounds()) && rk.ed->zoom() < .6, "plugin maior que a tela encolhe e fica no rack"); rk.ed->editor()->setSize (w0, h0); } ok (rk.ed && rk.sel == f->inserts[0] && rk.area.contains (rk.ed->getBounds()), "rack abre o plugin dentro da mesa"); rk.escolher (k); for (int i = 0; i < 12; ++i) { roda (20); t.atualizar(); } foto (t, "canal.png");
      { auto* pp = plug (k)->inst->getParameters()[0]; pp->setValue (.2f); roda (4); rk.bAB.onClick(); roda (4); pp->setValue (.8f); roda (4); rk.bAB.onClick(); roda (4); const float va = pp->getValue(); rk.bAB.onClick(); roda (4); const float vb = pp->getValue(); printf ("va %f vb %f sel %d k %d\n", va, vb, rk.sel ? rk.sel->uid.load() : -1, k->uid.load()); ok (std::abs (va - .2f) < .01f && std::abs (vb - .8f) < .01f, "comparacao A/B guarda os dois ajustes"); rk.bAB.onClick(); roda (4); rk.bCop.onClick(); rk.escolher (f->inserts[0]); rk.bCol.onClick(); ok (std::abs (plug (f->inserts[0])->inst->getParameters()[0]->getValue() - .2f) < .01f, "copiar e colar ajuste entre plugins iguais");
        auto x0 = f->inserts[0]; rk.mover (0, 2); ok (f->inserts[2] == x0 && f->inserts[0] == k && rk.sel == x0 && rk.ed, "arrastar muda a ordem sem fechar o plugin"); rk.mover (2, 0); rk.soltar(); ok (! rk.ed && t.aberto (x0.get()), "abre em janela separada"); rk.escolher (k); rk.escolher (x0); ok (rk.ed && ! t.aberto (x0.get()), "volta para dentro da mesa"); rk.abriu = 0; rk.escolher (x0); ok (! rk.ed && ! rk.sel, "clicar de novo fecha o plugin"); rk.escolher (x0); rk.escolher (x0); ok (rk.ed != nullptr, "clique duplo nao fecha sem querer"); { auto fx = f; t.fecharCanal(); J::MessageManager::getInstance()->runDispatchLoopUntil (120); t.alternarPlugin (fx, k); J::MessageManager::getInstance()->runDispatchLoopUntil (200); ok (t.rack() && t.rack()->sel == k && ! t.aberto (k.get()), "clicar no plugin pela mesa abre no rack"); t.rack()->escolher (x0); } } PainelLatencia pl (m, [] (int) {}); foto (pl, "latencia.png"); auto a = m.paraXml()->toString(); ok (a.contains ("comp=\"0\"") && a.contains ("ativo=\"0\""), "compensacao e inativo ficam na sessao"); m.motor.tirarInsert (*f, k); m.motor.tirarInsert (*f, z); if (J::SystemStats::getEnvironmentVariable ("FOTO", {}).isNotEmpty()) { t.addToDesktop (0); t.setTopLeftPosition (0, 0); t.setVisible (true); t.abrirCanal (1); J::MessageManager::getInstance()->runDispatchLoopUntil (1500); J::ChildProcess c; c.start ("import -window root /tmp/real.png"); c.waitForProcessToFinish (5000); t.removeFromDesktop(); }
      t.fecharCanal(); J::MessageManager::getInstance()->runDispatchLoopUntil (100); } t.tema (Cor::baseEscuro); for (int i = 0; i < 12; ++i) { roda (4); t.atualizar(); } foto (t, "escuro.png"); PainelAuto pb (m, [] {}); foto (pb, "auto-escuro.png"); t.tema (Cor::baseClaro); }
    for (int i = 0; i < 400; ++i) { auto f = m.motor.faixas[(size_t) r.nextInt ((int) m.motor.faixas.size())]; m.motor.definirSaida (f->id, 101 + r.nextInt (16)); roda (1); } ok (std::isfinite (S[0][0]), "troca de rotas com plugin rodando");
    m.arquivo.copyFileTo (pastaDados().getChildFile ("ipad.xml"));
    if (m.lista.getNumTypes())      // side chain, mono, desfazer, sessao com defeito e sessao para o teste de quedas
    {
        auto d = m.lista.getTypes()[0]; m.consoleNovo(); m.motor.preparar (48000, 64); auto c1 = ac (1), c2 = ac (2); for (auto& f : { c1, c2 }) { m.motor.definirEntrada (*f, f->id - 1); f->fader = 1.f; } c1->nome = "Bumbo"; c2->nome = "Voz"; auto a = m.inserir (*c1, d, nullptr, erro), b = m.inserir (*c2, d, nullptr, erro);
        ok (plug (a)->aceitaChave() && m.porChave (*c1, a, 2) && a->chave == 2 && plug (a)->usaChave(), "side chain ligado no plugin"); roda (20); ok (! a->falhou && ! m.porChave (*c1, a, 0), "toca com side chain; P.A. nao pode ser chave"); m.salvar (true); auto x = m.paraXml()->toString(); m.abrir (m.arquivo); c1 = ac (1); c2 = ac (2); a = c1->inserts[0]; b = c2->inserts[0]; ok (x == m.paraXml()->toString() && a->chave == 2 && plug (a)->usaChave(), "side chain volta ao reabrir");
        m.moverCanal (2, 5); ok (a->chave == 5, "chave acompanha o canal movido"); m.moverCanal (5, 2); m.porMono (*c1, true); ok (plug (a)->querMono && plug (a)->usaChave(), "canal mono"); roda (20); m.porMono (*c1, false); m.porChave (*c1, a, -1); ok (! plug (a)->usaChave(), "side chain desligado");
        m.fotografar(); m.hist.clear(); const auto x0 = m.paraXml()->toString(); auto inst = plug (a)->inst.get(); c1->fader = .3f; c1->basico.por (Basico::hpf, 1); m.fotografar(); const auto x1 = m.paraXml()->toString(); m.motor.tirarInsert (*c1, a); m.excluir (7); m.fotografar();
        ok (m.desfazer() && ac (1)->inserts.size() == 1 && m.existe (7) && m.paraXml()->toString() == x1, "desfazer devolve plugin tirado e canal excluido"); ok (m.desfazer() && std::abs (ac (1)->fader - 1.f) < 1e-6f && ! ac (1)->basico.algum() && m.paraXml()->toString() == x0, "desfazer fader e corte de graves"); ok (! m.desfazer(), "nada mais para desfazer"); ok (m.refazerPasso() && std::abs (ac (1)->fader - .3f) < 1e-6f, "refazer"); (void) inst; { auto i1 = ac (2)->inserts[0]; m.refazerPasso(); m.desfazer(); ok (ac (2)->inserts[0] == i1, "desfazer nao recarrega o plugin que nao mudou"); } while (m.desfazer()) {}
        { m.gravarCena (-1, "Escopo"); auto& P = *m.motor.master; auto& D = *m.motor.dca[0]; P.fader = .2f; D.fader = .2f; D.mudo = true; ac (1)->fader = .2f; ac (1)->mudo = true; m.carregarCena ((int) m.cenas.size() - 1); ok (P.fader == .2f && D.fader == .2f && D.mudo && ac (1)->fader == 1.f && ! ac (1)->mudo, "cena nao mexe no P.A. nem nos DCAs"); m.cenas.back().escopo = Escopo::fader | Escopo::saidas; ac (1)->fader = .2f; ac (1)->mudo = true; m.carregarCena ((int) m.cenas.size() - 1); ok (P.fader == 1.f && D.fader == .2f && ac (1)->fader == 1.f && ac (1)->mudo, "escopo: so faders, com o P.A."); ac (1)->mudo = false; P.fader = D.fader = 1.f; D.mudo = false; auto i1 = ac (1)->inserts[0]; i1->protegido = true; i1->ligado = false; m.cenas.back().escopo = Escopo::padrao; m.carregarCena ((int) m.cenas.size() - 1); ok (! i1->ligado, "plugin protegido fica fora da cena"); i1->protegido = false; i1->ligado = true; m.cenas.clear(); m.salvarCenas(); }
        plug (ac (1)->inserts[0])->inst->getParameters()[0]->setValueNotifyingHost (1.f); roda (40); const auto t9 = J::Time::getMillisecondCounter(); ok (plug (ac (1)->inserts[0])->naHora (t9 + 2000) && plug (ac (1)->inserts[0])->lerEstado() && ! plug (ac (1)->inserts[0])->naHora (t9 + 2000), "mexer no plugin avisa a mesa para guardar"); gravarSeguro (*m.paraXml(), pastaDados().getChildFile ("ma.xml"));
        m.salvar (true); m.salvar (true); const auto boa = m.paraXml()->toString(); m.arquivo.replaceWithText (boa.substring (0, boa.length() / 2)); { Mesa m2; m2.abrirSegura(); printf ("       %s | igual %d\n", m2.recado.toRawUTF8(), (int) (m2.paraXml()->toString() == boa)); if (m2.paraXml()->toString() != boa) { J::File ("/tmp/a1.xml").replaceWithText (boa); J::File ("/tmp/a2.xml").replaceWithText (m2.paraXml()->toString()); } ok (m2.recado.isNotEmpty() && pastaDados().findChildFiles (J::File::findFiles, false, "sessao-com-defeito*").size() == 1 && Mesa::valida (m2.arquivo), "sessao com defeito: abre a copia boa e guarda a ruim"); }
        {   // gravar e tocar de volta
            auto gp = std::make_unique<Gravador>(); auto& g = *gp; auto pasta = pastaDados().getChildFile ("grav"); pasta.deleteRecursively(); g.taxa (48000); ok (g.gravar (pasta, { { 0, "Bumbo" }, { 4, "Voz/1" } }, true).isEmpty() && g.gravando(), "comeca a gravar"); std::vector<float> a1 (64), a2 (64), z1 (64); const float* e[8]; J::int64 k = 0; const int nb = 6000;
            for (int b = 0; b < nb; ++b) { for (int i = 0; i < 64; ++i, ++k) { a1[(size_t) i] = (float) (k % 1000) / 2000.f; a2[(size_t) i] = -(float) (k % 700) / 1400.f; } for (auto& q : e) q = z1.data(); e[0] = a1.data(); e[4] = a2.data(); g.antes (e, 8, 64); g.depois (a2.data(), a1.data(), 64); if (b % 200 == 0) J::Thread::sleep (5); } g.parar(); auto fs = pasta.findChildFiles (J::File::findFiles, false, "*.wav"); ok (fs.size() == 4 && g.perdidos() == 0 && ! g.discoFalhou(), "4 arquivos, sem perder nada");
            ok (g.tocar (pasta, false).isEmpty() && std::abs (g.duracao() - nb * 64 / 48000.0) < .01, "abre a gravacao"); int maus = 0; k = 0; for (int b = 0; b < nb; ++b) { for (auto& q : e) q = z1.data(); g.antes (e, 8, 64); for (int i = 0; i < 64; ++i, ++k) maus += std::abs (e[0][i] - (float) (k % 1000) / 2000.f) > 1e-5f || std::abs (e[4][i] + (float) (k % 700) / 1400.f) > 1e-5f || e[1] != z1.data(); if (b % 50 == 0) J::Thread::sleep (3); } ok (maus == 0, "toca de volta identico, na entrada certa"); J::Thread::sleep (100); ok (g.terminou(), "avisa quando acaba"); g.pararToque(); for (auto& q : e) q = a1.data(); g.antes (e, 8, 64); ok (e[0] == a1.data(), "parou: a entrada da placa volta"); ok (g.tocar (pastaDados(), false).isNotEmpty(), "pasta sem gravacao e recusada");
        }
        if (J::SystemStats::getEnvironmentVariable ("LONGO", {}).isNotEmpty())      // 3 horas de gravacao, em ritmo acelerado
        {
            auto gp = std::make_unique<Gravador>(); auto& g = *gp; auto pasta = pastaDados().getChildFile ("culto"); g.taxa (48000); g.gravar (pasta, { { 0, "Voz" } }, false); std::vector<float> a1 (64); const float* e[2] { a1.data(), a1.data() }; const J::int64 nb = 3 * 3600 * 750ll; for (J::int64 b = 0; b < nb; ++b) { a1[0] = (float) (b % 1000) / 2000.f; g.antes (e, 1, 64); if (b % 2000 == 0) while (g.segundos() * 750 < (double) b - 4000) J::Thread::sleep (2); } g.parar(); J::WavAudioFormat w; std::unique_ptr<J::AudioFormatReader> r (w.createReaderFor (pasta.findChildFiles (J::File::findFiles, false, "*.wav")[0].createInputStream().release(), true)); J::AudioBuffer<float> z (1, 64); r->read (&z, 0, 64, (nb - 1) * 64, true, false); printf ("       %lld amostras, %d perdidos\n", (long long) r->lengthInSamples, g.perdidos()); ok (r->lengthInSamples == nb * 64 && g.perdidos() == 0 && std::abs (z.getSample (0, 0) - (float) ((nb - 1) % 1000) / 2000.f) < 1e-5f, "3 horas gravadas sem perder uma amostra"); r.reset(); pasta.deleteRecursively();
        }
        {   // mensagem de quem derrubou
            const auto nome = plug (ac (1)->inserts[0])->desc.name; guarda::Queda q; q.quando = 1000; q.fase = "tocando"; q.uids = { ac (1)->inserts[0]->uid }; m.contarQueda (q); ok (m.tituloQueda.contains (nome) && m.tituloQueda.contains ("Bumbo") && m.culpado == ac (1)->inserts[0], "queda tocando: diz o plugin e o canal"); printf ("       %s | %s\n", m.tituloQueda.toRawUTF8(), m.avisoQueda.toRawUTF8());
            { Tela t (m); t.setSize (1440, 880); t.addToDesktop (0); t.setTopLeftPosition (0, 0); t.setVisible (true); t.mostrarQueda(); J::MessageManager::getInstance()->runDispatchLoopUntil (500); if (J::SystemStats::getEnvironmentVariable ("FOTO", {}).isNotEmpty()) { J::ChildProcess p; p.start ("import -window root /tmp/f_queda.png"); p.waitForProcessToFinish (5000); } }
            q.uids.insert (ac (2)->inserts[0]->uid); m.contarQueda (q); ok (! m.culpado && m.avisoQueda.contains ("Bumbo") && m.avisoQueda.contains ("Voz"), "dois nucleos: diz os dois"); q.uids.clear(); q.modulo = guarda::moduloDaPilha ("/Applications/Rack Live.app/Contents/MacOS/Rack Live\n/System/Library/Components/CoreAudio.component/Contents/MacOS/CoreAudio\n/Library/Audio/Plug-Ins/Components/WaveShell1-AU 17.0.component/Contents/MacOS/WaveShell\n"); m.contarQueda (q); ok (q.modulo == "WaveShell1-AU 17.0" && m.tituloQueda.contains ("WaveShell"), "caiu na tela do plugin: acha pelo arquivo"); q.modulo = {}; m.contarQueda (q); ok (m.avisoQueda.contains (U ("Não deu")), "sem pista, diz que nao sabe");
        }
        ok (Mesa::copias().size() >= 1, "copia datada da sessao"); consoleParaSeguro (m, d);
    }
    m.modoSeguro = true; faltam = m.abrir (m.arquivo); if (m.lista.getNumTypes()) { auto e = plug (m.motor.achar (103)->inserts[0])->estado; ok (faltam.size() == 1 && e.getSize() > 0, "modo seguro abre sem plugin e guarda o ajuste"); }
    printf ("%d falha(s)\n", ruins); return ruins;
}
START_JUCE_APPLICATION (App)
