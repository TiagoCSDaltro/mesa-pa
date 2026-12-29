// Saida a parte do P.A.: um plugin (ListenTo, gravador, medidor...) que recebe uma copia do som e nao devolve nada.
// Roda numa linha propria: se ele demorar ou travar, o P.A. nao espera. A linha de audio so copia para uma fila.
#pragma once
struct Lado : J::Thread
{
    enum { faixa = 900 }; std::shared_ptr<Insert> i; J::CriticalSection tr; J::AbstractFifo f { 1 << 15 }; std::vector<float> a = std::vector<float> (1 << 15), b = std::vector<float> (1 << 15), l = std::vector<float> (4096), r = std::vector<float> (4096); std::atomic<bool> vivo { false }, posFader { false }; std::atomic<int> perdidos { 0 }, sr { 48000 }, bloco { 512 };
    Lado() : Thread ("saida a parte") {} ~Lado() override { parar(); }
    void parar() { vivo = false; stopThread (4000); }
    bool pegar (int ms) const { for (int k = 0; k < ms; ++k) { if (tr.tryEnter()) return true; J::Thread::sleep (1); } return tr.tryEnter(); }      // plugin travado nao pode travar a tela
    bool por (std::shared_ptr<Insert> x) { if (! pegar (1500)) return false; i.swap (x); tr.exit(); vivo = i != nullptr; if (i && ! isThreadRunning()) startThread (Priority::highest); if (! i) stopThread (4000); return true; }      // o antigo sai de cena aqui, na linha da tela
    void preparar (double taxa, int bl) { sr = (int) taxa; bloco = std::min (bl, kBlocoMax); if (! pegar (500)) return; if (i) plug (i)->repreparar (taxa, bl); tr.exit(); }
    void gravar (const float* x, const float* y, int n)      // linha de audio
    {
        if (! vivo.load (std::memory_order_relaxed)) return; if (f.getFreeSpace() < n) { perdidos.fetch_add (1, std::memory_order_relaxed); return; } const auto w = f.write (n); std::copy_n (x, w.blockSize1, a.data() + w.startIndex1); std::copy_n (y, w.blockSize1, b.data() + w.startIndex1); std::copy_n (x + w.blockSize1, w.blockSize2, a.data() + w.startIndex2); std::copy_n (y + w.blockSize1, w.blockSize2, b.data() + w.startIndex2);
    }
    void run() override
    {
        const J::ScopedNoDenormals sem; const int linha = motor::kAjudantes + 1;
        while (! threadShouldExit())
        {
            const int n = std::min (bloco.load(), 4096); if (f.getNumReady() < n) { J::Thread::sleep (1); continue; } { const auto w = f.read (n); std::copy_n (a.data() + w.startIndex1, w.blockSize1, l.data()); std::copy_n (b.data() + w.startIndex1, w.blockSize1, r.data()); std::copy_n (a.data() + w.startIndex2, w.blockSize2, l.data() + w.blockSize1); std::copy_n (b.data() + w.startIndex2, w.blockSize2, r.data() + w.blockSize1); }
            const J::ScopedLock g (tr); if (i && i->ativo) i->processar (l.data(), r.data(), n, 0, sr.load(), linha, nullptr, nullptr);
        }
    }
};
