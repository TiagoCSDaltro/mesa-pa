// Controle por MIDI: faders, mutes, solos e atalhos aprendidos de qualquer controlador ou da propria mesa digital.
struct Midi : J::MidiInputCallback, J::AsyncUpdater
{
    enum Alvo { fader, mudo, solo, atalho, pan }; enum Tipo { cc, nota, programa, dobra };
    struct Mapa { int tipo = cc, canal = 1, num = 0, alvo = fader, id = 0; float ult = -1; bool pego = false; };
    struct Msg { int tipo, canal, num; float v; };
    std::vector<Mapa> mapas; bool ligado = false, cenaPorPrograma = false; std::set<J::String> fora;      // fora: aparelhos que sao da superficie de faders
    std::unique_ptr<Mapa> aprender; std::function<void (const Msg&)> aoReceber; J::String ultima;
    ~Midi() override { cancelPendingUpdate(); abertas.clear(); }
    void por (bool s) { ligado = s; if (! s) abertas.clear(); else procurar(); }
    void procurar()                                  // liga sozinho o que for conectado depois
    {
        if (! ligado) return; auto ds = J::MidiInput::getAvailableDevices(); abertas.erase (std::remove_if (abertas.begin(), abertas.end(), [&] (auto& a) { for (auto& d : ds) if (d.identifier == a->getIdentifier() && ! fora.count (d.name)) return false; return true; }), abertas.end());
        for (auto& d : ds) if (! fora.count (d.name)) if (std::none_of (abertas.begin(), abertas.end(), [&] (auto& a) { return a->getIdentifier() == d.identifier; })) if (auto a = J::MidiInput::openDevice (d.identifier, this)) { a->start(); abertas.push_back (std::move (a)); }
    }
    void refazer() { if (ligado) procurar(); }
    J::StringArray nomes() const { J::StringArray s; for (auto& a : abertas) s.add (a->getName()); return s; }
    void handleIncomingMidiMessage (J::MidiInput*, const J::MidiMessage& m) override
    {
        Msg x {}; x.canal = m.getChannel(); if (m.isController()) { x.tipo = cc; x.num = m.getControllerNumber(); x.v = (float) m.getControllerValue() / 127.f; } else if (m.isNoteOnOrOff()) { x.tipo = nota; x.num = m.getNoteNumber(); x.v = m.isNoteOn() ? m.getFloatVelocity() : 0.f; } else if (m.isProgramChange()) { x.tipo = programa; x.num = m.getProgramChangeNumber(); x.v = 1.f; } else if (m.isPitchWheel()) { x.tipo = dobra; x.num = 0; x.v = m.getPitchWheelValue() >= 16320 ? 1.f : (float) m.getPitchWheelValue() / 16383.f; } else return;
        { const J::ScopedLock l (tr); if (fila.size() < 2048) fila.push_back (x); } triggerAsyncUpdate();
    }
    void handleAsyncUpdate() override { std::vector<Msg> v; { const J::ScopedLock l (tr); v.swap (fila); } for (auto& x : v) receber (x); }
    static J::String texto (int tipo, int canal, int num) { if (tipo == dobra) return "pitch bend, canal " + J::String (canal); return (tipo == cc ? "CC " : tipo == nota ? "nota " : "programa ") + J::String (tipo == programa ? num + 1 : num) + ", canal " + J::String (canal); }
    void receber (const Msg& x)
    {
        ultima = texto (x.tipo, x.canal, x.num); if (aprender) { if (x.tipo == nota && x.v == 0) return; if ((aprender->alvo == fader || aprender->alvo == pan) && x.tipo != cc && x.tipo != dobra) return; if (aprender->alvo != fader && aprender->alvo != pan && x.tipo == dobra) return; auto a = *aprender; aprender.reset(); a.tipo = x.tipo; a.canal = x.canal; a.num = x.num; esquecer (a.alvo, a.id); mapas.erase (std::remove_if (mapas.begin(), mapas.end(), [&] (auto& m) { return m.tipo == a.tipo && m.canal == a.canal && m.num == a.num; }), mapas.end()); mapas.push_back (a); return; }
        if (aoReceber) aoReceber (x);
    }
    const Mapa* de (int alvo, int id) const { for (auto& m : mapas) if (m.alvo == alvo && m.id == id) return &m; return nullptr; }
    void esquecer (int alvo, int id) { mapas.erase (std::remove_if (mapas.begin(), mapas.end(), [&] (auto& m) { return m.alvo == alvo && m.id == id; }), mapas.end()); }
    // Fader fisico em outra posicao nao da pulo: so passa a valer quando cruza a posicao da tela.
    static bool cruzou (Mapa& m, float v, float tela) { if (m.pego && std::abs (tela - m.ult) > .02f) m.pego = false; if (! m.pego) m.pego = std::abs (v - tela) < .03f || (m.ult >= 0 && (m.ult - tela) * (v - tela) <= 0); m.ult = v; return m.pego; }
    void guardar (J::XmlElement& x) const { if (mapas.empty() && ! ligado && ! cenaPorPrograma) return; auto* e = x.createNewChildElement ("MIDI"); e->setAttribute ("ligado", ligado); e->setAttribute ("cenas", cenaPorPrograma); for (auto& m : mapas) { auto* q = e->createNewChildElement ("M"); q->setAttribute ("t", m.tipo); q->setAttribute ("c", m.canal); q->setAttribute ("n", m.num); q->setAttribute ("a", m.alvo); q->setAttribute ("i", m.id); } }
    void ler (const J::XmlElement& x) { mapas.clear(); auto* e = x.getChildByName ("MIDI"); cenaPorPrograma = e && e->getBoolAttribute ("cenas"); if (e) for (auto* q : e->getChildIterator()) { Mapa m; m.tipo = q->getIntAttribute ("t"); m.canal = q->getIntAttribute ("c"); m.num = q->getIntAttribute ("n"); m.alvo = q->getIntAttribute ("a"); m.id = q->getIntAttribute ("i"); mapas.push_back (m); } const bool l = e && e->getBoolAttribute ("ligado"); if (l != ligado) por (l); }
private:
    std::vector<std::unique_ptr<J::MidiInput>> abertas; J::CriticalSection tr; std::vector<Msg> fila;
};
