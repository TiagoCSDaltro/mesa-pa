// Grava as entradas da placa em arquivos separados e toca de volta no lugar delas: passagem de som sem a banda.
// A thread de audio so copia para um anel; o disco fica com outra thread.
struct Gravador : J::Thread
{
    enum { maxCanais = 130, cap = 1 << 19 };         // ~10 s de folga a 48 kHz
    struct Anel { std::vector<std::vector<float>> c; J::AbstractFifo f { cap }; Anel (int n) : c ((size_t) n, std::vector<float> (cap)) {} };
    struct Sessao { std::vector<int> ents; std::unique_ptr<Anel> a; std::vector<std::unique_ptr<J::AudioFormatWriter>> w; std::vector<std::unique_ptr<J::AudioFormatReader>> r; J::File pasta; bool pa = false; };
    Gravador() : Thread ("gravador") {}
    ~Gravador() override { stopThread (5000); parar(); pararToque(); }
    void taxa (double x) { if (x != sr) { if (gravando()) parar(); if (tocando()) pararToque(); } sr = x; }
    bool gravando() const { return g != nullptr; } bool tocando() const { return t != nullptr; }
    double segundos() const { return (double) escritos.load() / sr; } int perdidos() const { return perdas; } bool discoFalhou() const { return falhou; } bool encheu() const { return cheio; }
    double agora() const { return g && g->a ? (double) (g->a->f.getNumReady() + escritos.load()) / sr : segundos(); }      // conta tambem o que ainda vai para o disco: e o instante certo para marcar
    static constexpr J::int64 reserva = 3000000000ll;      // para de gravar antes de faltar espaco para o Mac e para a sessao
    double porSegundo (int pistas) const { return sr * 3.0 * pistas; } int pistas() const { return g ? (int) g->w.size() : 0; }
    double cabe (const J::File& onde, int n) const { auto p = onde; while (! p.isDirectory() && p != p.getParentDirectory()) p = p.getParentDirectory(); return n > 0 ? std::max (0.0, (double) (p.getBytesFreeOnVolume() - reserva) / porSegundo (n)) : 0; }      // segundos que ainda cabem
    double posicao() const { const J::int64 x = partida + lidos, i = iniV, f = std::max<J::int64> (i + 1, fimV); return (double) (volta && x >= f ? i + (x - i) % (f - i) : std::min (x, f)) / srT; } double duracao() const { return (double) total / srT; }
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

    // de: onde comeca; ini/fim: trecho (fim <= ini = a gravacao inteira). Tudo em segundos.
    J::String tocar (const J::File& pasta, bool repetir, double de = 0, double ini = 0, double fim = 0)
    {
        pararToque(); auto s = std::make_unique<Sessao>(); J::WavAudioFormat wav; J::int64 maior = 0; double sx = 0; for (auto& f : pasta.findChildFiles (J::File::findFiles, false, "E*.wav")) { const int e = f.getFileName().substring (1, 3).getIntValue() - 1; if (e < 0) continue; if (auto* r = wav.createReaderFor (f.createInputStream().release(), true)) { s->r.emplace_back (r); s->ents.push_back (e); maior = std::max (maior, r->lengthInSamples); sx = r->sampleRate; } }
        if (s->r.empty()) return J::String::fromUTF8 ("Essa pasta não tem gravação do Rack Live."); if (maior < 1) return J::String::fromUTF8 ("Essa gravação está vazia."); if (std::abs (sx - sr) > 1) return J::String::fromUTF8 ("A gravação está em ") + J::String (sx / 1000, 1) + " kHz e a placa em " + J::String (sr / 1000, 1) + U8 (" kHz.");
        srT = sx; s->a = std::make_unique<Anel> ((int) s->r.size()); s->pasta = pasta; total = maior; volta = repetir; segura = saltando = false; t = s.get(); donoT = std::move (s); { const J::ScopedLock l (tr); marcar (de, ini, fim); while (encher (24000)) {} } ganhoA = cabecaIni > 0 ? 0.f : 1.f; at = t; acordar(); notify(); return {};
    }
    // Pula sem parar: abaixa, troca o ponto e volta. As entradas da placa continuam fora o tempo todo.
    void ir (double de, double ini = 0, double fim = 0) { if (! t) return; calar(); saltando = true; esperarAudio(); { const J::ScopedLock l (tr); t->a->f.reset(); marcar (de, ini, fim); while (encher (24000)) {} } ganhoA = 0; segura = false; saltando = false; notify(); }
    void repetir (bool q, double ini, double fim) { const double p = posicao(); volta = q; if (t) ir (p, ini, fim); }
    void pararToque() { if (! t) return; calar(); at = nullptr; esperarAudio(); const J::ScopedLock l (tr); donoT.reset(); t = nullptr; segura = false; }
    J::File pastaAtual() const { return g ? g->pasta : t ? t->pasta : J::File(); }

    // -------- thread de audio --------
    void antes (const float** e, int ne, int n)
    {
        dentro = true;
        if (auto* s = ag.load()) { auto& a = *s->a; const auto w = a.f.write (n); if (w.blockSize1 + w.blockSize2 < n) ++perdas; else { for (size_t k = 0; k < s->ents.size(); ++k) copiar (a.c[k], w, s->ents[k] < ne ? e[s->ents[k]] : nullptr, n); if (s->pa) { copiar (a.c[s->ents.size()], w, paL, n); copiar (a.c[s->ents.size() + 1], w, paR, n); } } }
        if (auto* s = at.load()) if (n <= 2048)
        {
            auto& a = *s->a; const float g0 = ganhoA, g1 = segura ? 0.f : 1.f; const bool mudo = saltando || (g0 == 0 && g1 == 0); const int tem = mudo ? 0 : std::min (n, a.f.getNumReady()); const auto r = a.f.read (tem);
            for (size_t k = 0; k < s->ents.size() && k < 128; ++k) { auto* d = sai[k]; std::fill_n (d, n, 0.f); std::copy_n (a.c[k].data() + r.startIndex1, r.blockSize1, d); std::copy_n (a.c[k].data() + r.startIndex2, r.blockSize2, d + r.blockSize1); if (g0 != g1) for (int i = 0; i < n; ++i) d[i] *= g0 + (g1 - g0) * (float) (i + 1) / (float) n; if (s->ents[k] < ne) e[s->ents[k]] = d; }
            lidos += tem; if (! saltando) { ganhoA = g1; if (g1 == 0) quieto = true; }
        }
        dentro = false;
    }
    void depois (const float* l, const float* r, int n) { if (n > 2048) return; if (l) std::copy_n (l, n, paL); else std::fill_n (paL, n, 0.f); if (r) std::copy_n (r, n, paR); else std::fill_n (paR, n, 0.f); }      // P.A. entra no arquivo um bloco atras
private:
    template <class W> static void copiar (std::vector<float>& d, const W& w, const float* o, int) { if (! o) { std::fill_n (d.data() + w.startIndex1, w.blockSize1, 0.f); std::fill_n (d.data() + w.startIndex2, w.blockSize2, 0.f); return; } std::copy_n (o, w.blockSize1, d.data() + w.startIndex1); std::copy_n (o + w.blockSize1, w.blockSize2, d.data() + w.startIndex2); }
    void acordar() { if (! isThreadRunning()) startThread (Priority::normal); }
    void esperarAudio() { for (int i = 0; i < 2000 && dentro; ++i) J::Thread::sleep (1); }
    void run() override { while (! threadShouldExit()) { { const J::ScopedLock l (tr); if (g) escoar (false); } while (! segura && ! threadShouldExit()) { const J::ScopedLock l (tr); if (! encher (200000)) break; } wait (40); } }
    void escoar (bool tudo)
    {
        if (! g || ! g->a) return; auto& a = *g->a; for (int n = a.f.getNumReady(); n > 0 && (tudo || n >= 1024); n = a.f.getNumReady()) { const auto r = a.f.read (std::min (n, 65536)); for (size_t k = 0; k < g->w.size(); ++k) { const float* p = a.c[k].data(); auto poe = [&] (int i, int q) { if (q > 0) { const float* c[1] { p + i }; if (! g->w[k]->writeFromFloatArrays (c, 1, q)) falhou = true; } }; poe (r.startIndex1, r.blockSize1); poe (r.startIndex2, r.blockSize2); } escritos += r.blockSize1 + r.blockSize2; }
        if (! tudo && J::Time::getMillisecondCounter() - tFlush > 5000) { tFlush = J::Time::getMillisecondCounter(); if (g->pasta.getBytesFreeOnVolume() < reserva) cheio = true; for (auto& w : g->w) w->flush(); }      // se cair, perde no maximo 5 s
    }
    void calar() { quieto = false; segura = true; for (int i = 0; i < 60 && at.load() && ! quieto; ++i) J::Thread::sleep (1); }      // espera o som baixar; sem placa, segue
    void marcar (double de, double ini, double fim) { iniV = 0; fimV = total; if (fim > ini) { iniV = J::jlimit<J::int64> (0, total - 1, (J::int64) (ini * srT)); fimV = J::jlimit<J::int64> (iniV + 1, total, (J::int64) (fim * srT)); } cabeca = cabecaIni = J::jlimit<J::int64> (iniV, fimV - 1, (J::int64) (de * srT)); partida = cabecaIni; lidos = 0; }
    bool encher (int alvo)                             // um pedaco por vez, para nao segurar a trava
    {
        if (! t || ! t->a) return false; auto& a = *t->a; if (a.f.getFreeSpace() <= 16384 || a.f.getNumReady() >= alvo) return false; if (cabeca >= fimV) { if (! volta) return false; cabeca = iniV.load(); }
        const int n = (int) std::min<J::int64> (8192, fimV - cabeca); const auto w = a.f.write (n); J::AudioBuffer<float> b (2, n); for (size_t k = 0; k < t->r.size(); ++k) { b.clear(); t->r[k]->read (&b, 0, n, cabeca, true, false); copiar (a.c[k], w, b.getReadPointer (0), n); } cabeca += n; return true;
    }
    static J::String U8 (const char* s) { return J::String::fromUTF8 (s); }
    Sessao *g = nullptr, *t = nullptr; std::unique_ptr<Sessao> dono, donoT; std::atomic<Sessao*> ag { nullptr }, at { nullptr }; std::atomic<bool> dentro { false }, falhou { false }, cheio { false }; std::atomic<J::int64> escritos { 0 }, lidos { 0 }; std::atomic<int> perdas { 0 }; std::atomic<J::int64> cabeca { 0 }, partida { 0 }, iniV { 0 }, fimV { 1 }; J::int64 total = 0, cabecaIni = 0; std::atomic<bool> volta { false }, segura { false }, saltando { false }, quieto { false }; float ganhoA = 1; double sr = 48000, srT = 48000; J::uint32 tFlush = 0; J::CriticalSection tr; float sai[128][2048] {}, paL[2048] {}, paR[2048] {};
public:
    bool terminou() const { return t && ! volta && ! saltando && cabeca >= fimV && t->a->f.getNumReady() == 0; }
};

// Tira um trecho de uma gravacao e guarda numa pasta propria, pista por pista, sem mexer na original.
struct Separador : J::Thread
{
    J::File de, para; double ini = 0, fim = 0; std::atomic<float> quanto { 0 }; std::atomic<bool> feito { false }; J::String erro;
    Separador() : Thread ("separador") {} ~Separador() override { stopThread (20000); }
    bool ocupado() const { return isThreadRunning(); }
    void comecar (const J::File& d, const J::String& nome, double a, double b) { if (ocupado()) return; de = d; ini = a; fim = b; erro.clear(); feito = false; quanto = 0; const auto n = J::File::createLegalFileName (nome).trim(); para = d.getSiblingFile (d.getFileName() + " - " + (n.isEmpty() ? J::String ("trecho") : n)).getNonexistentSibling(); startThread (Priority::low); }
    void run() override
    {
        auto tmp = para.getSiblingFile (".separando"); tmp.deleteRecursively(); auto falha = [&] (const char* s) { tmp.deleteRecursively(); erro = J::String::fromUTF8 (s); feito = true; }; auto fs = de.findChildFiles (J::File::findFiles, false, "*.wav"); if (fs.isEmpty()) return falha ("a gravação não está mais lá"); if (! tmp.createDirectory()) return falha ("não consegui criar a pasta"); J::WavAudioFormat wav; int k = 0;
        for (auto& f : fs)
        {
            std::unique_ptr<J::AudioFormatReader> r (wav.createReaderFor (f.createInputStream().release(), true)); if (! r) return falha ("não consegui ler uma das pistas"); const auto a = (J::int64) (ini * r->sampleRate), n = (J::int64) ((fim - ini) * r->sampleRate); if (k == 0 && tmp.getBytesFreeOnVolume() - Gravador::reserva < n * 3 * fs.size()) return falha ("não há espaço livre nesse disco");
            std::unique_ptr<J::OutputStream> o = tmp.getChildFile (f.getFileName()).createOutputStream (1 << 16); if (! o) return falha ("não consegui criar os arquivos"); auto w = wav.createWriterFor (o, J::AudioFormatWriterOptions().withSampleRate (r->sampleRate).withNumChannels (1).withBitsPerSample (24)); if (! w) return falha ("não consegui criar os arquivos");
            for (J::int64 p = 0; p < n; p += 1 << 17) { if (threadShouldExit()) { w.reset(); tmp.deleteRecursively(); return; } if (! w->writeFromAudioReader (*r, a + p, std::min<J::int64> (1 << 17, n - p))) return falha ("o disco não aceitou a gravação"); quanto = ((float) k + (float) p / (float) n) / (float) fs.size(); } ++k;
        }
        if (! tmp.moveFileTo (para)) return falha ("não consegui dar o nome à pasta"); quanto = 1; feito = true;
    }
};
