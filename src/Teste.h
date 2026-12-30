// Testar esta sessao: ruido no lugar das entradas, com os plugins de verdade e sem som na placa. Mede cada plugin e a mesa toda. Incluido por Tela.h.
#pragma once
struct TesteSessao : J::Thread
{
    struct Um { FaixaPtr f; std::shared_ptr<Insert> i; float medio = 0, alto = 0, pior = 0, quieto = 0, ganho = 0; double tela = -1, guarda = -1; int lat = 0; bool ausente = false, falhou = false, mudou = false; };
    struct Mesa1 { int nucleos = 1; float medio = 0, alto = 0, pior = 0; int passou = 0, blocos = 0; bool demais = false; std::map<int, int> quem; };
    Mesa& m; J::AudioWorkgroup wg; double sr = 48000; int bl = 64; std::vector<Um> v; std::vector<Mesa1> ms; std::atomic<int> feito { 0 }, etapa { 0 }; std::atomic<bool> cancelar { false }; int segundos = 30; bool semPlaca = false;
    TesteSessao (Mesa& x) : Thread ("teste da sessao"), m (x) {}
    ~TesteSessao() override { cancelar = true; stopThread (20000); }
    void comecar (int seg)      // na linha da tela, ja sem audio na placa
    {
        segundos = seg; semPlaca = m.placa.getCurrentAudioDevice() == nullptr; if (auto* d = m.placa.getCurrentAudioDevice()) { sr = d->getCurrentSampleRate(); bl = std::min (kBlocoMax, d->getCurrentBufferSizeSamples()); wg = d->getWorkgroup(); } m.testando = true; m.placa.removeAudioCallback (&m); m.motor.preparar (sr, bl); v.clear(); ms.clear();
        for (auto& f : m.todas()) for (auto& i : f->inserts) { Um u; u.f = f; u.i = i; u.ausente = plug (i)->inst == nullptr; u.lat = plug (i)->latencia(); v.push_back (u); } startRealtimeThread (RealtimeOptions().withPriority (9).withMaximumProcessingTimeMs (1000.0 * bl / sr).withPeriodMs (1000.0 * bl / sr)) || startThread (Priority::highest);
    }
    void devolver() { m.testando = false; m.equipe.parar(); m.placa.addAudioCallback (&m); if (! m.placa.getCurrentAudioDevice()) m.motor.preparar (sr, bl); }      // a placa volta a tocar, com a entrada suave de sempre
    static double agora() { return J::Time::highResolutionTicksToSeconds (J::Time::getHighResolutionTicks()); }
    static float parte (std::vector<float>& t, double p) { if (t.empty()) return 0; const auto k = (size_t) std::min ((double) t.size() - 1, p * (double) t.size()); std::nth_element (t.begin(), t.begin() + (long) k, t.end()); return t[k]; }
    struct Ruido { J::Random r { 7 }; float a = 0, b = 0, c = 0; float um() { const float w = r.nextFloat() * 2 - 1; a = .99765f * a + w * .0990460f; b = .963f * b + w * .2965164f; c = .57f * c + w * 1.0526913f; return (a + b + c + w * .1848f) * .05f; } };      // ruido rosa em volta de -20 dB
    void run() override
    {
        const J::ScopedNoDenormals sem; J::WorkgroupToken tok; if (wg) wg.join (tok); const double bloco = bl / sr; Ruido r; double folga = agora(), usado = 0;
        auto respira = [&] (double gastou) { usado += gastou; if (usado < bloco * .4) return; folga += bloco * std::max (1.0, std::ceil (usado / (bloco * .7))); usado = 0; const double t = agora(); if (folga > t) J::Thread::sleep (std::max (1, (int) ((folga - t) * 1000))); else folga = t; };      // trabalha 40% do tempo: sem folga, o macOS passa esta linha para os nucleos lentos e a medida sai errada
         std::vector<std::vector<float>> on (64, std::vector<float> ((size_t) bl)); for (auto& o : on) for (auto& x : o) x = r.um(); std::vector<float> l ((size_t) bl), q ((size_t) bl);
        for (auto& u : v)                              // 1: um plugin de cada vez, inclusive os que a mesa nao esta usando agora
        {
            if (cancelar || threadShouldExit()) return; if (! u.ausente)
            {
                auto& p = *plug (u.i); std::vector<float> t; double en = 0, sa = 0, so = 0; int ns = 0; t.reserve (1200); auto roda = [&] (int nb, bool som, bool mede) { for (int k = 0; k < nb && ! cancelar; ++k) { const auto& o = on[(size_t) (k % 64)]; for (int i = 0; i < bl; ++i) l[(size_t) i] = q[(size_t) i] = som ? o[(size_t) i] : 0.f; guarda::blocos->fetch_add (1); donos[0] = pthread_self(); marcas[0] = u.i->uid.load(); const double t0 = agora(); try { p.processar (l.data(), q.data(), bl); } catch (...) { u.falhou = true; } const double dt = agora() - t0; const float d = (float) (dt / bloco); marcas[0] = 0; respira (dt); if (mede) t.push_back (d); if (! som) { so += d; ++ns; } if (mede) for (int i = 0; i < bl; ++i) { const float y = l[(size_t) i]; if (! (std::abs (y) < 100.f)) u.falhou = true; else sa += y * y; en += o[(size_t) i] * o[(size_t) i]; } } };
                roda (150, true, false); roda (500, true, true); so = 0; ns = 0; roda (250, false, false); double s = 0; for (float x : t) s += x; u.medio = (float) (s / (double) std::max<size_t> (1, t.size())); u.quieto = ns ? (float) (so / ns) : 0; u.pior = parte (t, 1); u.alto = parte (t, .99); u.ganho = (float) (10 * std::log10 (std::max (1e-9, sa) / std::max (1e-9, en))); u.mudou = p.latencia() != u.lat; u.lat = p.latencia();
            }
            ++feito;
        }
        etapa = 1; std::vector<int> nus { 0 }; if (const int a = std::max (1, m.ajudantes()); J::SystemStats::getNumPhysicalCpus() > 1) nus.push_back (a);
        std::vector<const float*> in (256, nullptr); std::vector<std::vector<float>> sai (256, std::vector<float> ((size_t) bl)); std::vector<float*> so (256); for (size_t i = 0; i < 256; ++i) so[i] = sai[i].data();
        std::reverse (nus.begin(), nus.end()); for (int nu : nus)                             // 2: a mesa toda, no ritmo certo do relogio
        {
            m.equipe.comecar (nu, sr, bl, wg); m.motor.sempre = nu > 0; Mesa1 x; x.nucleos = nu + 1; std::vector<float> t; t.reserve ((size_t) (segundos / bloco) + 10); double prox = agora(), s = 0; const int aq = (int) (2 / bloco), nb = aq + (int) (segundos / bloco);
            for (int k = 0; k < nb && ! cancelar && ! threadShouldExit(); ++k)
            {
                for (size_t c = 0; c < 256; ++c) in[c] = on[(c * 7 + (size_t) k) % 64].data(); guarda::blocos->fetch_add (1); const double t0 = agora(); m.motor.processar (in.data(), 256, so.data(), 256, bl); const double t1 = agora(); const float d = (float) ((t1 - t0) / bloco); if (k >= aq) { t.push_back (d); s += d; if (d > 1) { ++x.passou; ++x.quem[m.motor.maiorUid]; } }
                prox += bloco; if (t1 < prox) J::Thread::sleep (std::max (0, (int) ((prox - t1) * 1000) - 1)); while (agora() < prox) pausa(); if (agora() > prox + .05) prox = agora(); if (k % 200 == 0) feito = (int) (1000.0 * k / nb); if (nu == 0 && nus.size() > 1 && k == aq + (int) (1 / bloco) && s / (double) t.size() > .85) { x.demais = true; break; }
            }
            m.motor.sempre = false; x.blocos = (int) t.size(); x.medio = (float) (s / std::max (1, x.blocos)); x.pior = parte (t, 1); x.alto = parte (t, .999); ms.push_back (x); m.equipe.parar(); if (cancelar) return;
        }
        etapa = 2;
    }
    static J::String pc (float x) { return (x < .1f ? J::String (x * 100, 1) : J::String (J::roundToInt (x * 100))) + "%"; }
    std::vector<J::String> problemas() const
    {
        std::vector<J::String> p; if (semPlaca) p.push_back (U ("SEM PLACA: medi com um bloco de exemplo (") + J::String (bl) + U ("), e sem a prioridade que o Mac dá ao áudio. Escolha a placa e o buffer do culto e teste de novo para valer.")); auto nome = [] (const Um& u) { return plug (u.i)->desc.name + " em " + U (rotulo (*u.f).c_str()); };
        for (auto& u : v) { if (u.ausente) p.push_back (U ("NÃO ABRIU: ") + nome (u)); else if (u.falhou) p.push_back (U ("SOM INVÁLIDO: ") + nome (u)); }
        if (ms.size()) { auto& x = ms.front(); if (x.passou) { int k = 0, n = 0; for (auto [a, b] : x.quem) if (b > n) { k = a; n = b; } p.push_back (U ("PASSOU DO TEMPO: ") + J::String (x.passou) + " de " + J::String (x.blocos) + " blocos com " + J::String (x.nucleos) + U (" núcleos. Mais pesado nessas horas: ") + (k ? m.nomeDoPlugin (k) : U ("nenhum plugin"))); } else if (x.alto > .7f) p.push_back (U ("NO LIMITE: a mesa chega a ") + pc (x.alto) + U (" do tempo do bloco. Suba o buffer ou alivie plugins.")); }
        for (auto& u : v) { if (u.ausente || u.falhou) continue; if (u.pior > .5f) p.push_back ("PICO DE PROCESSADOR: " + nome (u) + " chegou a " + pc (u.pior) + " do bloco sozinho"); if (u.quieto > .03f && u.quieto > u.medio * 2.5f) p.push_back (U ("PESA MAIS NO SILÊNCIO: ") + nome (u) + ", de " + pc (u.medio) + " para " + pc (u.quieto)); if (u.guarda > 60) p.push_back (U ("LENTO PARA GUARDAR O AJUSTE: ") + nome (u) + ", " + J::String (J::roundToInt (u.guarda)) + " ms"); if (u.tela > 1500) p.push_back ("TELA LENTA PARA ABRIR: " + nome (u) + ", " + J::String (u.tela / 1000, 1) + " s"); if (u.tela == -2) p.push_back (U ("SEM TELA PRÓPRIA: ") + nome (u)); if (u.mudou) p.push_back (U ("MUDA DE LATÊNCIA TOCANDO: ") + nome (u)); }
        int by = 0; float gasto = 0; for (auto& u : v) if (! u.ausente && u.i->ativo && ! u.i->ligado && m.motor.processando (u.f->id)) { ++by; gasto += u.medio; } if (by) p.push_back (J::String (by) + (by == 1 ? " plugin em bypass" : " plugins em bypass") + U (" continuam gastando ") + pc (gasto) + U (" do processador e a latência deles. Se não for usar: botão direito > Deixar inativo.")); return p;
    }
    J::String texto()
    {
        J::String s; s << "TESTE DA SESSAO\n" << m.relatorio().upToFirstOccurrenceOf ("Falhas da placa", false, false) << "Teste com " << J::String (J::roundToInt (sr)) << " Hz, bloco de " << bl << " (" << J::String (1000.0 * bl / sr, 2) << " ms)\n\nPROBLEMAS\n"; auto p = problemas(); if (p.empty()) s << "nenhum\n"; for (auto& x : p) s << "- " << x << "\n";
        s << "\nMESA TODA\n"; for (auto& x : ms) if (x.demais) s << x.nucleos << U (" núcleo: não dá conta sozinho (médio ") << pc (x.medio) << ")\n"; else s << x.nucleos << U (" núcleo(s): médio ") << pc (x.medio) << ", 99,9% dos blocos abaixo de " << pc (x.alto) << ", pior " << pc (x.pior) << ", passou do tempo " << x.passou << " de " << x.blocos << "\n"; s << U ("Latência dos plugins até o P.A.: ") << J::String (m.ms (m.motor.latenciaPlugins()), 1) << " ms\n\nCADA PLUGIN (medio | 99% | pior | no silencio | latencia | ganho | guardar | abrir a tela)\n";
        auto w = v; std::stable_sort (w.begin(), w.end(), [] (auto& a, auto& b) { return a.medio > b.medio; }); for (auto& u : w) { s << plug (u.i)->desc.name << " [" << plug (u.i)->desc.pluginFormatName << " " << plug (u.i)->desc.version << "] em " << U (rotulo (*u.f).c_str()) << (! m.motor.processando (u.f->id) ? U (" (sem entrada: agora não gasta)") : J::String (! u.i->ativo ? " (inativo)" : ! u.i->ligado ? " (bypass)" : "")) << (plug (u.i)->emMono() ? " mono" : "") << ": "; if (u.ausente) s << U ("NÃO ABRIU\n"); else s << pc (u.medio) << " | " << pc (u.alto) << " | " << pc (u.pior) << " | " << pc (u.quieto) << " | " << J::String (m.ms (u.lat), 2) << " ms | " << txtDb (u.ganho) << " dB | " << (u.guarda < 0 ? J::String ("-") : J::String (u.guarda, 1) + " ms") << " | " << (u.tela < 0 ? J::String ("-") : J::String (J::roundToInt (u.tela)) + " ms") << "\n"; } s << "\nDIARIO\n" << m.relatorio(); return s;
    }
};

struct PainelTeste : J::Component, J::Timer
{
    Mesa& m; TesteSessao t { m }; J::TextButton vai { U ("Começar o teste") }, copia { U ("Copiar relatório") }; J::TextEditor sai; int fase = 0; size_t k = 0; std::set<J::String> telas; std::unique_ptr<JanelaPlugin> jan; double t0 = 0; bool devolvido = true; J::String linha; int seg = 30; std::function<bool (const Insert*)> aberto;
    PainelTeste (Mesa& x) : m (x)
    {
        for (J::Component* c : { (J::Component*) &vai, (J::Component*) &copia, (J::Component*) &sai }) addAndMakeVisible (c); copia.setEnabled (false); sai.setMultiLine (true); sai.setReadOnly (true); sai.setFont (J::FontOptions (13.5f)); vai.setColour (J::TextButton::buttonColourId, Cor::destaque); vai.setColour (J::TextButton::textColourOffId, J::Colours::white);
        sai.setText (U ("O P.A. FICA MUDO durante o teste. Não use no culto.\n\nA mesa toca um ruído por dentro, com os seus plugins de verdade e sem mandar som para a placa. No fim mostra quem não abriu, quem pesa mais e se este Mac dá conta da sessão com o buffer de agora.\n\nLeva uns 2 a 4 minutos. A sessão não muda. Se um plugin derrubar o programa, ele reabre e diz qual foi: isso também é resultado do teste."), false);
        vai.onClick = [this] { if (fase == 0) iniciar(); else parar(); }; copia.onClick = [this] { J::SystemClipboard::copyTextToClipboard (t.texto()); copia.setButtonText ("Copiado!"); }; setSize (760, 560);
    }
    ~PainelTeste() override { parar(); }
    void iniciar() { m.salvar (true); if (m.gravador.gravando()) { sai.setText (U ("Pare a gravação antes de testar."), false); return; } devolvido = false; k = 0; telas.clear(); copia.setEnabled (false); copia.setButtonText (U ("Copiar relatório")); vai.setButtonText ("Parar"); t.cancelar = false; t.feito = 0; t.etapa = 0; fase = 1; t.comecar (seg); startTimerHz (15); }
    void parar() { t.cancelar = true; t.stopThread (20000); jan.reset(); stopTimer(); if (! devolvido) { devolvido = true; t.devolver(); } if (fase) { fase = 0; vai.setButtonText (U ("Começar o teste")); } }
    void mostra (const J::String& s) { if (s != linha) { linha = s; sai.setText (s, false); } }
    void timerCallback() override
    {
        if (fase == 1)
        {
            const int n = (int) t.v.size(); if (t.etapa == 0) mostra ("1 de 3   Medindo cada plugin: " + J::String (std::min (n, t.feito + 1)) + " de " + J::String (n) + (t.feito < n ? "\n\n" + plug (t.v[(size_t) t.feito.load()].i)->desc.name + " em " + U (rotulo (*t.v[(size_t) t.feito.load()].f).c_str()) : J::String())); else if (t.etapa == 1) mostra (U ("2 de 3   A mesa toda tocando, no ritmo de verdade: ") + J::String (t.feito / 10) + "%");
            if (! t.isThreadRunning()) { fase = 2; k = 0; }
            return;
        }
        if (fase != 2) return;                          // 3: ajuste e tela, um plugin por vez, com o som parado
        if (jan) { if (J::Time::getMillisecondCounterHiRes() - t0 < 250) return; jan.reset(); ++k; return; }
        if (k >= t.v.size()) { const auto s = t.texto(); pastaDados().getChildFile ("teste-da-sessao.txt").replaceWithText (s); parar(); auto p = t.problemas(); J::String r; r << (p.empty() ? U ("TUDO CERTO.\n\n") : J::String ((int) p.size()) + (p.size() == 1 ? U (" PONTO PARA OLHAR\n\n") : U (" PONTOS PARA OLHAR\n\n"))); for (auto& x : p) r << U ("•  ") << x << "\n"; r << U ("\nCopie o relatório para ter tudo.\n\n") << s.fromFirstOccurrenceOf ("MESA TODA", true, false); linha.clear(); mostra (r); sai.setCaretPosition (0); copia.setEnabled (true); return; }
        auto& u = t.v[k]; mostra ("3 de 3   Ajustes e telas: " + J::String ((int) k + 1) + " de " + J::String ((int) t.v.size()) + "\n\n" + plug (u.i)->desc.name); if (u.ausente) { ++k; return; }
        const guarda::Abrindo aviso (pastaDados(), u.i->uid, plug (u.i)->desc.name); const auto a = J::Time::getMillisecondCounterHiRes(); { J::MemoryBlock b; plug (u.i)->inst->getStateInformation (b); } u.guarda = J::Time::getMillisecondCounterHiRes() - a;
        if (! telas.insert (plug (u.i)->desc.createIdentifierString()).second || plug (u.i)->inst->getActiveEditor()) { ++k; return; } if (! plug (u.i)->inst->hasEditor()) { u.tela = -2; ++k; return; } t0 = J::Time::getMillisecondCounterHiRes(); jan = std::make_unique<JanelaPlugin> (m, u.i, "teste", Cor::fundo, true); u.tela = J::Time::getMillisecondCounterHiRes() - t0; t0 = J::Time::getMillisecondCounterHiRes();
    }
    void paint (J::Graphics& g) override { g.fillAll (Cor::fundo); }
    void resized() override { auto r = getLocalBounds().reduced (14); auto b = r.removeFromBottom (36); vai.setBounds (b.removeFromRight (180)); copia.setBounds (b.removeFromLeft (170)); r.removeFromBottom (10); sai.setBounds (r); }
};
