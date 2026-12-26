// Protecao contra queda e travamento: quem estava rodando, quem estava abrindo, e o processo separado que reabre a mesa.
#pragma once
#include <juce_core/juce_core.h>
#include "Motor.h"
#include <csignal>
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <set>
#include <sys/mman.h>
#include <unistd.h>

namespace guarda
{
namespace J = juce;
struct Vivo { std::atomic<int> marca[motor::kMarcas]; std::atomic<unsigned> blocos; };      // fica num arquivo mapeado: continua legivel depois da queda
static_assert (std::atomic<int>::is_always_lock_free);

struct Mapa
{
    Vivo* v = nullptr; J::File f;
    bool abrir (const J::File& a, bool criar)
    {
        fechar(); f = a; const int d = ::open (a.getFullPathName().toRawUTF8(), criar ? O_RDWR | O_CREAT : O_RDONLY, 0600); if (d < 0) return false;
        if (criar && ::ftruncate (d, sizeof (Vivo)) != 0) { ::close (d); return false; } if (! criar && a.getSize() < (J::int64) sizeof (Vivo)) { ::close (d); return false; }
        void* p = ::mmap (nullptr, sizeof (Vivo), criar ? PROT_READ | PROT_WRITE : PROT_READ, MAP_SHARED, d, 0); ::close (d); if (p == MAP_FAILED) return false; v = static_cast<Vivo*> (p); return true;
    }
    void fechar() { if (v) ::munmap (v, sizeof (Vivo)); v = nullptr; }
    ~Mapa() { fechar(); }
};
inline Mapa& mapa() { static Mapa m; return m; }
inline std::atomic<unsigned> blocosAqui { 0 }; inline std::atomic<unsigned>* blocos = &blocosAqui;

inline J::File arqMarca (const J::File& d, int pid) { return d.getChildFile ("rodando-" + J::String (pid)); }
inline J::File arqVivo (const J::File& d, int pid) { return d.getChildFile ("vivo-" + J::String (pid)); }
inline J::File arqAbrindo (const J::File& d) { return d.getChildFile ("abrindo-plugin.txt"); }
inline J::File arqQuedas (const J::File& d) { return d.getChildFile ("quedas.xml"); }

// Escreve quem esta abrindo antes de abrir: se o plugin derrubar a mesa, na volta ele fica de fora.
struct Abrindo
{
    J::File f; Abrindo (const J::File& d, int uid, const J::String& nome) : f (arqAbrindo (d)) { f.replaceWithText (J::String (uid) + "\n" + nome); if (auto p = d.getChildFile ("abrindo"); p.existsAsFile()) p.setLastModificationTime (J::Time::getCurrentTime()); } ~Abrindo() { f.deleteFile(); }
};

struct Queda { J::int64 quando = 0; J::String fase, nome, modulo; std::set<int> uids; };      // fase: abrindo, tocando, travou, outra
inline std::vector<Queda> lerQuedas (const J::File& d, J::int64 agora = J::Time::currentTimeMillis(), J::int64 janela = 600000)      // so as dos ultimos 10 minutos
{
    std::vector<Queda> v; if (auto x = J::parseXML (arqQuedas (d))) for (auto* e : x->getChildIterator()) { Queda q; q.quando = e->getStringAttribute ("t").getLargeIntValue(); q.fase = e->getStringAttribute ("fase"); q.nome = e->getStringAttribute ("nome"); q.modulo = e->getStringAttribute ("modulo"); for (auto& s : J::StringArray::fromTokens (e->getStringAttribute ("uids"), false)) if (s.getIntValue() > 0) q.uids.insert (s.getIntValue()); if (agora - q.quando < janela) v.push_back (q); } return v;
}
inline void guardarQueda (const J::File& d, const Queda& q)
{
    auto v = lerQuedas (d, q.quando); v.push_back (q); J::XmlElement x ("QUEDAS"); for (auto& o : v) { auto* e = x.createNewChildElement ("QUEDA"); e->setAttribute ("t", J::String (o.quando)); e->setAttribute ("fase", o.fase); e->setAttribute ("nome", o.nome); if (o.modulo.isNotEmpty()) e->setAttribute ("modulo", o.modulo); J::StringArray s; for (int u : o.uids) s.add (J::String (u)); e->setAttribute ("uids", s.joinIntoString (" ")); } x.writeTo (arqQuedas (d));
}
// Dono do codigo que caiu: o primeiro arquivo de plugin na pilha. Pega tambem quem cai na tela, fora do processamento do som.
inline J::String moduloDaPilha (const J::String& t)
{
    for (auto& l : J::StringArray::fromLines (t)) { if (l.contains ("/System/")) continue; for (auto* e : { ".component/", ".vst3/", ".vst/" }) if (const int k = l.indexOf (e); k > 0) return l.substring (0, k).fromLastOccurrenceOf ("/", false, false); } return {};
}
// Caiu duas vezes dentro do codigo do mesmo arquivo de plugin, fora do som (na tela dele, por exemplo): fica de fora pelo nome do arquivo.
inline std::set<J::String> modulosRuins (const std::vector<Queda>& v) { std::map<J::String, int> n; std::set<J::String> s; for (auto& q : v) if (q.uids.empty() && q.modulo.isNotEmpty() && ++n[q.modulo] >= 2) s.insert (q.modulo); return s; }
// Quem fica de fora na volta: caiu ao abrir ou travou = na hora; estava tocando quando caiu = na segunda vez (pode ter sido coincidencia).
inline std::set<int> suspeitos (const std::vector<Queda>& v) { std::set<int> s; std::map<int, int> n; for (auto& q : v) for (int u : q.uids) { if (q.fase == "abrindo" || q.fase == "travou") s.insert (u); else if (++n[u] >= 2) s.insert (u); } return s; }
inline bool modoSeguro (const std::vector<Queda>& v) { return (int) v.size() >= 5 || ((int) v.size() >= 3 && suspeitos (v).empty()); }

// Queda: grava onde foi e sai na hora, sem esperar o relatorio do sistema. O vigia reabre em seguida.
inline int fdQueda = -1; inline char pilhaQueda[65536];
inline void aoCair (int s) { if (fdQueda >= 0) { const char* m = s == SIGSEGV ? "SIGSEGV\n" : s == SIGABRT ? "SIGABRT\n" : s == SIGBUS ? "SIGBUS\n" : "SINAL\n"; if (::write (fdQueda, m, std::strlen (m)) < 0) {} int u = 0; const auto eu = ::pthread_self(); for (int k = 0; k < motor::kMarcas; ++k) if (const int x = motor::marcas[k].load(); x > 0 && ::pthread_equal (motor::donos[k].load(), eu)) u = x; char t[24] = "PLUGIN "; int c = 7; char z[12]; int q = 0; do { z[q++] = (char) (48 + u % 10); u /= 10; } while (u && q < 11); while (q) t[c++] = z[--q]; t[c++] = 10; if (::write (fdQueda, t, (size_t) c) < 0) {} void* p[48]; const int n = ::backtrace (p, 48); for (int i = 0; i < n; ++i) { Dl_info d; if (::dladdr (p[i], &d) != 0 && d.dli_fname) { if (::write (fdQueda, d.dli_fname, std::strlen (d.dli_fname)) < 0 || ::write (fdQueda, "\n", 1) < 0) break; } } ::backtrace_symbols_fd (p, n, fdQueda); } ::_exit (128 + s); }
inline void ligarAviso (const J::File& d)
{
    auto f = d.getChildFile ("ultima-queda.txt"); if (f.getSize() > 0) f.copyFileTo (d.getChildFile ("queda-anterior.txt")); fdQueda = ::open (f.getFullPathName().toRawUTF8(), O_WRONLY | O_CREAT | O_TRUNC, 0600); void* p[2]; ::backtrace (p, 2);
    stack_t st {}; st.ss_sp = pilhaQueda; st.ss_size = sizeof (pilhaQueda); ::sigaltstack (&st, nullptr); struct sigaction a {}; a.sa_handler = aoCair; a.sa_flags = (int) (SA_ONSTACK | SA_RESETHAND); for (int s : { SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE, SIGTRAP }) ::sigaction (s, &a, nullptr);
}
inline void comecar (const J::File& d)               // antes de carregar qualquer plugin
{
    for (auto& f : d.findChildFiles (J::File::findFiles, false, "vivo-*")) if (::kill (f.getFileName().fromFirstOccurrenceOf ("-", false, false).getIntValue(), 0) != 0) f.deleteFile();
    arqAbrindo (d).deleteFile(); if (mapa().abrir (arqVivo (d, ::getpid()), true)) { for (auto& m : mapa().v->marca) m = 0; mapa().v->blocos = 0; motor::marcas = mapa().v->marca; blocos = &mapa().v->blocos; } arqMarca (d, ::getpid()).create(); ligarAviso (d);
}
inline void acabar (const J::File& d) { arqMarca (d, ::getpid()).deleteFile(); arqVivo (d, ::getpid()).deleteFile(); }

// Roda no processo do vigia. Devolve quantas quedas houve nos ultimos 10 minutos (0 = fechou normalmente).
inline int vigiar (const J::File& d, int pid)
{
    Mapa mp; auto marca = arqMarca (d, pid); int parado = 0; unsigned antes = 0; bool travou = false; Queda q;
    auto quem = [&] { std::set<int> s; if (mp.v) for (int k = 0; k <= motor::kAjudantes; ++k) if (const int u = mp.v->marca[k].load(); u > 0) s.insert (u); return s; };
    while (::kill (pid, 0) == 0)
    {
        J::Thread::sleep (100); if (! mp.v) mp.abrir (arqVivo (d, pid), false); if (! mp.v) continue;
        const auto b = mp.v->blocos.load(); auto s = quem(); if (b != antes || s.empty()) { antes = b; parado = 0; continue; }      // andou, ou parado fora de plugin (placa desligada): normal
        if (++parado >= 40 && marca.existsAsFile()) { travou = true; q.uids = s; ::kill (pid, SIGKILL); }                          // 4 s preso dentro de um plugin: nao volta sozinho
    }
    if (! marca.existsAsFile()) { arqVivo (d, pid).deleteFile(); return 0; }
    q.quando = J::Time::currentTimeMillis(); auto ab = arqAbrindo (d); if (travou) q.fase = "travou"; else if (ab.existsAsFile()) { q.fase = "abrindo"; auto l = J::StringArray::fromLines (ab.loadFileAsString()); q.nome = l[1]; if (l[0].getIntValue() > 0) q.uids = { l[0].getIntValue() }; } else if (d.getChildFile ("reabrir-pedido").existsAsFile()) q.fase = "tela"; else { q.uids = quem(); q.fase = q.uids.empty() ? "outra" : "tocando"; }
    if (auto f = d.getChildFile ("ultima-queda.txt"); ! travou && f.getSize() > 0 && q.quando - f.getLastModificationTime().toMilliseconds() < 30000)
    {
        const auto t = f.loadFileAsString(); q.modulo = moduloDaPilha (t);
        if (const int k = t.indexOf ("PLUGIN "); k >= 0 && q.fase != "abrindo" && q.fase != "tela") { const int u = t.substring (k + 7).getIntValue(); q.uids.clear(); if (u > 0) q.uids = { u }; q.fase = u > 0 ? "tocando" : "outra"; }      // o proprio programa disse em qual linha caiu: nao culpa quem so estava tocando ao lado
    } d.getChildFile ("reabrir-pedido").deleteFile();
    guardarQueda (d, q); ab.deleteFile(); marca.deleteFile(); mp.fechar(); arqVivo (d, pid).deleteFile(); return (int) lerQuedas (d).size();
}
}
