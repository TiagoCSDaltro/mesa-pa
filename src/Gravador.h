// Grava as entradas da placa em arquivos separados e toca de volta no lugar delas: passagem de som sem a banda.
// A thread de audio so copia para um anel; o disco fica com outra thread.
struct Gravador : J::Thread
{
    enum { maxCanais = 130, cap = 1 << 19 };         // ~10 s de folga a 48 kHz
    struct Anel { std::vector<std::vector<float>> c; J::AbstractFifo f { cap }; Anel (int n) : c ((size_t) n, std::vector<float> (cap)) {} };
    struct Sessao { std::vector<int> ents; std::unique_ptr<Anel> a; std::vector<std::unique_ptr<J::AudioFormatWriter>> w; std::vector<std::unique_ptr<J::AudioFormatReader>> r; J::File pasta; bool pa = false; };
    Gravador() : Thread ("gravador") {}
    ~Gravador() override { stopThread (5000); parar(); pararToque(); }
    void taxa (double x) { if (x != sr && gravando()) parar(); sr = x; }
    bool gravando() const { return g != nullptr; } bool tocando() const { return t != nullptr; }
    double segundos() const { return (double) escritos.load() / sr; } int perdidos() const { return perdas; } bool discoFalhou() const { return falhou; } bool encheu() const { return cheio; }
    static constexpr J::int64 reserva = 3000000000ll;      // para de gravar antes de faltar espaco para o Mac e para a sessao
    double porSegundo (int pistas) const { return sr * 3.0 * pistas; } int pistas() const { return g ? (int) g->w.size() : 0; }
    double cabe (const J::File& onde, int n) const { auto p = onde; while (! p.isDirectory() && p != p.getParentDirectory()) p = p.getParentDirectory(); return n > 0 ? std::max (0.0, (double) (p.getBytesFreeOnVolume() - reserva) / porSegundo (n)) : 0; }      // segundos que ainda cabem
    double posicao() const { return (double) lidos.load() / srT; } double duracao() const { return (double) total / srT; }
    static J::File base() { return J::File::getSpecialLocation (J::File::userMusicDirectory).getChildFile ("Rack Live"); }

    // nomes: entrada da placa (a partir de 0) -> nome para o arquivo; pa: grava tambem o P.A.
    J::String gravar (const J::File& onde, const std::map<int, J::String>& nomes, bool pa)
    {
        parar(); cheio = false; if (cabe (onde, (int) nomes.size() + (pa ? 2 : 0)) < 60) return J::String::fromUTF8 ("Não há espaço livre nesse disco para gravar."); if (nomes.empty() && ! pa) return J::String::fromUTF8 ("Nenhum canal com entrada para gravar."); auto s = std::make_unique<Sessao>(); s->pa = pa; s->pasta = onde.getNonexistentSibling(); if (! s->pasta.createDirectory()) return J::String::fromUTF8 ("Não consegui criar a pasta da gravação.");
        J::WavAudioFormat wav; auto cria = [&] (const J::String& n) { std::unique_ptr<J::OutputStream> o = s->pasta.getChildFile (J::File::createLegalFileName (n) + ".wav").createOutputStream (1 << 16); if (! o) return false; auto w = wav.createWriterFor (o, J::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (1).withBitsPerSample (24)); if (! w) return false; s->w.push_back (std::move (w)); return true; };
        for (auto& [e, n] : nomes) { if (e < 0 || e >= 128) continue; s->ents.push_back (e); if (! cria ("E" + J::String (e + 1).paddedLeft ('0', 2) + (n.isEmpty() ? J::String() : " " + n))) return J::String::fromUTF8 ("Não consegui criar os arquivos."); } if (pa) for (auto* n : { "PA esquerda", "PA direita" }) if (! cria (n)) return J::String::fromUTF8 ("Não consegui criar os arquivos.");
        s->a = std::make_unique<Anel> ((int) s->w.size()); escritos = 0; perdas = 0; falhou = false; g = s.get(); dono = std::move (s); ag = g; acordar(); return {};
    }
    void parar() { if (! g) return; ag = nullptr; esperarAudio(); { const J::ScopedLock l (tr); escoar (true); dono.reset(); g = nullptr; } }

    J::String tocar (const J::File& pasta, bool repetir)
    {
        pararToque(); auto s = std::make_unique<Sessao>(); J::WavAudioFormat wav; J::int64 maior = 0; double sx = 0; for (auto& f : pasta.findChildFiles (J::File::findFiles, false, "E*.wav")) { const int e = f.getFileName().substring (1, 3).getIntValue() - 1; if (e < 0) continue; if (auto* r = wav.createReaderFor (f.createInputStream().release(), true)) { s->r.emplace_back (r); s->ents.push_back (e); maior = std::max (maior, r->lengthInSamples); sx = r->sampleRate; } }
        if (s->r.empty()) return J::String::fromUTF8 ("Essa pasta não tem gravação do Rack Live."); if (std::abs (sx - sr) > 1) return J::String::fromUTF8 ("A gravação está em ") + J::String (sx / 1000, 1) + " kHz e a placa em " + J::String (sr / 1000, 1) + U8 (" kHz.");
        srT = sx; s->a = std::make_unique<Anel> ((int) s->r.size()); s->pasta = pasta; total = maior; lidos = 0; cabeca = 0; volta = repetir; t = s.get(); donoT = std::move (s); { const J::ScopedLock l (tr); encher(); } at = t; acordar(); return {};
    }
    void pararToque() { if (! t) return; at = nullptr; esperarAudio(); const J::ScopedLock l (tr); donoT.reset(); t = nullptr; }
    J::File pastaAtual() const { return g ? g->pasta : t ? t->pasta : J::File(); }

    // -------- thread de audio --------
    void antes (const float** e, int ne, int n)
    {
        dentro = true;
        if (auto* s = ag.load()) { auto& a = *s->a; const auto w = a.f.write (n); if (w.blockSize1 + w.blockSize2 < n) ++perdas; else { for (size_t k = 0; k < s->ents.size(); ++k) copiar (a.c[k], w, s->ents[k] < ne ? e[s->ents[k]] : nullptr, n); if (s->pa) { copiar (a.c[s->ents.size()], w, paL, n); copiar (a.c[s->ents.size() + 1], w, paR, n); } } }
        if (auto* s = at.load()) if (n <= 2048) { auto& a = *s->a; const int tem = a.f.getNumReady(); const auto r = a.f.read (std::min (n, tem)); for (size_t k = 0; k < s->ents.size() && k < 128; ++k) { auto* d = sai[k]; std::fill_n (d, n, 0.f); std::copy_n (a.c[k].data() + r.startIndex1, r.blockSize1, d); std::copy_n (a.c[k].data() + r.startIndex2, r.blockSize2, d + r.blockSize1); if (s->ents[k] < ne) e[s->ents[k]] = d; } lidos += std::min (n, tem); }
        dentro = false;
    }
    void depois (const float* l, const float* r, int n) { if (n > 2048) return; if (l) std::copy_n (l, n, paL); else std::fill_n (paL, n, 0.f); if (r) std::copy_n (r, n, paR); else std::fill_n (paR, n, 0.f); }      // P.A. entra no arquivo um bloco atras
private:
    template <class W> static void copiar (std::vector<float>& d, const W& w, const float* o, int) { if (! o) { std::fill_n (d.data() + w.startIndex1, w.blockSize1, 0.f); std::fill_n (d.data() + w.startIndex2, w.blockSize2, 0.f); return; } std::copy_n (o, w.blockSize1, d.data() + w.startIndex1); std::copy_n (o + w.blockSize1, w.blockSize2, d.data() + w.startIndex2); }
    void acordar() { if (! isThreadRunning()) startThread (Priority::normal); }
    void esperarAudio() { for (int i = 0; i < 2000 && dentro; ++i) J::Thread::sleep (1); }
    void run() override { while (! threadShouldExit()) { { const J::ScopedLock l (tr); if (g) escoar (false); if (t) encher(); } wait (40); } }
    void escoar (bool tudo)
    {
        if (! g || ! g->a) return; auto& a = *g->a; for (int n = a.f.getNumReady(); n > 0 && (tudo || n >= 1024); n = a.f.getNumReady()) { const auto r = a.f.read (std::min (n, 65536)); for (size_t k = 0; k < g->w.size(); ++k) { const float* p = a.c[k].data(); auto poe = [&] (int i, int q) { if (q > 0) { const float* c[1] { p + i }; if (! g->w[k]->writeFromFloatArrays (c, 1, q)) falhou = true; } }; poe (r.startIndex1, r.blockSize1); poe (r.startIndex2, r.blockSize2); } escritos += r.blockSize1 + r.blockSize2; }
        if (! tudo && J::Time::getMillisecondCounter() - tFlush > 5000) { tFlush = J::Time::getMillisecondCounter(); if (g->pasta.getBytesFreeOnVolume() < reserva) cheio = true; for (auto& w : g->w) w->flush(); }      // se cair, perde no maximo 5 s
    }
    void encher()
    {
        if (! t || ! t->a) return; auto& a = *t->a; while (a.f.getFreeSpace() > 16384 && a.f.getNumReady() < 200000) { if (cabeca >= total) { if (! volta) return; cabeca = 0; lidos = 0; } const int n = (int) std::min<J::int64> (8192, total - cabeca); const auto w = a.f.write (n); J::AudioBuffer<float> b (2, n); for (size_t k = 0; k < t->r.size(); ++k) { b.clear(); t->r[k]->read (&b, 0, n, cabeca, true, false); copiar (a.c[k], w, b.getReadPointer (0), n); } cabeca += n; }
    }
    static J::String U8 (const char* s) { return J::String::fromUTF8 (s); }
    Sessao *g = nullptr, *t = nullptr; std::unique_ptr<Sessao> dono, donoT; std::atomic<Sessao*> ag { nullptr }, at { nullptr }; std::atomic<bool> dentro { false }, falhou { false }, cheio { false }; std::atomic<J::int64> escritos { 0 }, lidos { 0 }; std::atomic<int> perdas { 0 }; J::int64 cabeca = 0, total = 0; bool volta = false; double sr = 48000, srT = 48000; J::uint32 tFlush = 0; J::CriticalSection tr; float sai[128][2048] {}, paL[2048] {}, paR[2048] {};
public:
    bool terminou() const { return t && ! volta && cabeca >= total && t->a->f.getNumReady() == 0; }
};
