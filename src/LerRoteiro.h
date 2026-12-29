// Le o roteiro do culto de um PDF: acha as tabelas pela posicao das palavras e tira musica, tom e quem canta.
// O que nao da para saber (tom "A definir", quem canta "Eu") vira duvida, nunca chute.
#pragma once
#include <juce_core/juce_core.h>
#include <algorithm>
#include <array>
#include <vector>

namespace roteiro
{
namespace J = juce;
struct Palavra { J::String t; float x0, y0, x1, y1; int pag; float cy() const { return (y0 + y1) / 2; } float h() const { return y1 - y0; } };
struct Item { J::String nome, nota, hora, tomTxt, quemTxt; int tom = -1; double bpm = 0; std::vector<J::String> quem; J::StringArray duvida; bool musica = false; };
bool palavrasDoPdf (const J::File&, std::vector<Palavra>&, J::String& erro);      // Mac: PDFKit (LerPdf.mm). Linux, nos testes: pdftotext

inline J::String limpo (const J::String& s) { auto t = s.toLowerCase(); const char *a = "áàâãäéèêëíìîïóòôõöúùûüç", *b = "aaaaaeeeeiiiiooooouuuuc"; const auto A = J::String::fromUTF8 (a); return t.replaceCharacters (A, b); }
inline bool tem (const J::String& s, std::initializer_list<const char*> v) { const auto l = limpo (s); for (auto* k : v) if (l.contains (k)) return true; return false; }

// "G", "Em", "Sol maior", "Fá# menor", "Bb" -> 1 a 24 da mesa; -1 = nao e um tom
inline int lerTom (const J::String& s0)
{
    auto s = limpo (s0).trim().replace (J::String::fromUTF8 ("♯"), "#").replace (J::String::fromUTF8 ("♭"), "b").replace ("tom:", "").replace ("tom ", "").replace ("sustenido", "#").replace ("bemol", "b").trim(); if (s.isEmpty() || s.length() > 16) return -1; int n = -1, k = 0; const std::pair<const char*, int> pt[] { { "sol", 7 }, { "do", 0 }, { "re", 2 }, { "mi", 4 }, { "fa", 5 }, { "la", 9 }, { "si", 11 } }; for (auto [p, v] : pt) if (s.startsWith (p)) { n = v; k = (int) strlen (p); break; }
    if (n < 0) { const int l = J::String ("c d ef g a b").indexOfChar (s[0]); if (l < 0 || s[0] == ' ') return -1; n = l; k = 1; } auto r = s.substring (k).trimStart(); if (r[0] == '#') { ++n; r = r.substring (1); } else if (r[0] == 'b' && (r.length() == 1 || ! J::CharacterFunctions::isLetter (r[1]) || r[1] == 'm')) { --n; r = r.substring (1); } r = r.trim(); n = (n + 12) % 12;
    if (r.isEmpty() || r == "maior" || r == "major" || r == "maj" || r == "7m" || r == "+") return 1 + n; if (r == "m" || r == "menor" || r == "minor" || r == "min" || r == "-" || r == "m7") return 13 + n; return -1;
}
inline std::vector<J::String> lerQuem (const J::String& s) { std::vector<J::String> v; auto t = s; for (auto* p : { " e ", " E ", " & ", " + ", "/", ";", " com ", " | " }) t = t.replace (p, ","); for (auto& x : J::StringArray::fromTokens (t, ",", "")) if (const auto n = x.trim(); n.isNotEmpty()) v.push_back (n); return v; }
inline bool ehHora (const J::String& s) { const int i = s.indexOfChar (':'); return i > 0 && J::CharacterFunctions::isDigit (s[i - 1]) && J::CharacterFunctions::isDigit (s[i + 1]); }
inline int minutos (const J::String& s) { const int i = s.indexOfChar (':'); if (i < 0) return -1; int a = i; while (a > 0 && J::CharacterFunctions::isDigit (s[a - 1])) --a; return s.substring (a, i).getIntValue() * 60 + s.substring (i + 1, i + 3).getIntValue(); }

struct Tabela { J::StringArray cab; std::vector<J::StringArray> linhas; int pag = 0; float y = 0; int col (std::initializer_list<const char*> v) const { for (auto* k : v) for (int i = 0; i < cab.size(); ++i) if (limpo (cab[i]).contains (k)) return i; return -1; } };

inline std::vector<std::vector<Palavra>> emLinhas (std::vector<Palavra> p)
{
    std::sort (p.begin(), p.end(), [] (auto& a, auto& b) { return a.pag != b.pag ? a.pag < b.pag : a.cy() < b.cy(); }); std::vector<std::vector<Palavra>> l; for (auto& w : p) { if (l.empty() || l.back().back().pag != w.pag || std::abs (l.back().front().cy() - w.cy()) > std::min (l.back().front().h(), w.h()) * .45f) l.push_back ({}); l.back().push_back (w); } for (auto& q : l) std::sort (q.begin(), q.end(), [] (auto& a, auto& b) { return a.x0 < b.x0; }); return l;
}
inline J::String juntar (const std::vector<Palavra>& v) { J::String s; for (auto& l : emLinhas (v)) for (auto& w : l) s << (s.isEmpty() ? "" : " ") << w.t; return s.trim(); }
inline bool cabecalho (const std::vector<Palavra>& l) { int n = 0; for (auto* k : { "musica", "cancao", "louvor", "quem canta", "ministr", "vocal", "tonalidade", "tom", "etapa", "momento", "horario", "hora", "responsavel", "descricao", "duracao", "tecnica", "link", "bpm" }) { const auto s = " " + limpo (juntar (l)) + " "; if (J::String (k).length() <= 4 ? s.contains (" " + J::String (k) + " ") : s.contains (k)) ++n; } for (auto& w : l) if (ehHora (w.t)) return false; return n >= 3 || (n >= 2 && l.size() <= 5); }

inline std::vector<Tabela> tabelas (const std::vector<Palavra>& todas)
{
    std::vector<Tabela> r; const auto ls = emLinhas (todas); std::vector<size_t> cs; for (size_t i = 0; i < ls.size(); ++i) if (cabecalho (ls[i])) cs.push_back (i);
    for (size_t c = 0; c < cs.size(); ++c)
    {
        const auto& hd = ls[cs[c]]; const int pag = hd[0].pag; const float ini = hd[0].cy() + hd[0].h() * .5f, fim = c + 1 < cs.size() && ls[cs[c + 1]][0].pag == pag ? ls[cs[c + 1]][0].cy() - ls[cs[c + 1]][0].h() * .5f : 1e9f; std::vector<Palavra> corpo; for (auto& w : todas) if (w.pag == pag && w.cy() > ini && w.cy() < fim) corpo.push_back (w); if (corpo.empty()) continue;
        std::vector<float> hs; for (auto& w : hd) hs.push_back (w.h()); std::nth_element (hs.begin(), hs.begin() + (long) hs.size() / 2, hs.end()); float hm = hs[hs.size() / 2]; { std::vector<float> z; for (auto& w : corpo) z.push_back (w.h()); std::nth_element (z.begin(), z.begin() + (long) z.size() / 2, z.end()); hm = std::min (hm, z[z.size() / 2]); }
        // titulo da secao seguinte: letra maior, encostado na esquerda, sem virar linha da tabela. O que vem depois dele tambem nao e da tabela
        { const auto cl = emLinhas (corpo); float corta = 1e9f; for (auto& l : cl) if (l[0].h() > hm * 1.3f && l[0].x0 < hd[0].x0 + 30 && l.back().x1 < hd.back().x1 * .5f && ! J::CharacterFunctions::isDigit (l[0].t[0])) { bool so = true; for (auto& w : l) so &= w.h() > hm * 1.25f; if (so) { corta = l[0].cy() - 1; break; } } corpo.erase (std::remove_if (corpo.begin(), corpo.end(), [&] (auto& w) { return w.cy() > corta; }), corpo.end()); }
        // rodape: "Observacao: ..." e parecidos
        { const auto cl = emLinhas (corpo); for (auto& l : cl) if (limpo (l[0].t).startsWith ("obs") || limpo (l[0].t).startsWith ("nota:")) { const float y = l[0].cy() - 1; corpo.erase (std::remove_if (corpo.begin(), corpo.end(), [&] (auto& w) { return w.cy() > y; }), corpo.end()); break; } } if (corpo.empty()) continue;
        float hq = hm; { std::vector<float> z; for (auto& w : corpo) z.push_back (w.h()); std::nth_element (z.begin(), z.begin() + (long) z.size() / 4, z.end()); hq = std::min (hm, z[z.size() / 4]); }      // o PDFKit engorda a altura de linhas que se encostam
        // colunas: faixas da folha onde alguma linha escreve; o vazio entre elas separa
        std::vector<std::pair<float, float>> f; auto t2 = corpo; t2.insert (t2.end(), hd.begin(), hd.end()); std::sort (t2.begin(), t2.end(), [] (auto& a, auto& b) { return a.x0 < b.x0; }); for (auto& w : t2) if (f.empty() || w.x0 - f.back().second > hq * .75f) f.push_back ({ w.x0, w.x1 }); else f.back().second = std::max (f.back().second, w.x1);
        auto qual = [&] (const Palavra& w) { const float m = (w.x0 + w.x1) / 2; for (size_t i = 0; i < f.size(); ++i) if (m >= f[i].first - 1 && m <= f[i].second + 1) return (int) i; return 0; }; Tabela t; t.pag = pag; t.y = ini; { std::vector<std::vector<Palavra>> v (f.size()); for (auto& w : hd) v[(size_t) qual (w)].push_back (w); for (auto& x : v) t.cab.add (juntar (x)); }
        // linhas: cada celula da coluna guia puxa o que estiver mais perto dela na altura (celula com duas linhas fica centrada)
        int guia = t.col ({ "musica", "cancao", "etapa", "momento", "titulo" }); if (guia < 0) guia = 0; std::vector<Palavra> g; for (auto& w : corpo) if (qual (w) == guia) g.push_back (w); auto duas = [&] (float a, float b) { int n = 0; for (int k = 0; k < (int) f.size(); ++k) if (k != guia) { bool x = false, y = false; for (auto& w : corpo) if (qual (w) == k) { x |= std::abs (w.cy() - a) < hq * .35f; y |= std::abs (w.cy() - b) < hq * .35f; } n += x && y; } return n >= 2; };      // cada uma com os seus dados: sao duas linhas da tabela
        std::vector<float> ys; { float a = 0, b = -1e9f; int q = 0; for (auto& l : emLinhas (g)) { const float y = l[0].cy(); if (q && y - b < std::min (l[0].h(), hq * 1.2f) * 1.42f && ! duas (b, y)) { b = y; ys.back() = (a + b) / 2; ++q; } else { a = b = y; q = 1; ys.push_back (y); } } } if (ys.empty()) continue;      // nome comprido em duas linhas e um so
        std::vector<std::vector<std::vector<Palavra>>> cel (ys.size(), std::vector<std::vector<Palavra>> (f.size())); for (auto& w : corpo) { size_t k = 0; for (size_t i = 1; i < ys.size(); ++i) if (std::abs (ys[i] - w.cy()) < std::abs (ys[k] - w.cy())) k = i; float passo = 1e9f; if (k > 0) passo = std::min (passo, ys[k] - ys[k - 1]); if (k + 1 < ys.size()) passo = std::min (passo, ys[k + 1] - ys[k]); if (passo > 1e8f) passo = hm * 4; if (std::abs (ys[k] - w.cy()) < std::max (hm, passo * .8f)) cel[k][(size_t) qual (w)].push_back (w); }
        for (auto& l : cel) { J::StringArray s; for (auto& x : l) s.add (juntar (x)); t.linhas.push_back (s); } r.push_back (std::move (t));
    }
    return r;
}

inline std::vector<Item> entender (const std::vector<Palavra>& p)
{
    std::vector<Item> mus, r; const auto U = [] (const char* s) { return J::String::fromUTF8 (s); }; const auto ts = tabelas (p); const Tabela* cron = nullptr;
    for (auto& t : ts)
    {
        const int tm = t.col ({ "tonalidade", "tom" }), mu = t.col ({ "musica", "cancao", "titulo", "louvor" }), qu = t.col ({ "quem canta", "ministr", "vocal", "cant" }), ob = t.col ({ "observa", "obs", "nota", "tecnica" });
        if (mu >= 0 && (tm >= 0 || qu >= 0)) for (auto& l : t.linhas)
        {
            Item i; i.musica = true; i.nome = l[mu]; if (i.nome.isEmpty()) continue; if (tm >= 0) { i.tomTxt = l[tm]; i.tom = lerTom (l[tm]); if (i.tom < 0) i.duvida.add ("Tom: " + (l[tm].isEmpty() ? U ("não veio no PDF") : U ("o PDF diz “") + l[tm] + U ("”"))); } else i.duvida.add (U ("Tom: não veio no PDF"));
            if (qu >= 0) { i.quemTxt = l[qu]; i.quem = lerQuem (l[qu]); for (int k = 0; k < t.cab.size(); ++k) if (k != qu && tem (t.cab[k], { "back", "apoio" })) for (auto& b : lerQuem (l[k])) if (limpo (b) != "todos") i.quem.push_back (b); } const auto q0 = limpo (i.quemTxt).trim(); if (q0.isEmpty()) i.duvida.add (U ("Quem canta: não veio no PDF")); else if (q0 == "eu" || q0 == "todos" || q0 == "todas" || q0 == "a definir" || q0 == "?" || q0 == "banda" || q0 == "igreja") { i.quem.clear(); i.duvida.add (U ("Quem canta: o PDF diz “") + i.quemTxt + U ("”")); } else if (i.quem.size() > 3) { i.duvida.add (U ("Quem canta: são mais de três: ") + i.quemTxt); i.quem.resize (3); } if (ob >= 0) i.nota = l[ob]; if (const int bp = t.col ({ "bpm", "andamento" }); bp >= 0) { const double v = l[bp].retainCharacters ("0123456789.,").replace (",", ".").getDoubleValue(); if (v >= 30 && v <= 300) i.bpm = v; } mus.push_back (i);
        }
        else if (! cron && t.col ({ "horario", "hora", "inicio" }) >= 0) cron = &t;
    }
    if (mus.empty())      // sem tabela: linha solta com o tom escrito ("1. Tu Es Rei - Tom: G - Ana")
        for (auto& w : emLinhas (p))
        {
            auto s = juntar (w); const auto b = limpo (s); if (cabecalho (w)) continue; J::StringArray q; auto z = s; for (auto* k : { " – ", " — ", " - ", " | ", "\t", " • ", ";" }) z = z.replace (U (k), "\n"); for (auto& x : J::StringArray::fromLines (z)) if (x.trim().isNotEmpty()) q.add (x.trim()); if (q.size() < 2) { if (const int a1 = s.lastIndexOfChar ('('); a1 > 0 && s.endsWithChar (')')) { q.clear(); q.add (s.substring (0, a1).trim()); q.add (s.substring (a1 + 1, s.length() - 1)); } else continue; }
            Item i; i.musica = true; bool achou = false; for (int k = 1; k < q.size(); ++k) { auto x = q[k]; const auto lx = limpo (x); if (! achou && (lx.startsWith ("tom") || x.length() <= 5)) { const auto v = lx.startsWith ("tom") ? x.fromFirstOccurrenceOf (x.contains (":") ? ":" : " ", false, false).trim() : x; i.tomTxt = v; i.tom = lerTom (v); if (i.tom >= 0 || lx.startsWith ("tom")) { achou = true; if (i.tom < 0) i.duvida.add (U ("Tom: o PDF diz “") + v + U ("”")); continue; } } if (ehHora (x)) { i.nota = x; continue; } if (i.quem.empty()) { auto n = x; if (n.contains (":")) n = n.fromFirstOccurrenceOf (":", false, false).trim(); i.quemTxt = n; i.quem = lerQuem (n); if (i.quem.size() > 3) i.quem.resize (3); } else i.nota = (i.nota + " " + x).trim(); }
            if (! achou) continue; auto n = q[0]; int k = 0; while (J::CharacterFunctions::isDigit (n[k])) ++k; if (k > 0) n = n.substring (k).trimCharactersAtStart (" .)-").trim(); i.nome = n; const auto qz = limpo (i.quemTxt); if (qz.isEmpty()) i.duvida.add (U ("Quem canta: não veio no PDF")); else if (qz == "todos" || qz == "eu") { i.quem.clear(); i.duvida.add (U ("Quem canta: o PDF diz “") + i.quemTxt + U ("”")); } if (n.isNotEmpty()) mus.push_back (i);
        }
    if (cron)
    {
        const int et = std::max (0, cron->col ({ "etapa", "momento", "atividade", "programa" })), ho = cron->col ({ "horario", "hora", "inicio" }), re = cron->col ({ "responsavel", "quem" }), te = cron->col ({ "tecnica", "observa" }), de = cron->col ({ "descricao", "detalhe" }); bool pos = false; int fimCulto = 0; for (auto& l : cron->linhas) { const auto h = l[ho]; const int b = h.containsAnyOf ("-") || h.contains (U ("–")) ? minutos (h.fromLastOccurrenceOf (h.contains (U ("–")) ? U ("–") : J::String ("-"), false, false)) : -1; fimCulto = std::max (fimCulto, b); }
        for (auto& l : cron->linhas)
        {
            Item i; i.nome = l[et]; i.hora = l[ho]; if (i.nome.isEmpty()) continue; const auto sep = i.hora.contains (U ("–")) ? U ("–") : J::String ("-"); const int a = minutos (i.hora), b = i.hora.contains (sep) ? minutos (i.hora.fromLastOccurrenceOf (sep, false, false)) : -1; if (a >= 0 && b >= fimCulto && b - a >= 120 && cron->linhas.size() > 2) continue;      // "Producao 19:00-22:00": vale o culto inteiro, nao e um momento
            const auto quem = re >= 0 ? l[re] : J::String(); const bool lou = tem (i.nome, { "louvor", "adoracao", "musica" }); if (lou && ! mus.empty() && ! pos) { pos = true; auto m2 = mus; m2[0].nota = (i.hora + (quem.isNotEmpty() ? U (" · ") + quem : J::String()) + (m2[0].nota.isNotEmpty() ? U (" · ") + m2[0].nota : J::String())).trim(); for (auto& x : m2) { if (quem.isNotEmpty() && limpo (x.quemTxt).trim() == "eu") for (auto& d : x.duvida) if (d.startsWith ("Quem canta")) d << U (" (responsável do louvor: ") << quem << ")"; r.push_back (x); } continue; }
            J::StringArray n; n.add (i.hora); if (quem.isNotEmpty()) n.add (quem); auto vale = [] (const J::String& s) { return s.isNotEmpty() && s != "?" && s != "-" && s != J::String::fromUTF8 ("—"); }; if (te >= 0 && vale (l[te])) n.add (l[te]); else if (de >= 0 && vale (l[de])) n.add (l[de]); i.nota = n.joinIntoString (U (" · ")).substring (0, 160); r.push_back (i);
        }
        if (! pos) r.insert (r.end(), mus.begin(), mus.end());
    }
    else r = mus; return r;
}
}
