// Atualizacao pelo proprio programa. Nunca instala sozinho: so quando o tecnico manda.
#pragma once
#include "Mesa.h"
#include <juce_cryptography/juce_cryptography.h>
#include <unistd.h>

struct Atualizador : J::Thread
{
    enum Fase { parado, procurando, emDia, disponivel, baixando, pronto, erro };
    std::atomic<int> fase { parado }; std::atomic<float> quanto { 0 }; std::atomic<bool> manual { false };
    Atualizador() : Thread ("atualizador") {}
    ~Atualizador() override { stopThread (20000); }

    static J::String repo() { return MESA_REPO; }
    static J::String feed() { return J::SystemStats::getEnvironmentVariable ("MESA_FEED", "https://api.github.com/repos/" + repo() + "/releases/latest"); }
    static J::File base()     { return pastaDados().getChildFile ("atualizacao"); }
    static J::File novo()     { auto v = base().getChildFile ("nova").findChildFiles (J::File::findDirectories, false, "*.app"); return v.isEmpty() ? base().getChildFile ("nova/Rack Live.app") : v[0]; }      // aceita o nome antigo e o novo
    static J::File anterior() { return pastaDados().getChildFile ("versao-anterior/Mesa PA.app"); }

    J::String versao() const { const J::ScopedLock l (tr); return ver; }
    J::String notas() const  { const J::ScopedLock l (tr); return nota; }
    J::String motivo() const { const J::ScopedLock l (tr); return porque; }

    void procurar (bool pedido) { if (isThreadRunning()) return; manual = pedido; tarefa = 0; startThread (Priority::low); }
    void baixar()               { if (isThreadRunning() || fase != disponivel) return; tarefa = 1; startThread (Priority::low); }

    static bool maisNova (const J::String& a, const J::String& b)
    {
        auto x = J::StringArray::fromTokens (a.trimCharactersAtStart ("v"), ".", ""), y = J::StringArray::fromTokens (b.trimCharactersAtStart ("v"), ".", "");
        for (int i = 0; i < std::max (x.size(), y.size()); ++i) if (x[i].getIntValue() != y[i].getIntValue()) return x[i].getIntValue() > y[i].getIntValue();
        return false;
    }
    // Troca o programa depois que ele fechar; se a versao nova nao abrir em 40 s (3 min se ainda estiver carregando plugins), devolve a antiga.
    // "abrindo" e renovado a cada plugin: 2 minutos sem avancar = travou. Abrir em modo seguro nao conta como ter dado certo.
    static J::String roteiro()
    {
        return R"sh(#!/bin/bash
# $1 pid  $2 app instalado  $3 app novo  $4 pasta da anterior  $5 pasta de dados  $6 comando de abrir
for i in $(seq 300); do kill -0 "$1" 2>/dev/null || break; sleep 0.1; done
kill -0 "$1" 2>/dev/null && exit 1
ABRIR="${6:-/usr/bin/open -n}"
TMP="$2.novo"; rm -rf "$TMP"
cp -R "$3" "$TMP" || { rm -rf "$TMP"; $ABRIR "$2"; exit 1; }
mkdir -p "$4.t"; rm -rf "$4.t/Mesa PA.app"
mv "$2" "$4.t/Mesa PA.app" || { rm -rf "$TMP"; $ABRIR "$2"; exit 1; }
mv "$TMP" "$2" || { mv "$4.t/Mesa PA.app" "$2"; $ABRIR "$2"; exit 1; }
rm -f "$5/abriu-ok"; $ABRIR "$2"
for i in $(seq 9000); do [ -f "$5/abriu-ok" ] && { rm -rf "$4"; mv "$4.t" "$4"; exit 0; }; [ "$i" -gt "${ESPERA:-400}" ] && [ -z "$(find "$5/abrindo" -mmin -${PARADO:-2} 2>/dev/null)" ] && break; sleep 0.1; done
pkill -f "$2/Contents/MacOS/" ; sleep 0.5
rm -f "$5"/rodando-* "$5/abrindo"; rm -rf "$2"; mv "$4.t/Mesa PA.app" "$2"; touch "$5/voltou-versao"; $ABRIR "$2"
)sh";
    }
    // devolve vazio se deu certo; depois disso e so fechar o programa
    static J::String instalarAoFechar (const J::File& app)
    {
        const auto atual = J::File::getSpecialLocation (J::File::currentApplicationFile);
        if (atual.getFullPathName().contains ("AppTranslocation") || atual.getFullPathName().startsWith ("/Volumes/"))
            return J::String::fromUTF8 ("Arraste o Rack Live para a pasta Aplicativos e abra de lá para poder atualizar.");
        if (! app.exists()) return J::String::fromUTF8 ("Não encontrei a versão para instalar.");
        if (! atual.getParentDirectory().hasWriteAccess()) return J::String::fromUTF8 ("Sem permissão para trocar o programa nessa pasta.");
        auto s = base().getChildFile ("trocar.sh"); base().createDirectory(); if (! s.replaceWithText (roteiro(), false, false, "\n")) return J::String::fromUTF8 ("Não consegui preparar a troca.");
        auto origem = app; if (app == anterior()) { origem = base().getChildFile ("volta/Mesa PA.app"); origem.deleteRecursively(); origem.getParentDirectory().createDirectory(); if (! rodar ({ "/bin/cp", "-R", app.getFullPathName(), origem.getFullPathName() })) return "Falhou a copia."; }
        J::ChildProcess c;
        return c.start (J::StringArray { "/bin/bash", s.getFullPathName(), J::String (getpid()), atual.getFullPathName(), origem.getFullPathName(), anterior().getParentDirectory().getFullPathName(), pastaDados().getFullPathName() }, 0) ? (trocando() = true, J::String()) : J::String::fromUTF8 ("Não consegui iniciar a troca.");
    }
    static bool& trocando() { static bool b = false; return b; }
    // Quem veio da versao antiga pelo Atualizar fica com o arquivo "Mesa PA.app": ao fechar normalmente, ele passa a se chamar "Rack Live.app".
    static J::File nomeCerto (const J::File& a) { return a.getFileName() == "Mesa PA.app" ? a.getSiblingFile ("Rack Live.app") : J::File(); }
    static void acertarNome()
    {
       #if JUCE_MAC
        const auto a = J::File::getSpecialLocation (J::File::currentApplicationFile), n = nomeCerto (a); if (trocando() || n == J::File() || n.exists() || a.getFullPathName().contains ("AppTranslocation") || a.getFullPathName().startsWith ("/Volumes/") || ! a.getParentDirectory().hasWriteAccess()) return;
        J::ChildProcess c; c.start (J::StringArray { "/bin/bash", "-c", "for i in $(seq 100); do kill -0 \"$1\" 2>/dev/null || break; sleep 0.1; done; kill -0 \"$1\" 2>/dev/null && exit; [ -e \"$3\" ] || mv \"$2\" \"$3\"", "nome", J::String (getpid()), a.getFullPathName(), n.getFullPathName() }, 0);
       #endif
    }
    static bool rodar (const J::StringArray& a) { J::ChildProcess c; return c.start (a, 0) && c.waitForProcessToFinish (120000) && c.getExitCode() == 0; }

    void run() override { if (tarefa == 0) olhar(); else pegar(); }
private:
    void falhou (const char* t) { { const J::ScopedLock l (tr); porque = J::String::fromUTF8 (t); } fase = erro; }
    std::unique_ptr<J::InputStream> ler (const J::String& u) { int st = 0; auto s = J::URL (u).createInputStream (J::URL::InputStreamOptions (J::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (10000).withNumRedirectsToFollow (5).withStatusCode (&st).withExtraHeaders ("User-Agent: RackLive\r\nAccept: */*")); return st == 200 ? std::move (s) : nullptr; }
    void olhar()
    {
        fase = procurando; auto s = ler (feed()); if (! s) return falhou ("Não consegui consultar as atualizações. Confira a internet.");
        auto j = J::JSON::parse (s->readEntireStreamAsString()); const auto t = j["tag_name"].toString(); if (t.isEmpty()) return falhou ("Resposta inválida do servidor de atualizações.");
        if (! maisNova (t, VERSAO_APP)) { fase = emDia; return; }
        J::String u, h; if (auto* a = j["assets"].getArray()) for (auto& x : *a) if (x["name"].toString().endsWith (".zip")) { u = x["browser_download_url"].toString(); h = x["digest"].toString(); }
        if (u.isEmpty() || ! h.startsWith ("sha256:")) return falhou ("A versão nova está incompleta no servidor.");
        { const J::ScopedLock l (tr); ver = t.trimCharactersAtStart ("v"); nota = j["body"].toString(); url = u; soma = h.fromFirstOccurrenceOf (":", false, false); }
        fase = disponivel;
    }
    void pegar()
    {
        fase = baixando; quanto = 0; base().deleteRecursively(); base().createDirectory(); auto z = base().getChildFile ("nova.zip");
        {
            auto s = ler (url); if (! s) return falhou ("Não consegui baixar a atualização."); J::FileOutputStream o (z); if (o.failedToOpen()) return falhou ("Sem espaço ou permissão para baixar.");
            const auto total = s->getTotalLength(); J::HeapBlock<char> b (65536); J::int64 n = 0;
            for (;;) { if (threadShouldExit()) return; const int k = s->read (b, 65536); if (k <= 0) break; if (! o.write (b, (size_t) k)) return falhou ("Faltou espaço em disco."); n += k; if (total > 0) quanto = (float) n / (float) total; }
            o.flush();
        }
        if (! J::SHA256 (z).toHexString().equalsIgnoreCase (soma)) { z.deleteFile(); return falhou ("O arquivo chegou corrompido e foi descartado. Nada mudou."); }
       #if JUCE_MAC
        const bool ok = rodar ({ "/usr/bin/ditto", "-x", "-k", z.getFullPathName(), base().getChildFile ("nova").getFullPathName() }) && rodar ({ "/usr/bin/codesign", "--verify", "--deep", novo().getFullPathName() });
       #else
        const bool ok = J::ZipFile (z).uncompressTo (base().getChildFile ("nova")).wasOk();
       #endif
        z.deleteFile(); if (! ok || ! novo().getChildFile ("Contents/MacOS").isDirectory()) return falhou ("A atualização veio com defeito e foi descartada. Nada mudou.");
        fase = pronto;
    }
    J::CriticalSection tr; J::String ver, nota, porque, url, soma; int tarefa = 0;
};
