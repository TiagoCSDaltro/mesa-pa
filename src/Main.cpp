#include <juce_gui_extra/juce_gui_extra.h>
#include "Tela.h"
#include <csignal>
#include <unistd.h>

static J::File executavel() { return J::File::getSpecialLocation (J::File::currentExecutableFile); }

struct App : J::JUCEApplication
{
    struct Janela : J::DocumentWindow
    {
        Janela (Mesa& m) : DocumentWindow ("Mesa PA " VERSAO_APP, Cor::fundo, allButtons)
        { setUsingNativeTitleBar (true); setContentOwned (new Tela (m), false); setResizable (true, false); auto area = J::Desktop::getInstance().getDisplays().getPrimaryDisplay() ? J::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userBounds.toNearestInt().reduced (6, 20) : J::Rectangle<int> (0, 0, 1440, 880); centreWithSize (std::min (1600, area.getWidth()), std::min (960, area.getHeight())); setVisible (true); }
        void closeButtonPressed() override
        {
            J::NativeMessageBox::showOkCancelBox (J::MessageBoxIconType::WarningIcon, U ("Fechar a Mesa PA?"), U ("O som do P.A. para na hora."), nullptr,
                J::ModalCallbackFunction::create ([] (int r) { if (r) quit(); }));
        }
    };
    std::unique_ptr<Mesa> mesa; std::unique_ptr<Janela> janela; std::unique_ptr<J::InterProcessLock> unica; std::unique_ptr<J::LookAndFeel> visual; J::File marca;
    int codigo = 0;

    const J::String getApplicationName() override { return "Mesa PA"; }
    const J::String getApplicationVersion() override { return VERSAO_APP; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const J::String&) override
    {
        auto a = getCommandLineParameterArray();
        if (a.size() == 4 && a[0] == "--varrer") { varrer (a[1], a[2], J::File (a[3])); return; }
        if (a.size() == 3 && a[0] == "--vigia")  { vigiar (a[1].getIntValue(), a[2].getIntValue()); return; }

        unica = std::make_unique<J::InterProcessLock> ("mesa-pa-principal" + J::String (pastaDados().getFullPathName().hashCode()));
        if (! unica->enter (3000)) { quit(); return; }
        Cor::carregar(); visual = std::make_unique<Visu>(); J::LookAndFeel::setDefaultLookAndFeel (visual.get());
        const int quedas = a.size() >= 2 && a[0] == "--recuperado" ? a[1].getIntValue() : 0;
        mesa = std::make_unique<Mesa>(); mesa->modoSeguro = quedas >= 3;
        J::StringArray faltam; if (mesa->arquivo.existsAsFile()) faltam = mesa->abrir (mesa->arquivo);
        if (a.contains ("--teste")) { codigo = testar (*mesa); setApplicationReturnValue (codigo); quit(); return; }
        J::Desktop::getInstance().setScreenSaverEnabled (false);
        janela = std::make_unique<Janela> (*mesa); auto* tela = dynamic_cast<Tela*> (janela->getContentComponent());

        marca = pastaDados().getChildFile ("rodando-" + J::String (getpid())); marca.create();
        J::ChildProcess v; v.start (J::StringArray { executavel().getFullPathName(), "--vigia", J::String (getpid()), J::String (quedas) }, 0);

       #if JUCE_MAC
        J::RuntimePermissions::request (J::RuntimePermissions::recordAudio, [this] (bool) { if (mesa) mesa->abrirPlaca(); });
       #else
        mesa->abrirPlaca();
       #endif
        pastaDados().getChildFile ("abriu-ok").create(); auto voltou = pastaDados().getChildFile ("voltou-versao");
        if (voltou.existsAsFile()) { voltou.deleteFile(); tela->avisar (U ("A versão nova não abriu neste Mac. Voltei para a anterior, com sua sessão intacta.")); }
        else if (mesa->modoSeguro) tela->avisar (U ("MODO SEGURO: o programa caiu várias vezes seguidas e abriu sem plugins para o som continuar. Os ajustes estão guardados."));
        else if (quedas) tela->avisar (U ("O programa caiu e voltou sozinho com a última sessão."));
        else if (faltam.size()) tela->avisar (U ("Não carregou: ") + faltam.joinIntoString (", ") + U (". O som passa direto e os ajustes estão guardados."));
    }
    void systemRequestedQuit() override { if (janela) janela->closeButtonPressed(); else quit(); }
    void shutdown() override
    {
        if (mesa && ! mesa->modoSeguro && janela) mesa->salvar (true);
        marca.deleteFile(); janela.reset(); mesa.reset(); J::LookAndFeel::setDefaultLookAndFeel (nullptr); visual.reset(); unica.reset();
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
    void vigiar (int pid, int quedas)
    {
       #if JUCE_MAC
        J::Process::setDockIconVisible (false);
       #endif
        const auto ini = J::Time::getMillisecondCounter(); auto m = pastaDados().getChildFile ("rodando-" + J::String (pid));
        while (::kill (pid, 0) == 0) J::Thread::sleep (100);
        if (m.existsAsFile())
        {
            m.deleteFile(); const int n = J::Time::getMillisecondCounter() - ini > 60000 ? 1 : quedas + 1;
            if (n <= 5)
            {
                J::ChildProcess c; J::StringArray arg;
               #if JUCE_MAC
                arg = { "/usr/bin/open", "-n", J::File::getSpecialLocation (J::File::currentApplicationFile).getFullPathName(), "--args", "--recuperado", J::String (n) };
               #else
                arg = { executavel().getFullPathName(), "--recuperado", J::String (n) };
               #endif
                c.start (arg, 0); J::Thread::sleep (500);
            }
        }
        quit();
    }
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

int App::testar (Mesa& m)      // usado so no desenvolvimento: ./"Mesa PA" --teste
{
    int ruins = 0; auto ok = [&] (bool c, const char* t) { printf ("%s  %s\n", c ? "ok   " : "FALHA", t); if (! c) ruins++; };
    auto dir = J::File (J::SystemStats::getEnvironmentVariable ("MESA_VST3", {}));
    { ok (Atualizador::maisNova ("v0.2.10", "0.2.9") && ! Atualizador::maisNova ("0.2.9", "0.2.9") && ! Atualizador::maisNova ("v0.1.9", "0.2.0"), "compara versoes"); pastaDados().getChildFile ("trocar.sh").replaceWithText (Atualizador::roteiro(), false, false, "\n"); }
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
      auto anda = [&] (int id, int alt) { FaixaUI u (m, m.motor.achar (id), t); u.setSize (80, alt); u.fader.setValue (0, J::dontSendNotification); auto src = J::Desktop::getInstance().getMainMouseSource(); auto ev = [&] (float y, bool d) { return J::MouseEvent (src, { 20.f, y }, J::ModifierKeys::leftButtonModifier, 1.f, 0, 0, 0, 0, &u.fader, &u.fader, J::Time::getCurrentTime(), { 20.f, 200.f }, J::Time::getCurrentTime(), 1, d); }; const float p0 = u.fader.getPositionOfValue (0); u.fader.mouseDown (ev (200, false)); u.fader.mouseDrag (ev (250, true)); u.fader.mouseDrag (ev (300, true)); const float p1 = u.fader.getPositionOfValue (u.fader.getValue()); u.fader.mouseUp (ev (300, true)); m.motor.achar (id)->fader = 1.f; return p1 - p0; };
      float pior = 0; for (int alt : { 620, 740, 1000 }) for (int id : { 1, 33, 64, 101, 116, 201, 301, 401, 410, 0 }) pior = std::max (pior, std::abs (anda (id, alt) - 100)); printf ("       maior erro: %.2f px\n", pior); ok (pior < 1, "todos os faders acompanham o mouse, em qualquer tamanho de tela");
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
      PainelEnvios pe (m, ac (2)); foto (pe, "envios.png"); PainelAuto pa (m, [] {}); foto (pa, "auto.png"); m.pagina = 8; { auto f = m.motor.achar (1); auto d = f->inserts[0]->proc.get(); (void) d; J::String er; auto k = m.inserir (*f, plug (f->inserts[0])->desc, nullptr, er); k->compensar = false; auto z = m.inserir (*f, plug (f->inserts[0])->desc, nullptr, er); z->ativo = false; m.motor.publicar(); t.tema (Cor::baseEscuro); t.abrirCanal (1); J::MessageManager::getInstance()->runDispatchLoopUntil (150); for (int i = 0; i < 12; ++i) { roda (20); t.atualizar(); } auto& rk = *t.rack(); ok (rk.ed && rk.sel == f->inserts[0] && rk.area.contains (rk.ed->getBounds()), "rack abre o plugin dentro da mesa"); rk.escolher (k); for (int i = 0; i < 12; ++i) { roda (20); t.atualizar(); } foto (t, "canal.png");
      { auto* pp = plug (k)->inst->getParameters()[0]; pp->setValue (.2f); rk.bAB.onClick(); pp->setValue (.8f); rk.bAB.onClick(); const float va = pp->getValue(); rk.bAB.onClick(); const float vb = pp->getValue(); ok (std::abs (va - .2f) < .01f && std::abs (vb - .8f) < .01f, "comparacao A/B guarda os dois ajustes"); rk.bAB.onClick(); rk.bCop.onClick(); rk.escolher (f->inserts[0]); rk.bCol.onClick(); ok (std::abs (plug (f->inserts[0])->inst->getParameters()[0]->getValue() - .2f) < .01f, "copiar e colar ajuste entre plugins iguais");
        auto x0 = f->inserts[0]; rk.mover (0, 2); ok (f->inserts[2] == x0 && f->inserts[0] == k && rk.sel == x0 && rk.ed, "arrastar muda a ordem sem fechar o plugin"); rk.mover (2, 0); rk.soltar(); ok (! rk.ed && t.aberto (x0.get()), "abre em janela separada"); rk.escolher (k); rk.escolher (x0); ok (rk.ed && ! t.aberto (x0.get()), "volta para dentro da mesa"); } PainelLatencia pl (m, [] (int) {}); foto (pl, "latencia.png"); auto a = m.paraXml()->toString(); ok (a.contains ("comp=\"0\"") && a.contains ("ativo=\"0\""), "compensacao e inativo ficam na sessao"); m.motor.tirarInsert (*f, k); m.motor.tirarInsert (*f, z); if (J::SystemStats::getEnvironmentVariable ("FOTO", {}).isNotEmpty()) { t.addToDesktop (0); t.setTopLeftPosition (0, 0); t.setVisible (true); t.abrirCanal (1); J::MessageManager::getInstance()->runDispatchLoopUntil (1500); J::ChildProcess c; c.start ("import -window root /tmp/real.png"); c.waitForProcessToFinish (5000); t.removeFromDesktop(); }
      t.fecharCanal(); J::MessageManager::getInstance()->runDispatchLoopUntil (100); } t.tema (Cor::baseEscuro); for (int i = 0; i < 12; ++i) { roda (4); t.atualizar(); } foto (t, "escuro.png"); PainelAuto pb (m, [] {}); foto (pb, "auto-escuro.png"); t.tema (Cor::baseClaro); }
    for (int i = 0; i < 400; ++i) { auto f = m.motor.faixas[(size_t) r.nextInt ((int) m.motor.faixas.size())]; m.motor.definirSaida (f->id, 101 + r.nextInt (16)); roda (1); } ok (std::isfinite (S[0][0]), "troca de rotas com plugin rodando");
    m.modoSeguro = true; faltam = m.abrir (m.arquivo); if (m.lista.getNumTypes()) { auto e = plug (m.motor.achar (103)->inserts[0])->estado; ok (faltam.size() == 2 && e.getSize() > 0, "modo seguro abre sem plugin e guarda o ajuste"); }
    printf ("%d falha(s)\n", ruins); return ruins;
}
START_JUCE_APPLICATION (App)
