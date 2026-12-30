// Menu lateral, atalhos, cenas e rotas. Incluido por Tela.h.
#pragma once

struct ListaMarcar : J::Component, J::ListBoxModel, J::TextEditor::Listener    // escolher varios itens, com busca
{
    struct Item { J::String texto; J::Colour cor; int id; bool on; };
    std::vector<Item> todos; std::vector<int> ver; std::function<void (std::vector<int>)> mudou; J::TextEditor campo; J::ListBox lista { {}, this }; J::String titulo, dica; J::TextButton marca { "Marcar os que aparecem" }, limpa { "Desmarcar todos" }; J::String vazio;
    ListaMarcar (std::vector<Item> v, J::String semNada, std::function<void (std::vector<int>)> f) : todos (std::move (v)), mudou (std::move (f)), vazio (std::move (semNada))
    {
        for (J::Component* c : { (J::Component*) &campo, (J::Component*) &lista, (J::Component*) &marca, (J::Component*) &limpa }) addAndMakeVisible (c); campo.setFont (J::FontOptions (16.f)); campo.setIndents (8, 7); campo.setTextToShowWhenEmpty (U ("Pesquisar…"), Cor::fraco); campo.addListener (this); lista.setRowHeight (32);
        marca.onClick = [this] { for (int i : ver) todos[(size_t) i].on = true; avisa(); }; limpa.onClick = [this] { for (auto& i : todos) i.on = false; avisa(); }; setSize (440, 480); filtrar();
    }
    void filtrar() { ver.clear(); auto ps = J::StringArray::fromTokens (campo.getText(), false); for (int i = 0; i < (int) todos.size(); ++i) { const auto n = soLetras (todos[(size_t) i].texto); bool ok = true; for (auto& p : ps) ok &= n.contains (soLetras (p)); if (ok) ver.push_back (i); } lista.updateContent(); lista.repaint(); repaint(); }
    void textEditorTextChanged (J::TextEditor&) override { filtrar(); }
    void avisa() { std::vector<int> v; for (auto& i : todos) if (i.on) v.push_back (i.id); mudou (v); lista.repaint(); }
    int getNumRows() override { return (int) ver.size(); }
    void listBoxItemClicked (int r, const J::MouseEvent&) override { if (r < (int) ver.size()) { auto& i = todos[(size_t) ver[(size_t) r]]; i.on = ! i.on; avisa(); } }
    void paintListBoxItem (int r, J::Graphics& g, int w, int h, bool) override
    {
        if (r >= (int) ver.size()) return; auto& i = todos[(size_t) ver[(size_t) r]]; g.setColour (i.on ? Cor::destaque.withAlpha (.3f) : r % 2 ? Cor::campo : Cor::cartao); g.fillRect (0, 0, w, h - 1); g.setColour (i.cor); g.fillRoundedRectangle (8, 7, 6, (float) h - 15, 3);
        J::Rectangle<float> q (24, ((float) h - 17) / 2, 16, 16); g.setColour (i.on ? Cor::destaque : Cor::fosco); if (i.on) g.fillRoundedRectangle (q, 3); else g.drawRoundedRectangle (q, 3, 1.4f); if (i.on) { J::Path p; p.startNewSubPath (q.getX() + 3.5f, q.getCentreY()); p.lineTo (q.getX() + 7, q.getBottom() - 4); p.lineTo (q.getRight() - 3, q.getY() + 4); g.setColour (J::Colours::white); g.strokePath (p, J::PathStrokeType (2)); }
        g.setColour (Cor::texto); g.setFont (J::FontOptions (14.f)); g.drawText (i.texto, 52, 0, w - 60, h - 1, J::Justification::centredLeft, true);
    }
    void cabeca (const J::String& t, const J::String& d) { titulo = t; dica = d; setSize (getWidth(), getHeight() + 74); resized(); }
    void paint (J::Graphics& g) override { g.fillAll (Cor::fundo); if (titulo.isEmpty()) return; g.setColour (Cor::texto); g.setFont (J::FontOptions (17.f, J::Font::bold)); g.drawText (titulo, 12, 8, getWidth() - 24, 24, J::Justification::centredLeft, true); g.setColour (Cor::fraco); g.setFont (J::FontOptions (13.f)); g.drawFittedText (dica, 12, 32, getWidth() - 24, 44, J::Justification::topLeft, 3); }
    void paintOverChildren (J::Graphics& g) override { if (! ver.empty()) return; g.setColour (Cor::fraco); g.setFont (J::FontOptions (14.f)); g.drawFittedText (todos.empty() ? vazio : U ("Nada com esse nome."), lista.getBounds().reduced (20), J::Justification::centred, 3); }
    void resized() override { auto r = getLocalBounds().reduced (10); if (titulo.isNotEmpty()) r.removeFromTop (74); campo.setBounds (r.removeFromTop (34)); r.removeFromTop (8); auto b = r.removeFromBottom (32); r.removeFromBottom (8); marca.setBounds (b.removeFromLeft (b.getWidth() / 2 - 3)); b.removeFromLeft (6); limpa.setBounds (b); lista.setBounds (r); }
};

struct EditorAtalho : J::Component, J::Timer
{
    Mesa& m; int k; std::function<void()> mudou; std::function<void (std::function<void (Tecla)>)> pedirTecla; J::TextEditor nome; J::ComboBox tipo, valor; J::TextButton alvo, tecla, semTecla { "Tirar tecla" }, limpar { "Limpar atalho" }, corB { "Cor..." }; J::Component::SafePointer<JanelaSolta> jl; bool esperando = false;
    Atalho& a() { return m.atalhos[(size_t) k]; }
    EditorAtalho (Mesa& x, int n, std::function<void()> f, std::function<void (std::function<void (Tecla)>)> t) : m (x), k (n), mudou (std::move (f)), pedirTecla (std::move (t))
    {
        for (J::Component* c : { (J::Component*) &nome, (J::Component*) &tipo, (J::Component*) &valor, (J::Component*) &alvo, (J::Component*) &tecla, (J::Component*) &semTecla, (J::Component*) &limpar, (J::Component*) &corB }) addAndMakeVisible (c);
        nome.setFont (J::FontOptions (16.f)); nome.setIndents (8, 7); nome.setText (a().nome, false); nome.setTextToShowWhenEmpty (U ("Ex.: Afinador, Reverb voz"), Cor::fraco); nome.onTextChange = [this] { a().nome = nome.getText().trim(); foi(); };
        const char* ts[] { "Nada", "Ligar e desligar plugins", "Mutar canais, grupos ou efeitos", "Carregar uma cena", "Próxima cena", "Cena anterior", "Marcar o tempo (TAP)", "Abrir uma página", "Mudar o tom do afinador", "Próximo momento do roteiro" }; for (int i = 0; i < 10; ++i) tipo.addItem (U (ts[i]), i + 1);
        tipo.setSelectedId (a().tipo + 1, J::dontSendNotification); tipo.onChange = [this] { a().tipo = tipo.getSelectedId() - 1; a().alvos.clear(); a().valor = 0; foi(); textos(); }; valor.onChange = [this] { const int v = valor.getSelectedId(); if (a().tipo == Atalho::tom && v == 102) { m.gravarTom (a()); foi(); textos(); return; } a().valor = v - 1; foi(); repaint(); }; alvo.onClick = [this] { escolher(); };
        tecla.onClick = [this] { esperando = true; textos(); J::Component::SafePointer<EditorAtalho> s (this); pedirTecla ([s] (Tecla t2) { if (! s) return; s->esperando = false; if (t2.vale()) { for (auto& o : s->m.atalhos) if (o.tecla == t2) o.tecla = {}; s->a().tecla = t2; s->foi(); } s->textos(); }); };
        semTecla.onClick = [this] { a().tecla = {}; foi(); textos(); }; limpar.onClick = [this] { a() = {}; nome.setText ({}, false); tipo.setSelectedId (1, J::dontSendNotification); foi(); textos(); };
        corB.onClick = [this] { J::PopupMenu p; J::Component::SafePointer<EditorAtalho> s (this); for (auto& c : paleta()) { J::PopupMenu::Item i (c.nome); i.colour = J::Colour (c.cor); i.action = [s, v = c.cor] { if (s) { s->a().cor = J::Colour (v); s->a().temCor = true; s->foi(); s->textos(); } }; p.addItem (i); } p.addItem ("Sem cor", [s] { if (s) { s->a().temCor = false; s->foi(); s->textos(); } }); p.showMenuAsync (J::PopupMenu::Options().withTargetComponent (corB)); };
        addAndMakeVisible (bMi); bMi.onClick = [this] { if (m.midi.de (Midi::atalho, k)) { m.midi.esquecer (Midi::atalho, k); m.sujo = true; } else { if (! m.midi.ligado) m.midi.por (true); auto a2 = std::make_unique<Midi::Mapa>(); a2->alvo = Midi::atalho; a2->id = k; m.midi.aprender = std::move (a2); m.sujo = true; } timerCallback(); }; timerCallback(); setSize (460, 330); textos(); startTimer (400);
    }
    ~EditorAtalho() override { if (esperando) pedirTecla (nullptr); jl.deleteAndZero(); }
    J::TextButton bMi; void timerCallback() override { auto* q = m.midi.de (Midi::atalho, k); bMi.setButtonText (m.midi.aprender && m.midi.aprender->alvo == Midi::atalho && m.midi.aprender->id == k ? U ("Aperte no controlador…") : q ? "MIDI: " + Midi::texto (q->tipo, q->canal, q->num) : J::String ("Aprender MIDI...")); if (a().tipo == Atalho::tom) repaint(); }
    void foi() { m.sujo = true; mudou(); }
    void textos()
    {
        const int t = a().tipo; const bool tm = t == Atalho::tom; alvo.setVisible (t == Atalho::plugins || t == Atalho::mutar || tm); valor.setVisible (t == Atalho::cena || t == Atalho::pagina || tm); resized(); const int n = t == Atalho::plugins ? (int) m.insertsDe (a()).size() : (int) a().alvos.size();
        alvo.setButtonText (t == Atalho::plugins ? (n ? J::String (n) + (n == 1 ? " plugin" : " plugins") + "  -  mudar" : J::String ("Escolher plugins...")) : (n ? J::String (n) + (n == 1 ? " faixa" : " faixas") + "  -  mudar" : J::String ("Escolher faixas..."))); if (tm) alvo.setButtonText (a().alvos.empty() ? J::String ("Todos os afinadores") : J::String ((int) m.afinadores (a()).size()) + " afinador(es)");
        valor.clear (J::dontSendNotification); if (t == Atalho::cena) for (int i = 0; i < (int) m.cenas.size(); ++i) valor.addItem (J::String (i + 1) + "  " + m.cenas[(size_t) i].nome, i + 1); if (t == Atalho::pagina) { const char* p[] { "1-16", "17-32", "33-48", "49-64", "FX", "Grupos", "Matrizes", "DCA" }; for (int i = 0; i < 8; ++i) valor.addItem (p[i], i + 1); for (int i = 0; i < (int) m.paginas.size(); ++i) valor.addItem (m.paginas[(size_t) i].nome, i + 9); }
        if (tm)
        {
            if (a().valor == 100) valor.addItem ("Gravado: " + a().txt, 101); valor.addItem (tom::nome (0, false), 1); for (int g = 0; g < 2; ++g) { valor.addSectionHeading (g ? "Menor" : "Maior"); for (int i = 1; i <= 12; ++i) valor.addItem (tom::nome (g * 12 + i, false), g * 12 + i + 1); }
            valor.addSeparator(); valor.addItem (U ("Gravar como está no afinador agora"), 102); valor.setItemEnabled (102, ! m.afinadores (a()).empty());
        }
        valor.setTextWhenNothingSelected (t == Atalho::cena && m.cenas.empty() ? U ("Grave uma cena primeiro") : J::String ("Escolher...")); if (valor.getNumItems()) valor.setSelectedId (a().valor + 1, J::dontSendNotification);
        tecla.setButtonText (esperando ? U ("Aperte a tecla… (Esc cancela)") : a().tecla.vale() ? "Tecla:  " + a().tecla.nome : J::String ("Escolher tecla...")); tecla.setColour (J::TextButton::buttonColourId, esperando ? Cor::destaque : Cor::campo); semTecla.setEnabled (a().tecla.vale()); corB.setColour (J::TextButton::buttonColourId, a().temCor ? a().cor : Cor::campo); repaint();
    }
    void escolher()
    {
        std::vector<ListaMarcar::Item> v; auto tem = [&] (int id) { return std::find (a().alvos.begin(), a().alvos.end(), id) != a().alvos.end(); }; const bool tm = a().tipo == Atalho::tom, pl = a().tipo == Atalho::plugins || tm;
        for (auto& f : m.todas()) { if (f->oculta) continue; const auto n = U (rotulo (*f).c_str()); if (! pl) v.push_back ({ n, m.cor (f->id), f->id, tem (f->id) }); else for (auto& i : f->inserts) if (! tm || plug (i)->afina().afinador()) v.push_back ({ plug (i)->desc.name + "   (" + n + ")", m.cor (f->id), i->uid, tem (i->uid) }); }
        J::Component::SafePointer<EditorAtalho> s (this); jl.deleteAndZero(); jl = new JanelaSolta (tm ? U ("Afinadores deste atalho (nenhum = todos)") : pl ? U ("Plugins deste atalho") : U ("Faixas deste atalho"), new ListaMarcar (std::move (v), tm ? U ("Nenhum afinador na mesa ainda.") : pl ? U ("Nenhum canal tem plugin ainda.") : J::String(), [s] (std::vector<int> x) { if (s) { s->a().alvos = std::move (x); s->foi(); s->textos(); } }), true);
    }
    void paint (J::Graphics& g) override { g.fillAll (Cor::fundo); g.setColour (Cor::fraco); g.setFont (J::FontOptions (13.f)); const char* n[] { "Nome", "O que faz", "", "Tecla" }; int y = 16; for (auto* s : n) { g.drawText (U (s), 14, y, 84, 34, J::Justification::centredLeft); y += 46; } if (a().tipo == Atalho::plugins) g.drawFittedText (U ("Se algum estiver ligado, desliga todos. Se todos estiverem desligados, liga todos."), 100, 200, 340, 34, J::Justification::topLeft, 2); if (a().tipo == Atalho::tom) g.drawFittedText (situacao(), 100, 198, 346, 66, J::Justification::topLeft, 4); }
    J::String situacao() { auto v = m.afinadores (a()); if (v.empty()) return U ("Nenhum afinador na mesa ainda. Coloque o plugin no canal e ele aparece aqui."); auto& x = plug (v[0])->afina(); J::String s = J::String ((int) v.size()) + (v.size() == 1 ? " afinador" : " afinadores") + ".  " + plug (v[0])->desc.name + " agora: " + x.texto() + "."; if (a().valor < 100 && ! x.pode (a().valor)) s << U ("\nNão achei este tom na lista do plugin. Ponha o tom nele com a mão e escolha \"Gravar como está no afinador agora\"."); return s; }
    void resized() override { auto l = [&] (int i) { return J::Rectangle<int> (100, 16 + i * 46, getWidth() - 114, 34); }; nome.setBounds (l (0)); tipo.setBounds (l (1)); alvo.setBounds (l (2)); valor.setBounds (l (2)); if (a().tipo == Atalho::tom) { auto q = l (2); valor.setBounds (q.removeFromLeft (180)); q.removeFromLeft (6); alvo.setBounds (q); } auto t = l (3); semTecla.setBounds (t.removeFromRight (100)); t.removeFromRight (6); tecla.setBounds (t); if (true) { tecla.setBounds (tecla.getBounds()); } auto b = getLocalBounds().reduced (14).removeFromBottom (34); limpar.setBounds (b.removeFromRight (130)); corB.setBounds (b.removeFromLeft (100)); b.reduce (6, 0); bMi.setBounds (b); }
};

struct BarraLado : J::Component, J::SettableTooltipClient       // navegacao e atalhos
{
    Mesa& m; std::function<void (int)> ir, usar, editar; int sel = 0, sobre = -1; bool ponto = false; J::uint32 estado = 0; double bpm = 0; J::uint32 tFlash = 0; int flash = -1;
    BarraLado (Mesa& x) : m (x) {}
    J::Rectangle<int> nav (int i) const { return { 0, i * 46, getWidth(), 42 }; }
    J::Rectangle<int> tec (int i) const { const int y0 = 5 * 46 + 24, h = std::max (30, (getHeight() - y0) / 8), w = (getWidth() - 4) / 2; return { i % 2 * (w + 4), y0 + i / 2 * h, w, h - 4 }; }
    int achar (J::Point<int> p) const { for (int i = 0; i < 5; ++i) if (nav (i).contains (p)) return i; for (int i = 0; i < 16; ++i) if (tec (i).contains (p)) return 100 + i; return -1; }
    void medir() { J::uint32 e = 0; for (int i = 0; i < 16; ++i) if (m.aceso (m.atalhos[(size_t) i])) e |= 1u << i; const auto t = J::Time::getMillisecondCounter(); if (flash >= 0 && t - tFlash > 140) { flash = -1; repaint(); } if (e != estado || bpm != m.relogio.bpm) { estado = e; bpm = m.relogio.bpm; repaint(); } }
    void piscar (int i) { flash = i; tFlash = J::Time::getMillisecondCounter(); repaint(); }
    static void icone (J::Graphics& g, int i, J::Rectangle<float> q)
    {
        J::Path p; const float x = q.getX(), y = q.getY(), w = q.getWidth(), h = q.getHeight(); auto L = [&] (float a, float b, float c, float d) { p.startNewSubPath (x + a * w, y + b * h); p.lineTo (x + c * w, y + d * h); };
        if (i == 0) { for (int k = 0; k < 3; ++k) { const float a = .15f + .35f * (float) k, b = k == 1 ? .65f : k == 0 ? .3f : .42f; L (a, 0, a, 1); g.fillRoundedRectangle (x + a * w - 3.5f, y + b * h - 2.5f, 7, 5, 1.5f); } }
        if (i == 1) { p.addRoundedRectangle (x + .22f * w, y, .56f * w, h, 3); L (.36f, .25f, .64f, .25f); L (.36f, .45f, .64f, .45f); g.fillEllipse (x + .5f * w - 2.5f, y + .68f * h, 5, 5); }
        if (i == 2) { p.addRoundedRectangle (x, y + .3f * h, .75f * w, .7f * h, 2.5f); L (.2f, .12f, .92f, .12f); L (.96f, .16f, .96f, .75f); }
        if (i == 3) { p.addEllipse (x, y, .3f * w, .3f * h); p.addEllipse (x + .7f * w, y + .7f * h, .3f * w, .3f * h); p.startNewSubPath (x + .3f * w, y + .15f * h); p.cubicTo (x + .9f * w, y + .15f * h, x + .1f * w, y + .85f * h, x + .7f * w, y + .85f * h); }
        if (i == 4) { L (0, .2f, 1, .2f); L (0, .55f, 1, .55f); L (0, .9f, 1, .9f); g.fillEllipse (x + .6f * w, y + .2f * h - 3, 6, 6); g.fillEllipse (x + .15f * w, y + .55f * h - 3, 6, 6); g.fillEllipse (x + .5f * w, y + .9f * h - 3, 6, 6); }
        g.strokePath (p, J::PathStrokeType (1.7f, J::PathStrokeType::curved, J::PathStrokeType::rounded));
    }
    void paint (J::Graphics& g) override
    {
        const char* n[] { "Mesa", "Canal", "Cenas", "Rotas", "Ajustes" };
        for (int i = 0; i < 5; ++i)
        {
            auto r = nav (i).toFloat().reduced (.5f); const auto c = i == sel ? Cor::destaque.darker (Cor::escuro ? .55f : .1f) : sobre == i ? Cor::cartao.brighter (.12f) : Cor::cartao; g.setGradientFill (J::ColourGradient::vertical (c.brighter (.07f), r.getY(), c.darker (.15f), r.getBottom())); g.fillRoundedRectangle (r, 6); g.setColour (i == sel ? Cor::destaque : Cor::escuro ? J::Colours::black.withAlpha (.6f) : Cor::linha); g.drawRoundedRectangle (r, 6, i == sel ? 1.4f : 1.f);
            g.setColour (i == sel ? J::Colours::white : Cor::texto); icone (g, i, r.withTrimmedLeft (13).withWidth (18).withSizeKeepingCentre (18, 18)); g.setFont (J::FontOptions (14.f, i == sel ? J::Font::bold : J::Font::plain)); g.drawText (n[i], r.withTrimmedLeft (43), J::Justification::centredLeft); if (i == 4 && ponto) { g.setColour (J::Colour (0xff5ff0b8)); g.fillEllipse (r.getRight() - 14, r.getY() + 7, 7, 7); }
        }
        g.setColour (Cor::fraco); g.setFont (J::FontOptions (10.5f)); g.drawText ("ATALHOS", 2, 5 * 46 + 3, getWidth(), 18, J::Justification::centredLeft);
        for (int i = 0; i < 16; ++i)
        {
            auto& a = m.atalhos[(size_t) i]; auto r = tec (i).toFloat().reduced (.5f); const bool uso = a.tipo != Atalho::nada, on = (estado >> i & 1u) || flash == i; const auto base = a.temCor ? a.cor : a.tipo == Atalho::mutar ? Cor::verm : Cor::destaque;
            if (! uso) { g.setColour (Cor::escuro ? J::Colours::black.withAlpha (sobre == 100 + i ? .45f : .28f) : Cor::medidor); g.fillRoundedRectangle (r, 5); g.setColour (sobre == 100 + i ? Cor::texto : Cor::risco); g.setFont (J::FontOptions (12.f)); g.drawText (sobre == 100 + i ? "+" : J::String (i + 1), r, J::Justification::centred); continue; }
            const auto c = on ? base.darker (.1f) : Cor::cartao.interpolatedWith (base, a.temCor ? .22f : .06f); if (on) { g.setColour (base.withAlpha (.3f)); g.fillRoundedRectangle (r.expanded (1.5f), 6); } g.setGradientFill (J::ColourGradient::vertical (c.brighter (.12f), r.getY(), c.darker (.18f), r.getBottom())); g.fillRoundedRectangle (r, 5); g.setColour (on ? base.brighter (.4f) : J::Colours::black.withAlpha (Cor::escuro ? .55f : .15f)); g.drawRoundedRectangle (r, 5, 1);
            g.setColour (on ? J::Colours::white : Cor::texto); g.setFont (J::FontOptions (12.f, J::Font::bold)); g.drawFittedText (nome (a, i), r.toNearestInt().reduced (3, 2).withTrimmedBottom (a.tecla.vale() ? 11 : 0), J::Justification::centred, 2, .7f); if (a.tecla.vale()) { g.setColour (on ? J::Colours::white.withAlpha (.8f) : Cor::fraco); g.setFont (J::FontOptions (9.5f)); g.drawText (a.tecla.nome, r.reduced (3, 2).removeFromBottom (11), J::Justification::centred, true); }
        }
    }
    J::String nome (const Atalho& a, int i) const
    {
        if (a.tipo == Atalho::tap) return (a.nome.isEmpty() ? J::String ("TAP") : a.nome) + "\n" + J::String (m.relogio.bpm.load(), 1); if (a.nome.isNotEmpty()) return a.nome; if (a.tipo == Atalho::tom) return a.valor == 100 ? a.txt : tom::nome (a.valor, true); if (a.tipo == Atalho::proxima) return U ("Próx. cena"); if (a.tipo == Atalho::momento) return m.rotAtual + 1 < (int) m.roteiro.size() ? U ("Próx: ") + m.nomeDoMomento (m.rotAtual + 1) : U ("Roteiro"); if (a.tipo == Atalho::anterior) return "Cena ant."; if (a.tipo == Atalho::cena && a.valor < (int) m.cenas.size()) return m.cenas[(size_t) a.valor].nome;
        return "Atalho " + J::String (i + 1);
    }
    void mouseMove (const J::MouseEvent& e) override { const int s = achar (e.getPosition()); if (s != sobre) { sobre = s; setTooltip (s >= 100 ? U ("Clique usa. Botão direito edita.") : J::String()); repaint(); } }
    void mouseExit (const J::MouseEvent&) override { sobre = -1; repaint(); }
    void mouseUp (const J::MouseEvent& e) override { const int s = achar (e.getPosition()); if (s < 0 || s != achar (e.getMouseDownPosition())) return; if (s < 100) { ir (s); return; } if (e.mods.isPopupMenu() || e.getLengthOfMousePress() > 600 || m.atalhos[(size_t) (s - 100)].tipo == Atalho::nada) editar (s - 100); else usar (s - 100); }
};

struct PainelCenas : J::Component, J::ListBoxModel
{
    Mesa& m; std::function<void (int)> carregar; std::function<void (J::String)> avisar; std::function<void()> refez; J::ListBox lista { {}, this }; J::TextButton nova { "Gravar cena nova" }, volta { U ("Desfazer última cena") }, abre { "Abrir arquivo..." }, salva { "Salvar todas..." }; std::unique_ptr<J::FileChooser> sel; J::ToggleButton ajustes { U ("Incluir os ajustes dos plugins") };
    PainelCenas (Mesa& x, std::function<void (int)> c, std::function<void (J::String)> a, std::function<void()> r) : m (x), carregar (std::move (c)), avisar (std::move (a)), refez (std::move (r))
    {
        for (J::Component* c2 : { (J::Component*) &lista, (J::Component*) &nova, (J::Component*) &volta, (J::Component*) &ajustes, (J::Component*) &abre, (J::Component*) &salva }) addAndMakeVisible (c2); lista.setRowHeight (54); nova.setColour (J::TextButton::buttonColourId, Cor::destaque); nova.setColour (J::TextButton::textColourOffId, J::Colours::white);
        abre.onClick = [this] { importar(); }; salva.onClick = [this] { if (m.cenas.empty()) avisar (U ("Nenhuma cena para salvar.")); else exportar (-1); };
        J::Component::SafePointer<PainelCenas> s (this); nova.onClick = [s] { pedirTexto ("Nome da cena", "Cena " + J::String (s->m.cenas.size() + 1), [s] (J::String n) { if (s && n.isNotEmpty()) { s->m.gravarCena (-1, n); s->lista.updateContent(); s->lista.repaint(); s->avisar (U ("Cena gravada: ") + n); } }); };
        volta.onClick = [this] { if (m.desfazerCena()) { refez(); avisar (U ("Voltei para como estava antes da cena.")); } else avisar (U ("Nenhuma cena para desfazer.")); }; ajustes.setToggleState (m.cenaComPlugins, J::dontSendNotification); ajustes.onClick = [this] { m.cenaComPlugins = ajustes.getToggleState(); m.sujo = true; };
    }
    void exportar (int k)
    {
        const auto n = J::File::createLegalFileName (k < 0 ? J::String ("Cenas Rack Live") : m.cenas[(size_t) k].nome); sel = std::make_unique<J::FileChooser> (k < 0 ? "Salvar todas as cenas" : "Salvar cena", J::File::getSpecialLocation (J::File::userDocumentsDirectory).getChildFile (n + ".mesacena"), "*.mesacena"); J::Component::SafePointer<PainelCenas> s (this);
        sel->launchAsync (J::FileBrowserComponent::saveMode | J::FileBrowserComponent::canSelectFiles | J::FileBrowserComponent::warnAboutOverwriting, [s, k] (const J::FileChooser& c) { auto f = c.getResult(); if (! s || f == J::File()) return; f = f.withFileExtension ("mesacena"); s->avisar (s->m.exportarCenas (f, k) ? "Salvo em " + f.getFileName() : U ("NÃO consegui salvar o arquivo.")); });
    }
    void importar()
    {
        sel = std::make_unique<J::FileChooser> ("Abrir cenas do computador", J::File::getSpecialLocation (J::File::userDocumentsDirectory), "*.mesacena;*.racklive;*.mesapa"); J::Component::SafePointer<PainelCenas> s (this);
        sel->launchAsync (J::FileBrowserComponent::openMode | J::FileBrowserComponent::canSelectFiles, [s] (const J::FileChooser& c) { auto f = c.getResult(); if (! s || f == J::File()) return; const int n = s->m.importarCenas (f); s->lista.updateContent(); s->lista.repaint(); s->repaint(); s->avisar (n < 0 ? U ("Esse arquivo não é de cenas do Rack Live.") : n == 0 ? U ("Esse arquivo não tem nenhuma cena.") : J::String (n) + (n == 1 ? U (" cena entrou na lista. O som não mudou: clique em Carregar para usar.") : U (" cenas entraram na lista. O som não mudou: clique em Carregar para usar."))); });
    }
    int getNumRows() override { return (int) m.cenas.size(); }
    void paintListBoxItem (int i, J::Graphics& g, int w, int h, bool) override
    {
        if (i >= (int) m.cenas.size()) return; J::Rectangle<float> r (2, 3, (float) w - 4, (float) h - 6); const bool on = i == m.cenaAtual; const auto c = on ? Cor::cartao.interpolatedWith (Cor::destaque, .4f) : Cor::cartao; g.setGradientFill (J::ColourGradient::vertical (c.brighter (.06f), r.getY(), c.darker (.14f), r.getBottom())); g.fillRoundedRectangle (r, 6); if (on) { g.setColour (Cor::destaque); g.drawRoundedRectangle (r, 6, 1.5f); }
        g.setColour (Cor::fraco); g.setFont (J::FontOptions (20.f, J::Font::bold)); g.drawText (J::String (i + 1), 14, 0, 40, h, J::Justification::centredLeft); g.setColour (Cor::texto); g.setFont (J::FontOptions (17.f, J::Font::bold)); g.drawText (m.cenas[(size_t) i].nome, 60, 0, w - 330, h, J::Justification::centredLeft, true); if (const int e2 = m.cenas[(size_t) i].escopo; e2 != Escopo::padrao) { J::StringArray q; if ((e2 & 63) != 63) { const std::pair<int, const char*> op[] { { 1, "faders" }, { 2, "mutes" }, { 4, "pan" }, { 8, "rotas" }, { 16, "DCA" }, { 32, "plugins" } }; for (auto [k, n] : op) if (e2 & k) q.add (n); } else q.add ("tudo"); if (e2 & Escopo::saidas) q.add ("P.A. e matrizes"); if (e2 & Escopo::dcas) q.add ("faders dos DCAs"); g.setColour (Cor::fraco); g.setFont (J::FontOptions (11.f)); g.drawText ("Muda: " + q.joinIntoString (", "), 60, h - 19, w - 330, 14, J::Justification::centredLeft, true); }
        auto b = [&] (int x, int l, const J::String& t, J::Colour k) { J::Rectangle<float> q ((float) (w - x), 12, (float) l, (float) h - 24); g.setGradientFill (J::ColourGradient::vertical (k.brighter (.1f), q.getY(), k.darker (.18f), q.getBottom())); g.fillRoundedRectangle (q, 4); g.setColour (k == Cor::campo ? Cor::texto : J::Colours::white); g.setFont (J::FontOptions (13.f)); g.drawText (t, q, J::Justification::centred); }; b (260, 110, on ? "Carregar de novo" : "Carregar", Cor::destaque.darker (.25f)); b (144, 84, "Regravar", Cor::campo); b (54, 40, U ("⋯"), Cor::campo);
    }
    void listBoxItemClicked (int i, const J::MouseEvent& e) override
    {
        if (i >= (int) m.cenas.size()) return; const int x = lista.getVisibleRowWidth() - e.x; J::Component::SafePointer<PainelCenas> s (this);
        if (x <= 260 && x > 150) { carregar (i); lista.repaint(); return; }
        if (x <= 144 && x > 60) { J::PopupMenu p; p.addItem (U ("Confirmar: gravar a mesa atual por cima de \"") + m.cenas[(size_t) i].nome + "\"", [s, i] { if (s) { s->m.gravarCena (i, {}); s->lista.repaint(); s->avisar ("Cena regravada."); } }); p.showMenuAsync (J::PopupMenu::Options()); return; }
        if (x <= 54 || e.mods.isPopupMenu())
        {
            J::PopupMenu p, ap; p.addItem (U ("Renomear…"), [s, i] { if (s) pedirTexto ("Nome da cena", s->m.cenas[(size_t) i].nome, [s, i] (J::String n) { if (s && n.isNotEmpty() && i < (int) s->m.cenas.size()) { s->m.cenas[(size_t) i].nome = n; s->m.salvarCenas(); s->lista.repaint(); } }); });
            { J::PopupMenu es; const std::pair<int, const char*> op[] { { Escopo::fader, "Faders" }, { Escopo::mudo, "Mutes" }, { Escopo::pan, "Pan e fase" }, { Escopo::rotas, "Saídas e envios" }, { Escopo::dca, "Quem está em cada DCA" }, { Escopo::plugins, "Plugins e básico do canal" }, { Escopo::saidas, "Incluir P.A. e matrizes" }, { Escopo::dcas, "Incluir faders e mutes dos DCAs" } }; const int at = m.cenas[(size_t) i].escopo;
              for (auto [b, n] : op) { if (b == Escopo::saidas) es.addSeparator(); es.addItem (U (n), true, (at & b) != 0, [s, i, b = b] { if (s && i < (int) s->m.cenas.size()) { s->m.cenas[(size_t) i].escopo ^= b; s->m.salvarCenas(); s->lista.repaint(); } }); } es.addSeparator(); es.addItem ("Usar igual em todas as cenas", [s, i] { if (s) { const int v = s->m.cenas[(size_t) i].escopo; for (auto& c2 : s->m.cenas) c2.escopo = v; s->m.salvarCenas(); s->lista.repaint(); s->avisar ("Todas as cenas mudam as mesmas coisas agora."); } }); p.addSubMenu ("O que esta cena muda", es); }
            p.addItem (U ("Salvar esta cena no computador…"), [s, i] { if (s) s->exportar (i); });
            for (int d : { -1, 1 }) if (i + d >= 0 && i + d < (int) m.cenas.size()) p.addItem (d < 0 ? "Subir" : "Descer", [s, i, d] { if (! s) return; std::swap (s->m.cenas[(size_t) i], s->m.cenas[(size_t) (i + d)]); auto& c = s->m.cenaAtual; if (c == i) c = i + d; else if (c == i + d) c = i; for (auto& a : s->m.atalhos) if (a.tipo == Atalho::cena) { if (a.valor == i) a.valor = i + d; else if (a.valor == i + d) a.valor = i; } s->m.salvarCenas(); s->lista.repaint(); });
            ap.addItem ("Confirmar", [s, i] { if (! s) return; s->m.cenas.erase (s->m.cenas.begin() + i); auto& c = s->m.cenaAtual; if (c == i) c = -1; else if (c > i) --c; for (auto& a : s->m.atalhos) if (a.tipo == Atalho::cena) { if (a.valor == i) { a.tipo = Atalho::nada; } else if (a.valor > i) --a.valor; } s->m.salvarCenas(); s->lista.updateContent(); s->lista.repaint(); }); p.addSeparator(); p.addSubMenu ("Excluir", ap); p.showMenuAsync (J::PopupMenu::Options());
        }
    }
    void paint (J::Graphics& g) override { g.setColour (Cor::texto); g.setFont (J::FontOptions (20.f, J::Font::bold)); g.drawText ("Cenas", 0, 0, 200, 36, J::Justification::centredLeft); g.setColour (Cor::fraco); g.setFont (J::FontOptions (12.5f)); g.drawFittedText (U ("A cena guarda fader, mute, pan, saída, envios, DCA e plugins ligados. Não mexe no P.A., nas matrizes nem nos faders dos DCAs, a não ser que você inclua (⋯ > O que esta cena muda). Faixa SAFE e plugin protegido ficam de fora."), getLocalBounds().removeFromBottom (36), J::Justification::centredLeft, 2); if (m.cenas.empty()) { g.setFont (J::FontOptions (15.f)); g.drawText (U ("Nenhuma cena ainda. Deixe a mesa pronta e clique em Gravar cena nova."), getLocalBounds(), J::Justification::centred); } }
    void resized() override { auto r = getLocalBounds(); auto t = r.removeFromTop (36).reduced (0, 2); nova.setBounds (t.removeFromRight (160)); t.removeFromRight (6); volta.setBounds (t.removeFromRight (170)); t.removeFromRight (6); salva.setBounds (t.removeFromRight (118)); t.removeFromRight (6); abre.setBounds (t.removeFromRight (118)); t.removeFromRight (10); ajustes.setBounds (t.removeFromRight (230)); r.removeFromTop (10); r.removeFromBottom (42); lista.setBounds (r); }
};

struct PainelRotas : J::Component                    // tudo o que entra, sai e e enviado, uma faixa por linha: a mesa inteira, rolando
{
    static constexpr int kL = 44; struct Rola : J::Viewport { std::function<void (int)> foi; void visibleAreaChanged (const J::Rectangle<int>& r) override { if (foi) foi (r.getY()); } };
    J::Component c; Rola vp; std::vector<std::unique_ptr<FaixaUI>> ls; int foco, y0; bool posto = false; std::function<void (int)> rolou;
    // alvo: faixa que deve aparecer no alto (-1 = continuar em y, onde a pessoa deixou)
    PainelRotas (Mesa& m, const std::vector<FaixaPtr>& fs, Tela& t, int alvo, int y, std::function<void (int)> f) : foco (alvo), y0 (y), rolou (std::move (f)) { addAndMakeVisible (vp); vp.setViewedComponent (&c, false); vp.setScrollBarsShown (true, false); vp.setScrollBarThickness (12); vp.setSingleStepSizes (16, kL); vp.foi = [this] (int q) { if (posto && rolou) rolou (q); }; for (auto& x : fs) if (x->tipo != Tipo::dca) { ls.push_back (std::make_unique<FaixaUI> (m, x, t)); ls.back()->porEmLinha(); c.addAndMakeVisible (*ls.back()); } }
    void textos() { for (auto& l : ls) l->textos(); }
    void medir() { const int a = vp.getViewPositionY() - kL, b = a + vp.getHeight() + 2 * kL; for (auto& l : ls) if (l->getY() >= a && l->getY() <= b) l->medir(); }
    void paint (J::Graphics& g) override { g.setColour (Cor::fraco); g.setFont (J::FontOptions (12.f)); const auto col = FaixaUI::colunas (vp.getMaximumVisibleWidth()); const char* n[] { "Faixa", "Entrada", "Sai para", "Envios (clique para criar, arraste para o nível)", "DCA" }; for (int i = 0; i < 5; ++i) g.drawText (U (n[i]), col[(size_t) i].withY (0).withHeight (26), J::Justification::centredLeft); }
    void resized() override
    {
        vp.setBounds (getLocalBounds().withTrimmedTop (28)); c.setSize (std::max (1, vp.getWidth() - vp.getScrollBarThickness()), std::max (1, (int) ls.size() * kL)); for (int i = 0; i < (int) ls.size(); ++i) ls[(size_t) i]->setBounds (0, i * kL, c.getWidth(), kL - 4);
        if (! posto && vp.getHeight() > 0) { int y = y0; for (int i = 0; i < (int) ls.size(); ++i) if (ls[(size_t) i]->f->id == foco) y = i * kL; vp.setViewPosition (0, y); posto = true; if (rolou) rolou (vp.getViewPositionY()); }
    }
};

struct MudosDca : J::Component, J::SettableTooltipClient       // mute dos 10 DCAs, sempre a mao no alto da tela
{
    Mesa& m; std::function<void()> mudou, verDcas; int sobre = -1; J::String ant; MudosDca (Mesa& x) : m (x) {}
    J::Rectangle<int> tec (int i) const { const int w = getWidth() / kDcas; return { i * w, 13, w - 3, getHeight() - 13 }; }
    void medir() { J::String k; for (int i = 0; i < kDcas; ++i) { auto& d = *m.motor.dca[(size_t) i]; k << (d.mudo ? "1" : "0") << (d.oculta ? "x" : "") << d.nome.c_str() << m.cor (d.id).toString(); } if (k != ant) { ant = k; repaint(); } }
    void paint (J::Graphics& g) override
    {
        g.setColour (Cor::fraco); g.setFont (J::FontOptions (9.f)); g.drawText ("MUTE DOS DCAS", 0, 0, getWidth(), 12, J::Justification::centredLeft);
        for (int i = 0; i < kDcas; ++i)
        {
            auto& d = *m.motor.dca[(size_t) i]; auto r = tec (i).toFloat().reduced (.5f); const bool on = d.mudo && ! d.oculta, cor = m.cores.count (d.id) > 0; if (d.oculta) { g.setColour (Cor::escuro ? J::Colours::black.withAlpha (.25f) : Cor::medidor); g.fillRoundedRectangle (r, 4); continue; }
            auto c = on ? J::Colour (0xffe5453c) : sobre == i ? Cor::campo.brighter (.12f) : Cor::campo; if (on) { g.setColour (c.withAlpha (.3f)); g.fillRoundedRectangle (r.expanded (1.5f), 5); } g.setGradientFill (J::ColourGradient::vertical (c.brighter (.12f), r.getY(), c.darker (.2f), r.getBottom())); g.fillRoundedRectangle (r, 4); g.setColour (J::Colours::black.withAlpha (Cor::escuro ? .55f : .15f)); g.drawRoundedRectangle (r, 4, 1);
            if (cor) { g.setColour (m.cor (d.id)); g.fillRoundedRectangle (r.getX() + 4, r.getBottom() - 4, r.getWidth() - 8, 2.5f, 1.2f); }
            g.setColour (on ? J::Colours::white : Cor::texto); const bool nome = ! d.nome.empty(); g.setFont (J::FontOptions (14.f, J::Font::bold)); g.drawText (J::String (i + 1), nome ? r.withTrimmedBottom (13) : r.withTrimmedBottom (cor ? 3 : 0), J::Justification::centred); if (nome) { g.setFont (J::FontOptions (8.5f)); g.drawFittedText (U (d.nome.c_str()), r.toNearestInt().removeFromBottom (15).withTrimmedBottom (4).reduced (1, 0), J::Justification::centred, 1, .6f); }
        }
    }
    int achar (J::Point<int> p) const { for (int i = 0; i < kDcas; ++i) if (tec (i).contains (p)) return i; return -1; }
    void apertar (int i) { auto& d = *m.motor.dca[(size_t) i]; if (d.oculta) return; d.mudo = ! d.mudo; m.sujo = true; if (mudou) mudou(); repaint(); }
    void mouseMove (const J::MouseEvent& e) override { const int s = achar (e.getPosition()); if (s != sobre) { sobre = s; setTooltip (s < 0 ? J::String() : U (rotulo (*m.motor.dca[(size_t) s]).c_str())); repaint(); } }
    void mouseExit (const J::MouseEvent&) override { sobre = -1; repaint(); }
    void mouseUp (const J::MouseEvent& e) override { const int i = achar (e.getPosition()); if (i < 0 || i != achar (e.getMouseDownPosition())) return; if (e.mods.isPopupMenu() || e.getLengthOfMousePress() > 600) { if (verDcas) verDcas(); } else apertar (i); }
};

struct PainelFalhas : J::Component, J::Timer
{
    Mesa& m; J::TextButton zera { "Zerar contagem" }, copia { U ("Copiar relatório") }; PainelFalhas (Mesa& x) : m (x) { addAndMakeVisible (copia); copia.onClick = [this] { J::SystemClipboard::copyTextToClipboard (m.relatorio()); copia.setButtonText ("Copiado!"); }; addAndMakeVisible (zera); zera.onClick = [this] { m.zerarFalhas(); repaint(); }; setSize (560, 480); startTimer (500); }
    void timerCallback() override { repaint(); }
    static J::String dica (int minuto, int total, int estouros, float pior, int buffer)
    {
        if (minuto == 0) return total ? U ("Agora está limpo. As falhas anteriores já passaram: costumam acontecer ao abrir plugins, trocar o buffer ou carregar a sessão.") : U ("Nenhuma falha. Está tudo certo.");
        if (estouros > 0 || pior > .95f) return U ("A mesa não está terminando a conta a tempo. ") + (buffer < 256 ? U ("Suba o buffer para ") + J::String (std::max (64, buffer * 2)) + U (" em Ajustes > Placa de som") : U ("Deixe inativo algum plugin pesado")) + U (" e zere a contagem para comparar.");
        return U ("O processamento está em dia, então a falha vem da placa ou da conexão. Use a mesma interface na entrada e na saída, confira a taxa (48 kHz nos dois lados) e, no Dante, a latência do Virtual Soundcard.");
    }
    void paint (J::Graphics& g) override
    {
        g.fillAll (Cor::fundo); auto r = getLocalBounds().reduced (16); const int mi = m.falhasNoMinuto(), to = m.falhasTotal(), es = m.estouros - m.fal.baseEst; auto* d = m.placa.getCurrentAudioDevice(); const int b = d ? d->getCurrentBufferSizeSamples() : 0; const float pior = m.piorBloco;
        g.setColour (Cor::texto); g.setFont (J::FontOptions (21.f, J::Font::bold)); g.drawText (mi == 0 ? U ("Sem falhas no último minuto") : J::String (mi) + (mi == 1 ? U (" falha no último minuto") : U (" falhas no último minuto")), r.removeFromTop (30), J::Justification::centredLeft); r.removeFromTop (6);
        g.setFont (J::FontOptions (14.f)); auto l = [&] (const J::String& a, const J::String& v) { auto q = r.removeFromTop (25); g.setColour (Cor::fraco); g.drawText (a, q.removeFromLeft (270), J::Justification::centredLeft); g.setColour (Cor::texto); g.drawText (v, q, J::Justification::centredLeft); };
        l (U ("Total desde que abriu ou zerou"), J::String (to)); l (U ("Última falha"), m.fal.teve ? m.fal.ultima.formatted ("%H:%M:%S") : U ("—")); l (U ("Vezes que a mesa passou do tempo"), J::String (es)); l (U ("Bloco mais demorado"), J::String (J::roundToInt (pior * 100)) + U ("% do tempo disponível")); l ("Buffer", b ? J::String (b) : U ("—"));
        l (U ("Vezes que o Mac chamou tarde"), J::String (m.atrasos.load())); l (U ("Núcleos em uso"), J::String (m.motor.dividindo() ? m.motor.ajudantes + 1 : 1)); { std::pair<int, int> top { 0, 0 }; for (auto& c : m.culpados) if (c.second > top.second) top = c; l (U ("Plugin que mais pesou nas falhas"), top.second ? m.nomeDoPlugin (top.first) + " (" + J::String (top.second) + "x)" : U ("—")); }
        r.removeFromTop (8); g.setColour (Cor::texto); g.drawFittedText (dica (mi, to, es, pior, b), r.removeFromTop (72), J::Justification::topLeft, 4);
        g.setColour (Cor::fraco); g.setFont (J::FontOptions (12.5f)); g.drawFittedText (U ("Cada falha é um pedacinho de som que não chegou a tempo. Pode dar um estalo."), r.withTrimmedBottom (40), J::Justification::bottomLeft, 2);
    }
    void resized() override { auto b = getLocalBounds().reduced (16).removeFromBottom (32); zera.setBounds (b.removeFromRight (150)); b.removeFromRight (8); copia.setBounds (b.removeFromRight (150)); }
};

inline J::String horaDe (double s) { const int t = (int) std::max (0.0, s); return J::String (t / 3600) + ":" + J::String (t / 60 % 60).paddedLeft ('0', 2) + ":" + J::String (t % 60).paddedLeft ('0', 2); }
inline double lerHora (const J::String& s)            // 1:23:45, 83:20 (min:seg) ou 83 (minutos); -1 = nao entendi
{
    auto t = s.trim().replaceCharacters ("hm.,", "::::"); if (t.isEmpty() || ! t.containsOnly ("0123456789:")) return -1; auto v = J::StringArray::fromTokens (t, ":", ""); if (v.size() > 3) return -1; if (v.size() == 1) return v[0].getIntValue() * 60.0; double x = 0; for (auto& q : v) x = x * 60 + q.getIntValue(); return x;
}

// Desenho do volume da gravacao, de leve: le so amostras espalhadas. Usa o P.A. gravado; sem ele, algumas pistas.
struct Visao : J::Thread
{
    enum { N = 800 }; J::File f; std::array<std::atomic<float>, N> v {}; std::atomic<int> feito { 0 }; Visao() : Thread ("visao da gravacao") {} ~Visao() override { stopThread (20000); }
    void ler (const J::File& x) { if (x == f && (feito == N || isThreadRunning())) return; stopThread (20000); f = x; for (auto& q : v) q = 0; feito = 0; if (f != J::File()) startThread (Priority::low); }
    void run() override
    {
        J::WavAudioFormat w; std::vector<std::unique_ptr<J::AudioFormatReader>> r; auto fs = f.findChildFiles (J::File::findFiles, false, "PA *.wav"); if (fs.isEmpty()) { auto es = f.findChildFiles (J::File::findFiles, false, "E*.wav"); const int passo = std::max (1, es.size() / 10); for (int i = 0; i < es.size() && fs.size() < 10; i += passo) fs.add (es[i]); }
        J::int64 tot = 0; for (auto& x : fs) if (auto* q = w.createReaderFor (x.createInputStream().release(), true)) { r.emplace_back (q); tot = std::max (tot, q->lengthInSamples); } J::AudioBuffer<float> b (2, 1024);
        for (int i = 0; i < N && tot > 0; ++i) { double en = 0; int n = 0; for (auto& q : r) for (int k = 0; k < 6; ++k) { if (threadShouldExit()) return; const auto p = (J::int64) (((double) i + k / 6.0) / N * (double) tot); if (p >= q->lengthInSamples) continue; b.clear(); q->read (&b, 0, 1024, p, true, false); const double x = b.getRMSLevel (0, 0, 1024); en += x * x; ++n; } v[(size_t) i] = n ? (float) std::sqrt (en / n) : 0.f; feito = i + 1; }
        feito = N;
    }
};
struct LinhaTempo : J::Component
{
    Mesa& m; Visao vis; double alvo = -1, ini = -1, fim = -1; std::function<void (double)> ir; LinhaTempo (Mesa& x) : m (x) { setMouseCursor (J::MouseCursor::PointingHandCursor); }
    float xDe (double s) const { return m.gravDur > 0 ? (float) (s / m.gravDur * getWidth()) : 0.f; } double sDe (int x) const { return J::jlimit (0.0, m.gravDur, (double) x / std::max (1, getWidth()) * m.gravDur); }
    void mouseDown (const J::MouseEvent& e) override { alvo = sDe (e.x); repaint(); } void mouseDrag (const J::MouseEvent& e) override { alvo = sDe (e.x); repaint(); } void mouseUp (const J::MouseEvent&) override { const double s = alvo; alvo = -1; if (ir && s >= 0) ir (s); repaint(); }      // so pula ao soltar
    void paint (J::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat(); g.setColour (J::Colour (0xff0b0e12)); g.fillRoundedRectangle (r, 5); const float base = r.getBottom() - 18, alt = base - 20; if (m.gravDur <= 0) return; { J::Graphics::ScopedSaveState st (g); J::Path cl; cl.addRoundedRectangle (r, 5); g.reduceClipRegion (cl);
        const float w = r.getWidth() / Visao::N; for (int i = 0; i < vis.feito; ++i) { const float h = J::jlimit (0.f, 1.f, ((float) emDb (vis.v[(size_t) i]) + 50) / 44) * alt; const double s = (i + .5) / Visao::N * m.gravDur; g.setColour (m.tFim > m.tIni && (s < m.tIni || s > m.tFim) ? Cor::fraco.withAlpha (.35f) : Cor::destaque.withAlpha (.8f)); g.fillRect ((float) i * w, base - h, w + .5f, std::max (1.f, h)); }
        for (size_t k = 0; k < m.trechos.size(); ++k) { auto& t = m.trechos[k]; const float a = xDe (t.a), l = std::max (3.f, xDe (t.b) - a); const J::Colour c (paleta()[k % 10].cor); g.setColour (c); g.fillRoundedRectangle (a, 2, l, 15, 3); g.setColour (c.withAlpha (.13f)); g.fillRect (a, 17.f, l, base - 17); if (l > 26) { g.setColour (J::Colours::white); g.setFont (J::FontOptions (11.f, J::Font::bold)); g.drawText (t.nome, J::Rectangle<float> (a + 4, 2, l - 6, 15), J::Justification::centredLeft, true); } }
        if (ini >= 0 || fim >= 0) { const float a = xDe (ini >= 0 ? ini : fim), z = xDe (fim >= 0 ? fim : ini); g.setColour (Cor::ambar.withAlpha (.22f)); g.fillRect (std::min (a, z), 0.f, std::max (1.5f, std::abs (z - a)), base); g.setColour (Cor::ambar); if (ini >= 0) g.fillRect (xDe (ini), 0.f, 1.5f, base); if (fim >= 0) g.fillRect (xDe (fim), 0.f, 1.5f, base); }
        const double passos[] { 10, 30, 60, 300, 600, 1200, 1800, 3600 }; double ps = 7200; for (double q : passos) if (m.gravDur / q <= 10) { ps = q; break; } g.setFont (J::FontOptions (11.f)); for (double s = 0; s < m.gravDur; s += ps) { const float x = xDe (s); g.setColour (Cor::fraco.withAlpha (.5f)); g.fillRect (x, base, 1.f, 5.f); if (x < r.getWidth() - 44) { g.setColour (Cor::fraco); g.drawText (horaDe (s), J::Rectangle<float> (x + 4, base + 2, 60, 15), J::Justification::centredLeft, false); } } }
        const double s = alvo >= 0 ? alvo : m.posicaoGrav(); const float x = J::jlimit (1.f, r.getWidth() - 2, xDe (s)); g.setColour (J::Colours::white); g.fillRect (x - 1, 0.f, 2.f, base + 2);
        if (alvo >= 0) { g.setFont (J::FontOptions (13.f, J::Font::bold)); auto q = J::Rectangle<float> (J::jlimit (0.f, r.getWidth() - 62, x - 31), 20, 62, 20); g.setColour (J::Colours::white); g.fillRoundedRectangle (q, 4); g.setColour (J::Colours::black); g.drawText (horaDe (s), q, J::Justification::centred, false); }
    }
};

struct PainelGravador : J::Component, J::Timer
{
    struct Lista : J::ListBoxModel { std::function<int()> n; std::function<void (int, J::Graphics&, int, int, bool)> pinta; std::function<void (int)> um, dois; int getNumRows() override { return n ? n() : 0; } void paintListBoxItem (int i, J::Graphics& g, int w, int h, bool on) override { if (pinta) pinta (i, g, w, h, on); } void listBoxItemClicked (int i, const J::MouseEvent&) override { um (i); } void listBoxItemDoubleClicked (int i, const J::MouseEvent&) override { dois (i); } };
    Mesa& m; std::function<void (bool)> tocar; J::TextButton grava, toca, pasta { "Abrir pasta" }, repete { "Repetir" }, quais, onde { "Salvar em..." }, m1 { U ("−1 min") }, m10 { U ("−10 s") }, p10 { "+10 s" }, p1 { "+1 min" }, bIni { U ("Começo aqui") }, bFim { "Fim aqui" }, bGuarda { "Guardar trecho" }, bSepara { "Separar em arquivos" }, bApaga { "Apagar trecho" }; J::TextEditor nome;
    int voltas = 0; J::String espaco; bool pouco = false; J::Rectangle<int> rEsp, rTot, rA, rB; J::Component::SafePointer<JanelaSolta> jq; std::unique_ptr<J::FileChooser> sel; J::ToggleButton pa { "P.A. junto" }; Lista mg, mt; J::ListBox lg { {}, &mg }, lt { {}, &mt }; J::Label msg, conta; LinhaTempo linha;
    PainelGravador (Mesa& x, std::function<void (bool)> t) : m (x), tocar (std::move (t)), linha (x)
    {
        for (J::Component* c : { (J::Component*) &grava, (J::Component*) &toca, (J::Component*) &pasta, (J::Component*) &repete, (J::Component*) &pa, (J::Component*) &lg, (J::Component*) &lt, (J::Component*) &msg, (J::Component*) &conta, (J::Component*) &quais, (J::Component*) &onde, (J::Component*) &linha, (J::Component*) &m1, (J::Component*) &m10, (J::Component*) &p10, (J::Component*) &p1, (J::Component*) &bIni, (J::Component*) &bFim, (J::Component*) &bGuarda, (J::Component*) &bSepara, (J::Component*) &bApaga, (J::Component*) &nome }) addAndMakeVisible (c);
        pa.setToggleState (m.gravPA, J::dontSendNotification); pa.onClick = [this] { m.gravPA = pa.getToggleState(); m.guardarAjustes(); }; repete.setClickingTogglesState (true); repete.setToggleState (m.gravRepete, J::dontSendNotification); repete.onClick = [this] { m.porRepete (repete.getToggleState()); }; grava.setColour (J::TextButton::buttonOnColourId, Cor::verm);
        grava.onClick = [this] { if (m.gravador.gravando()) { const auto n = m.gravador.pastaAtual().getFileName(); m.pararGravacao(); dizer (U ("Gravação pronta: ") + n); ler(); return; } if (m.placaAtual().isEmpty() || ! m.placaCerta()) { dizer (U ("Ligue a placa de som primeiro.")); return; } const auto e = m.gravar (m.gravPA); dizer (e.isEmpty() ? "Gravando " + J::String (m.gravador.pistas()) + " pistas em " + m.gravador.pastaAtual().getParentDirectory().getFullPathName() + U (". Pode fechar esta janela.") : e); ler(); };
        quais.onClick = [this] { std::vector<ListaMarcar::Item> v; for (auto& f : m.motor.faixas) if (f->tipo == Tipo::canal && f->entradaL >= 0) v.push_back ({ U (rotulo (*f).c_str()), m.cor (f->id), f->id, ! m.semGravar.count (f->id) }); J::Component::SafePointer<PainelGravador> s (this); jq.deleteAndZero(); jq = new JanelaSolta ("Pistas para gravar", new ListaMarcar (std::move (v), U ("Nenhum canal tem entrada ainda."), [s] (std::vector<int> x) { if (! s) return; for (auto& f : s->m.motor.faixas) if (f->tipo == Tipo::canal && f->entradaL >= 0) { if (std::find (x.begin(), x.end(), f->id) == x.end()) s->m.semGravar.insert (f->id); else s->m.semGravar.erase (f->id); } s->m.guardarAjustes(); }), true); };
        onde.onClick = [this] { sel = std::make_unique<J::FileChooser> (U ("Onde salvar as gravações"), m.ondeGravar()); J::Component::SafePointer<PainelGravador> s (this); sel->launchAsync (J::FileBrowserComponent::openMode | J::FileBrowserComponent::canSelectDirectories, [s] (const J::FileChooser& c) { if (! s || ! c.getResult().isDirectory()) return; s->m.pararToque(); s->m.pastaGrav = c.getResult().getFullPathName(); s->m.guardarAjustes(); s->ler(); s->dizer (U ("As gravações vão para ") + s->m.pastaGrav + "."); }); };
        pasta.onClick = [this] { m.ondeGravar().createDirectory(); (m.gravAtual.isDirectory() ? m.gravAtual : m.ondeGravar()).revealToUser(); }; toca.onClick = [this] { if (tocar) tocar (! m.gravador.tocando()); passo(); }; linha.ir = [this] (double s) { pular (s); };
        for (auto [b, d] : { std::pair<J::TextButton*, int> { &m1, -60 }, { &m10, -10 }, { &p10, 10 }, { &p1, 60 } }) b->onClick = [this, d = d] { pular (m.posicaoGrav() + d); };
        conta.setFont (J::FontOptions (40.f, J::Font::bold)); conta.setColour (J::Label::textColourId, Cor::texto); conta.setColour (J::Label::backgroundWhenEditingColourId, Cor::campo); conta.setJustificationType (J::Justification::centredLeft); conta.setEditable (true); conta.setTooltip (U ("Clique e digite o tempo: 1:23:45, 83:20 ou só os minutos")); conta.onTextChange = [this] { const double s = lerHora (conta.getText()); if (s < 0) dizer (U ("Digite o tempo assim: 1:23:45")); else if (s > m.gravDur) dizer (U ("Essa gravação só tem ") + horaDe (m.gravDur) + "."); else pular (s); passo(); };
        bIni.onClick = [this] { linha.ini = m.posicaoGrav(); if (linha.fim >= 0 && linha.fim <= linha.ini) linha.fim = -1; marcas(); }; bFim.onClick = [this] { linha.fim = m.posicaoGrav(); if (linha.ini >= linha.fim) linha.ini = -1; marcas(); };
        nome.setFont (J::FontOptions (15.f)); nome.setTextToShowWhenEmpty (U ("Nome da música"), Cor::fraco); nome.onReturnKey = [this] { if (bGuarda.isEnabled()) bGuarda.onClick(); };
        bGuarda.onClick = [this] { auto n = nome.getText().trim(); if (n.isEmpty()) n = "Trecho " + J::String ((int) m.trechos.size() + 1); const double a = linha.ini; m.trechos.push_back ({ n, linha.ini, linha.fim }); if (! m.salvarTrechos()) dizer (U ("NÃO consegui salvar o trecho nesse disco.")); else dizer (U ("Trecho guardado: ") + n); linha.ini = linha.fim = -1; nome.clear(); lt.updateContent(); for (int i = 0; i < (int) m.trechos.size(); ++i) if (m.trechos[(size_t) i].a == a && m.trechos[(size_t) i].nome == n) lt.selectRow (i); marcas(); };
        bApaga.onClick = [this] { const int r = lt.getSelectedRow(); if (r < 0 || r >= (int) m.trechos.size()) return; m.trechos.erase (m.trechos.begin() + r); m.tIni = m.tFim = 0; m.irPara (m.posicaoGrav()); m.salvarTrechos(); lt.deselectAllRows(); lt.updateContent(); marcas(); dizer (U ("Trecho apagado da lista. A gravação continua inteira.")); };
        bSepara.onClick = [this] { const int r = lt.getSelectedRow(); if (r < 0 || r >= (int) m.trechos.size()) return; if (m.gravador.gravando()) { dizer (U ("Pare a gravação antes de separar.")); return; } auto& t = m.trechos[(size_t) r]; m.separador.comecar (m.gravAtual, t.nome, t.a, t.b); marcas(); };
        lg.setRowHeight (30); lt.setRowHeight (30); mg.n = [this] { return (int) m.gravs.size(); }; mt.n = [this] { return (int) m.trechos.size(); }; auto fundo = [] (int i, J::Graphics& g, int w, int h, bool on) { g.setColour (on ? Cor::destaque.withAlpha (.35f) : i % 2 ? Cor::campo : Cor::cartao); g.fillRect (0, 0, w, h - 1); g.setColour (Cor::texto); g.setFont (J::FontOptions (14.5f)); };
        mg.pinta = [this, fundo] (int i, J::Graphics& g, int w, int h, bool on) { if (i >= (int) m.gravs.size()) return; fundo (i, g, w, h, on); g.drawText (m.gravs[(size_t) i].getFileName(), 10, 0, w - 16, h - 1, J::Justification::centredLeft, true); };
        mt.pinta = [this, fundo] (int i, J::Graphics& g, int w, int h, bool on) { if (i >= (int) m.trechos.size()) return; auto& t = m.trechos[(size_t) i]; fundo (i, g, w, h, on); g.setColour (J::Colour (paleta()[(size_t) i % 10].cor)); g.fillRoundedRectangle (7, 7, 5, (float) h - 15, 2.5f); g.setColour (Cor::texto); g.drawText (t.nome, 20, 0, w - 230, h - 1, J::Justification::centredLeft, true); g.setColour (Cor::fraco); g.drawText (horaDe (t.a) + U ("  até  ") + horaDe (t.b) + "   (" + J::String ((int) (t.b - t.a) / 60) + ":" + J::String ((int) (t.b - t.a) % 60).paddedLeft ('0', 2) + ")", w - 215, 0, 207, h - 1, J::Justification::centredRight); };
        mg.um = [this] (int i) { if (i < (int) m.gravs.size() && m.gravs[(size_t) i] != m.gravAtual) { const bool ia = m.gravador.tocando(); m.escolherGravacao (m.gravs[(size_t) i]); outra(); dizer (ia ? U ("Parei a gravação que tocava. Aperte Tocar para ouvir esta.") : J::String()); } }; mg.dois = [this] (int) { if (! m.gravador.tocando()) toca.onClick(); };
        mt.um = [this] (int i) { m.porTrecho (i); marcas(); passo(); }; mt.dois = [this] (int i) { m.porTrecho (i); if (! m.gravador.tocando()) toca.onClick(); };
        setSize (900, 640); ler(); passo(); startTimerHz (12);
    }
    ~PainelGravador() override { jq.deleteAndZero(); }
    void dizer (const J::String& s) { msg.setText (s, J::dontSendNotification); }
    void pular (double s) { m.irPara (s); if (m.tFim <= m.tIni) lt.deselectAllRows(); passo(); }
    void outra() { linha.ini = linha.fim = -1; linha.vis.ler (m.gravAtual); lt.deselectAllRows(); lt.updateContent(); lt.repaint(); marcas(); passo(); }
    void ler() { m.lerGravacoes(); lg.updateContent(); for (int i = 0; i < (int) m.gravs.size(); ++i) if (m.gravs[(size_t) i] == m.gravAtual) lg.selectRow (i); lg.repaint(); outra(); }
    void marcas() { bIni.setButtonText (linha.ini < 0 ? U ("Começo aqui") : U ("Começo ") + horaDe (linha.ini)); bFim.setButtonText (linha.fim < 0 ? J::String ("Fim aqui") : "Fim " + horaDe (linha.fim)); const int r = lt.getSelectedRow(); const bool tem = r >= 0 && r < (int) m.trechos.size(); bGuarda.setEnabled (linha.ini >= 0 && linha.fim > linha.ini); bApaga.setEnabled (tem); bSepara.setEnabled (tem && ! m.separador.ocupado()); linha.repaint(); }
    void timerCallback() override { passo(); }
    void passo()
    {
        auto& g = m.gravador; const bool gr = g.gravando(), to = g.tocando(), ha = m.gravDur > 0;
        { int tot = 0, vai = 0; for (auto& f : m.motor.faixas) if (f->tipo == Tipo::canal && f->entradaL >= 0) { ++tot; vai += ! m.semGravar.count (f->id); } const auto q = "Pistas: " + J::String (vai) + " de " + J::String (tot); if (quais.getButtonText() != q) quais.setButtonText (q); const int np = gr ? g.pistas() : vai + (m.gravPA ? 2 : 0); if (++voltas % 24 == 1) { const double s = g.cabe (m.ondeGravar(), np); espaco = np == 0 ? J::String() : U ("Ainda cabem ") + (s < 3600 ? J::String ((int) (s / 60)) + " min" : J::String ((int) (s / 3600)) + " h " + J::String ((int) (s / 60) % 60) + " min") + U (" neste disco  (") + J::String (g.porSegundo (np) * 3600 / 1e9, 1) + U (" GB por hora)"); pouco = np > 0 && s < 3 * 3600; repaint (rEsp); if (! gr && ! m.separador.ocupado()) { const auto antes = m.gravs; const auto qual = m.gravAtual; m.lerGravacoes(); if (m.gravs != antes || m.gravAtual != qual) ler(); } } }
        quais.setEnabled (! gr); onde.setEnabled (! gr); pa.setEnabled (! gr); grava.setToggleState (gr, J::dontSendNotification); grava.setButtonText (gr ? "Parar   " + horaDe (g.segundos()) : J::String ("Gravar")); toca.setButtonText (to ? "Parar" : "Tocar"); toca.setColour (J::TextButton::buttonColourId, to ? Cor::ambar.darker (.3f) : Cor::destaque); toca.setColour (J::TextButton::textColourOffId, J::Colours::white); toca.setEnabled (to || (ha && ! gr)); for (auto* b : { &m1, &m10, &p10, &p1, &bIni, &bFim }) b->setEnabled (ha); conta.setEnabled (ha); if (repete.getToggleState() != m.gravRepete) repete.setToggleState (m.gravRepete, J::dontSendNotification);
        if (! conta.isBeingEdited()) conta.setText (horaDe (linha.alvo >= 0 ? linha.alvo : m.posicaoGrav()), J::dontSendNotification); { const auto s = m.separador.ocupado() ? "Separando  " + J::String (J::roundToInt (m.separador.quanto * 100)) + "%" : J::String ("Separar em arquivos"); if (bSepara.getButtonText() != s) { bSepara.setButtonText (s); marcas(); } } linha.repaint(); repaint (rTot);
        if (gr && (g.discoFalhou() || g.perdidos())) dizer (U ("O DISCO NÃO ESTÁ ACOMPANHANDO: a gravação tem falhas. O som do P.A. não muda."));
    }
    void paint (J::Graphics& g) override
    {
        g.fillAll (Cor::fundo); g.setColour (pouco ? Cor::ambar : Cor::fraco); g.setFont (J::FontOptions (13.f)); g.drawText (espaco, rEsp, J::Justification::centredLeft); g.setFont (J::FontOptions (13.f, J::Font::bold)); g.setColour (Cor::fraco); g.drawText (U ("GRAVAÇÕES"), rA, J::Justification::centredLeft); g.drawText (U ("TRECHOS DESTA GRAVAÇÃO"), rB, J::Justification::centredLeft);
        auto r = rTot; if (m.gravDur > 0) { const bool to = m.gravador.tocando(); g.setColour (Cor::fraco); g.setFont (J::FontOptions (17.f)); g.drawText ("de  " + horaDe (m.gravDur), r.removeFromLeft (100), J::Justification::centredLeft); g.setFont (J::FontOptions (13.5f)); g.setColour (to ? Cor::ambar : Cor::fraco); g.drawFittedText (to ? U ("Tocando no lugar das entradas. Os microfones estão fora.") : U ("Clique no desenho para ir a qualquer ponto, ou no contador para digitar o tempo."), r, J::Justification::centredRight, 2); }
    }
    void paintOverChildren (J::Graphics& g) override { g.setColour (Cor::fraco); g.setFont (J::FontOptions (13.5f)); if (m.gravs.empty()) g.drawFittedText (U ("Nenhuma gravação ainda."), lg.getBounds(), J::Justification::centred, 2); else if (m.trechos.empty()) g.drawFittedText (U ("Vá até o começo da música e aperte Começo aqui. No fim dela, Fim aqui. Dê um nome e guarde."), lt.getBounds().reduced (30, 4), J::Justification::centred, 3); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (14); auto t = r.removeFromTop (36); grava.setBounds (t.removeFromLeft (160)); t.removeFromLeft (10); pa.setBounds (t.removeFromLeft (110)); onde.setBounds (t.removeFromRight (110)); t.removeFromRight (6); quais.setBounds (t.removeFromRight (124)); t.removeFromRight (6); pasta.setBounds (t.removeFromRight (110)); r.removeFromTop (4); rEsp = r.removeFromTop (20); msg.setBounds (r.removeFromTop (24)); r.removeFromTop (4);
        auto e = r.removeFromLeft (230); r.removeFromLeft (14); rA = e.removeFromTop (22); lg.setBounds (e); auto c = r.removeFromTop (50); conta.setBounds (c.removeFromLeft (176)); rTot = c; linha.setBounds (r.removeFromTop (130)); r.removeFromTop (8);
        auto b = r.removeFromTop (38); m1.setBounds (b.removeFromLeft (72)); b.removeFromLeft (6); m10.setBounds (b.removeFromLeft (72)); b.removeFromLeft (6); toca.setBounds (b.removeFromLeft (150)); b.removeFromLeft (6); p10.setBounds (b.removeFromLeft (72)); b.removeFromLeft (6); p1.setBounds (b.removeFromLeft (72)); repete.setBounds (b.removeFromRight (96)); r.removeFromTop (12);
        rB = r.removeFromTop (20); r.removeFromTop (4); auto k = r.removeFromTop (34); bIni.setBounds (k.removeFromLeft (130)); k.removeFromLeft (6); bFim.setBounds (k.removeFromLeft (120)); k.removeFromLeft (6); bGuarda.setBounds (k.removeFromRight (124)); k.removeFromRight (6); nome.setBounds (k); r.removeFromTop (8);
        auto z = r.removeFromBottom (34); bSepara.setBounds (z.removeFromLeft (180)); bApaga.setBounds (z.removeFromRight (124)); r.removeFromBottom (8); lt.setBounds (r);
    }
};

struct PainelConf : J::Component, J::ListBoxModel, J::Timer      // conferencia antes do culto
{
    Mesa& m; std::function<void (int)> ir; std::vector<Mesa::Ponto> v; J::ListBox lista { {}, this }; J::TextButton de { U ("Recomeçar") }; J::String titulo, sub; J::Colour cor;
    PainelConf (Mesa& x, std::function<void (int)> f) : m (x), ir (std::move (f)) { addAndMakeVisible (lista); addAndMakeVisible (de); de.setTooltip (U ("Esquece o som que já passou e ouve os canais de novo")); lista.setRowHeight (54); lista.setColour (J::ListBox::backgroundColourId, Cor::fundo); de.onClick = [this] { m.conferindo (true); timerCallback(); }; m.conferindo (true); setSize (700, 620); timerCallback(); startTimerHz (3); }
    static J::Colour corDe (Mesa::Nota n) { return n == Mesa::erro ? Cor::verm : n == Mesa::olhar ? Cor::ambar : n == Mesa::certo ? Cor::verde : Cor::fraco; }
    void timerCallback() override
    {
        m.conferindo(); v = m.conferir(); int e = 0, o = 0; for (auto& p : v) { e += p.n == Mesa::erro; o += p.n == Mesa::olhar; } cor = corDe (e ? Mesa::erro : o ? Mesa::olhar : Mesa::certo); titulo = e ? J::String (e) + (e == 1 ? " ponto para resolver" : " pontos para resolver") : o ? J::String (o) + (o == 1 ? " ponto para olhar" : " pontos para olhar") : U ("Tudo certo para o culto"); sub = e || o ? U ("Clique num ponto para ir até ele. A lista se atualiza sozinha.") : U ("Pode fechar esta janela."); lista.updateContent(); lista.repaint(); repaint();
    }
    int getNumRows() override { return (int) v.size(); }
    void paintListBoxItem (int i, J::Graphics& g, int w, int h, bool) override
    {
        if (i >= (int) v.size()) return; auto& p = v[(size_t) i]; auto r = J::Rectangle<float> (0, 0, (float) w, (float) h - 5); g.setColour (Cor::cartao); g.fillRoundedRectangle (r, 5); g.setColour (corDe (p.n)); g.fillRoundedRectangle (r.removeFromLeft (5), 2.5f); r.removeFromLeft (12); r.removeFromRight (p.id >= 0 ? 26.f : 8.f); if (p.id >= 0) { g.setFont (J::FontOptions (20.f)); g.drawText (U ("›"), J::Rectangle<float> ((float) w - 24, 0, 16, (float) h - 7), J::Justification::centred); }
        auto a = p.d.isEmpty() ? r : r.removeFromTop (r.getHeight() * .54f); g.setColour (Cor::texto); g.setFont (J::FontOptions (15.f, J::Font::bold)); g.drawFittedText (p.t, a.toNearestInt(), p.d.isEmpty() ? J::Justification::centredLeft : J::Justification::bottomLeft, 1, .75f); if (p.d.isNotEmpty()) { g.setColour (Cor::fraco); g.setFont (J::FontOptions (13.f)); g.drawFittedText (p.d, r.toNearestInt(), J::Justification::centredLeft, 1, .8f); }
    }
    J::String getTooltipForRow (int i) override { return i < (int) v.size() ? v[(size_t) i].t : J::String(); }
    void listBoxItemClicked (int i, const J::MouseEvent&) override { if (i < (int) v.size() && v[(size_t) i].id >= 0 && ir) ir (v[(size_t) i].id); }
    void paint (J::Graphics& g) override { g.fillAll (Cor::fundo); auto r = getLocalBounds().reduced (16).removeFromTop (50).withTrimmedRight (140); g.setColour (cor); g.setFont (J::FontOptions (24.f, J::Font::bold)); g.drawText (titulo, r.removeFromTop (30), J::Justification::centredLeft); g.setColour (Cor::fraco); g.setFont (J::FontOptions (13.5f)); g.drawText (sub, r, J::Justification::centredLeft); }
    void resized() override { auto r = getLocalBounds().reduced (16); de.setBounds (r.removeFromTop (50).removeFromRight (124).withSizeKeepingCentre (124, 34)); r.removeFromTop (10); lista.setBounds (r); }
};

struct PainelQueda : J::Component                      // depois de uma queda: quem foi e o que fazer
{
    J::String titulo, texto; J::TextButton certo { "Entendi" }, tira { "Deixar este plugin inativo" }, copia { U ("Copiar relatório") };
    PainelQueda (Mesa& m, bool podeTirar, std::function<void()> fechar, std::function<void()> inativo) : titulo (m.tituloQueda), texto (m.avisoQueda)
    {
        addAndMakeVisible (certo); addAndMakeVisible (copia); addChildComponent (tira); tira.setVisible (podeTirar); certo.setColour (J::TextButton::buttonColourId, Cor::destaque); certo.setColour (J::TextButton::textColourOffId, J::Colours::white); certo.onClick = fechar; tira.onClick = inativo; copia.onClick = [this, &m] { J::SystemClipboard::copyTextToClipboard (m.relatorio()); copia.setButtonText ("Copiado!"); }; setSize (620, 230);
    }
    void paint (J::Graphics& g) override { g.fillAll (Cor::fundo); auto r = getLocalBounds().reduced (20); r.removeFromBottom (44); g.setColour (Cor::ambar); g.fillRoundedRectangle (r.removeFromLeft (5).toFloat(), 2.5f); r.removeFromLeft (15); g.setColour (Cor::texto); g.setFont (J::FontOptions (20.f, J::Font::bold)); g.drawFittedText (titulo, r.removeFromTop (52), J::Justification::centredLeft, 2, .8f); r.removeFromTop (6); g.setFont (J::FontOptions (15.f)); g.setColour (Cor::fraco.interpolatedWith (Cor::texto, .5f)); g.drawFittedText (texto, r, J::Justification::topLeft, 5, .85f); }
    void resized() override { auto b = getLocalBounds().reduced (20).removeFromBottom (34); certo.setBounds (b.removeFromRight (120)); b.removeFromRight (8); tira.setBounds (b.removeFromRight (220)); copia.setBounds (b.removeFromLeft (150)); }
};

struct EscolherCanal : J::Component, J::ListBoxModel           // para onde mover ou copiar
{
    struct Item { int id; J::String nome; J::Colour cor; bool livre; };
    std::vector<Item> todos; bool copiar; J::ListBox lista { {}, this }; J::TextButton vai; std::function<void (int)> feito;
    EscolherCanal (std::vector<Item> v, bool c, int comeca, std::function<void (int)> f) : todos (std::move (v)), copiar (c), feito (std::move (f))
    {
        addAndMakeVisible (lista); addAndMakeVisible (vai); lista.setRowHeight (32); vai.setColour (J::TextButton::buttonColourId, Cor::destaque); vai.setColour (J::TextButton::textColourOffId, J::Colours::white); vai.onClick = [this] { ir(); }; setSize (400, 500); lista.updateContent();
        for (int i = 0; i < (int) todos.size(); ++i) if (todos[(size_t) i].id > comeca && todos[(size_t) i].livre) { lista.selectRow (i); break; } texto();
    }
    void ir() { const int r = lista.getSelectedRow(); if (r >= 0 && r < (int) todos.size() && feito) { auto f = feito; const int id = todos[(size_t) r].id; feito = nullptr; J::MessageManager::callAsync ([f, id] { f (id); }); } }
    void texto() { const int r = lista.getSelectedRow(); vai.setEnabled (r >= 0); if (r < 0 || r >= (int) todos.size()) { vai.setButtonText ("Escolha um canal"); return; } auto& i = todos[(size_t) r]; const auto n = J::String (i.id) + (i.nome.isEmpty() ? J::String() : " " + i.nome); vai.setButtonText (i.livre ? (copiar ? "Copiar para o " : "Mover para o ") + n : (copiar ? "Substituir o " : "Trocar de lugar com o ") + n); }
    int getNumRows() override { return (int) todos.size(); } void selectedRowsChanged (int) override { texto(); } void listBoxItemDoubleClicked (int, const J::MouseEvent&) override { ir(); } void returnKeyPressed (int) override { ir(); }
    void paintListBoxItem (int r, J::Graphics& g, int w, int h, bool sel) override
    {
        if (r >= (int) todos.size()) return; auto& i = todos[(size_t) r]; g.setColour (sel ? Cor::destaque.withAlpha (.4f) : r % 2 ? Cor::campo : Cor::cartao); g.fillRect (0, 0, w, h - 1); g.setColour (i.cor); g.fillRoundedRectangle (8, 7, 6, (float) h - 15, 3); g.setFont (J::FontOptions (15.f, J::Font::bold)); g.setColour (Cor::texto); g.drawText (J::String (i.id), 24, 0, 34, h - 1, J::Justification::centredLeft);
        g.setFont (J::FontOptions (14.f)); g.drawText (i.nome, 60, 0, w - 140, h - 1, J::Justification::centredLeft, true); g.setColour (i.livre ? Cor::verde : Cor::fraco); g.drawText (i.livre ? "livre" : "em uso", w - 74, 0, 64, h - 1, J::Justification::centredRight);
    }
    void paint (J::Graphics& g) override { g.fillAll (Cor::fundo); g.setColour (Cor::fraco); g.setFont (J::FontOptions (13.f)); g.drawFittedText (copiar ? U ("Leva plugins, envios, saída, DCA, fader e cor. A entrada fica por sua conta, e a cópia começa mutada.") : U ("Leva tudo, inclusive a entrada. O som não para."), getLocalBounds().reduced (12, 10).removeFromTop (34), J::Justification::centredLeft, 2); }
    void resized() override { auto r = getLocalBounds().reduced (10); r.removeFromTop (40); vai.setBounds (r.removeFromBottom (36)); r.removeFromBottom (8); lista.setBounds (r); }
};
