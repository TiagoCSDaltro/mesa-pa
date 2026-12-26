#include "Rede.h"
#include "BinaryData.h"
#include <arpa/inet.h>
#include <csignal>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <random>
#include <sys/socket.h>
#include <unistd.h>
namespace J = juce;

static std::array<unsigned char, 20> sha1 (std::string s)          // exigido pelo WebSocket; nao protege nada aqui
{
    std::uint32_t h[5] { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 }; const std::uint64_t bits = s.size() * 8; s += (char) 0x80; while (s.size() % 64 != 56) s += '\0'; for (int i = 7; i >= 0; --i) s += (char) (bits >> (i * 8));
    auto rot = [] (std::uint32_t x, int n) { return (x << n) | (x >> (32 - n)); };
    for (size_t b = 0; b < s.size(); b += 64)
    {
        std::uint32_t w[80]; for (int i = 0; i < 16; ++i) { w[i] = 0; for (int k = 0; k < 4; ++k) w[i] = w[i] << 8 | (unsigned char) s[b + (size_t) (i * 4 + k)]; } for (int i = 16; i < 80; ++i) w[i] = rot (w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        auto [a, c, d, e, f] = std::tuple { h[0], h[1], h[2], h[3], h[4] };
        for (int i = 0; i < 80; ++i) { const std::uint32_t q = i < 20 ? ((c & d) | (~c & e)) + 0x5A827999 : i < 40 ? (c ^ d ^ e) + 0x6ED9EBA1 : i < 60 ? ((c & d) | (c & e) | (d & e)) + 0x8F1BBCDC : (c ^ d ^ e) + 0xCA62C1D6, t = rot (a, 5) + q + f + w[i]; f = e; e = d; d = rot (c, 30); c = a; a = t; }
        h[0] += a; h[1] += c; h[2] += d; h[3] += e; h[4] += f;
    }
    std::array<unsigned char, 20> r; for (int i = 0; i < 20; ++i) r[(size_t) i] = (unsigned char) (h[i / 4] >> (24 - i % 4 * 8)); return r;
}
static void soltarNoExec (int fd) { fcntl (fd, F_SETFD, FD_CLOEXEC); fcntl (fd, F_SETFL, fcntl (fd, F_GETFL) | O_NONBLOCK); }     // o vigia e a busca de plugins nao herdam a porta
static bool daqui (std::uint32_t ip) { const auto a = ip >> 24, b = ip >> 16 & 255; return a == 10 || a == 127 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168) || (a == 169 && b == 254) || (a == 100 && b >= 64 && b < 128); }
static bool iguais (const J::String& a, const J::String& b) { if (a.length() != b.length() || a.isEmpty()) return false; int d = 0; for (int i = 0; i < a.length(); ++i) d |= (int) (a[i] ^ b[i]); return d == 0; }

J::String Rede::sorteio (int n, bool num) { std::random_device r; J::String s; const char* l = num ? "0123456789" : "abcdefghijkmnpqrstuvwxyz23456789"; const unsigned q = num ? 10 : 32; std::uniform_int_distribution<unsigned> d (0, q - 1); while (n--) s << J::String::charToString ((J::juce_wchar) l[d (r)]); return s; }

J::StringArray Rede::enderecos()
{
    J::StringArray v; ifaddrs* l = nullptr; if (getifaddrs (&l) == 0) { for (auto* i = l; i; i = i->ifa_next) if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_UP) && ! (i->ifa_flags & IFF_LOOPBACK)) { char b[64] {}; const auto a = ((sockaddr_in*) i->ifa_addr)->sin_addr; if (daqui (ntohl (a.s_addr)) && inet_ntop (AF_INET, &a, b, sizeof (b))) v.addIfNotAlreadyThere (b); } freeifaddrs (l); }
    auto peso = [] (const J::String& s) { return s.startsWith ("169.") ? 2 : s.startsWith ("100.") ? 1 : 0; }; std::stable_sort (v.strings.begin(), v.strings.end(), [&] (auto& a, auto& b) { return peso (a) < peso (b); });
    char h[256] {}; gethostname (h, 255); auto n = J::String::fromUTF8 (h).upToFirstOccurrenceOf (".", false, false); if (n.isNotEmpty()) v.add (n + ".local"); return v;
}

J::String Rede::ligar (int porta, J::String s, J::String c)
{
    desligar(); std::signal (SIGPIPE, SIG_IGN); senha = s; chave = c; ouve = socket (AF_INET, SOCK_STREAM, 0); if (ouve < 0) return "sem rede"; int um = 1; setsockopt (ouve, SOL_SOCKET, SO_REUSEADDR, &um, sizeof (um)); soltarNoExec (ouve);
    sockaddr_in a {}; a.sin_family = AF_INET; a.sin_port = htons ((std::uint16_t) porta); a.sin_addr.s_addr = INADDR_ANY;
    if (bind (ouve, (sockaddr*) &a, sizeof (a)) != 0 || listen (ouve, 16) != 0 || pipe (sino) != 0) { ::close (ouve); ouve = -1; return J::String::fromUTF8 ("a porta ") + J::String (porta) + J::String::fromUTF8 (" está em uso por outro programa"); }
    soltarNoExec (sino[0]); soltarNoExec (sino[1]); startThread (J::Thread::Priority::normal); return {};
}
void Rede::desligar()
{
    signalThreadShouldExit(); acordar(); stopThread (3000); cs.clear(); erros.clear(); for (int* f : { &ouve, &sino[0], &sino[1] }) if (*f >= 0) { ::close (*f); *f = -1; }
    std::lock_guard<std::mutex> g (trava); fila.clear(); saida.clear(); lista.clear();
}
void Rede::acordar() { if (sino[1] >= 0) { char c = 1; [[maybe_unused]] auto r = ::write (sino[1], &c, 1); } }
bool Rede::pegar (Pedido& p) { std::lock_guard<std::mutex> g (trava); if (fila.empty()) return false; p = std::move (fila.front()); fila.pop_front(); return true; }
void Rede::mandar (int c, const J::String& t) { { std::lock_guard<std::mutex> g (trava); if (lista.empty()) return; saida.push_back ({ c, t }); } acordar(); }
std::vector<Rede::Quem> Rede::clientes() const { std::lock_guard<std::mutex> g (trava); return lista; }

void Rede::quadro (Cliente& c, const char* d, size_t n, int tipo)
{ c.out += (char) (0x80 | tipo); if (n < 126) c.out += (char) n; else if (n < 65536) { c.out += (char) 126; c.out += (char) (n >> 8); c.out += (char) n; } else { c.out += (char) 127; for (int i = 7; i >= 0; --i) c.out += (char) ((std::uint64_t) n >> (i * 8)); } c.out.append (d, n); }

void Rede::run()
{
    while (! threadShouldExit())
    {
        std::vector<pollfd> ps { { ouve, POLLIN, 0 }, { sino[0], POLLIN, 0 } }; for (auto& c : cs) ps.push_back ({ c->fd, (short) (POLLIN | (c->out.empty() ? 0 : POLLOUT)), 0 });
        poll (ps.data(), (nfds_t) ps.size(), 500); if (threadShouldExit()) break; const auto t = J::Time::getMillisecondCounter(); char b[8192];
        if (ps[1].revents) while (::read (sino[0], b, sizeof (b)) > 0) {}
        for (size_t k = 0; k < cs.size(); ++k)
        {
            auto& c = *cs[k]; const auto e = ps[k + 2].revents; if (e & (POLLIN | POLLHUP | POLLERR)) for (int voltas = 0; voltas < 8; ++voltas) { const auto n = ::recv (c.fd, b, sizeof (b), 0); if (n > 0) { c.in.append (b, (size_t) n); c.visto = t; if (n < (long) sizeof (b)) break; } else { if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) { c.fim = true; c.out.clear(); } break; } }
            if (! c.fim && ! c.in.empty()) { if (c.ws) quadros (c); else http (c); }
        }
        std::vector<std::pair<int, J::String>> s; { std::lock_guard<std::mutex> g (trava); s.swap (saida); } if (vigia) if (auto x = vigia(); x.isNotEmpty()) s.push_back ({ 0, x });
        for (auto& [id, txt] : s) for (auto& c : cs) if (c->ws && c->entrou && ! c->fim && (id == 0 || id == c->id)) quadro (*c, txt.toRawUTF8(), txt.getNumBytesAsUTF8());
        for (auto& c : cs)
        {
            while (! c->out.empty()) { const auto n = ::send (c->fd, c->out.data(), c->out.size(), 0); if (n > 0) c->out.erase (0, (size_t) n); else { if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) { c->fim = true; c->out.clear(); } break; } }
            if (c->out.size() > 1500000 || t - c->visto > (c->ws ? (c->entrou ? 8000u : 180000u) : 6000u)) { c->fim = true; c->out.clear(); }      // aparelho sumiu ou nao da conta
        }
        cs.erase (std::remove_if (cs.begin(), cs.end(), [] (auto& c) { if (! c->fim || ! c->out.empty()) return false; ::close (c->fd); return true; }), cs.end());
        if (ps[0].revents) for (;;)
        {
            sockaddr_in a {}; socklen_t n = sizeof (a); const int f = accept (ouve, (sockaddr*) &a, &n); if (f < 0) break; if (cs.size() >= 24) { size_t v = cs.size(); for (size_t z = 0; z < cs.size(); ++z) if (! cs[z]->entrou && (v == cs.size() || cs[z]->t0 < cs[v]->t0)) v = z; if (v < cs.size()) { cs[v]->fim = true; cs[v]->out.clear(); } }      // quem nao deu a senha nao tira o lugar do iPad
            if (cs.size() >= 48 || ! daqui (ntohl (a.sin_addr.s_addr))) { ::close (f); continue; }
            soltarNoExec (f); int um = 1; setsockopt (f, IPPROTO_TCP, TCP_NODELAY, &um, sizeof (um)); auto c = std::make_unique<Cliente>(); c->fd = f; c->id = proximo++; c->t0 = c->visto = t; char q[64] {}; inet_ntop (AF_INET, &a.sin_addr, q, sizeof (q)); c->ip = q; cs.push_back (std::move (c));
        }
        std::lock_guard<std::mutex> g (trava); lista.clear(); for (auto& c : cs) if (c->entrou && ! c->fim) lista.push_back ({ c->id, c->ip });
    }
    for (auto& c : cs) ::close (c->fd);
}

void Rede::http (Cliente& c)
{
    const auto f = c.in.find ("\r\n\r\n"); if (f == std::string::npos) { if (c.in.size() > 8192) c.fim = true; return; }
    auto ls = J::StringArray::fromLines (J::String::fromUTF8 (c.in.data(), (int) f)); c.in.erase (0, f + 4); auto cab = [&] (const char* n) { for (int i = 1; i < ls.size(); ++i) if (ls[i].upToFirstOccurrenceOf (":", false, false).trim().equalsIgnoreCase (n)) return ls[i].fromFirstOccurrenceOf (":", false, false).trim(); return J::String(); };
    auto resp = [&] (const char* st, const char* tipo, const char* d, size_t n) { c.out += std::string ("HTTP/1.1 ") + st + "\r\nContent-Type: " + tipo + "\r\nContent-Length: " + std::to_string (n) + "\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n\r\n"; c.out.append (d, n); c.fim = true; };
    const auto host = cab ("Host"), nome = host.upToFirstOccurrenceOf (":", false, false), via = ls[0].fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf ("?", false, false);
    if (! ls[0].startsWith ("GET ") || ! (nome.containsOnly ("0123456789.") || nome.endsWithIgnoreCase (".local") || nome == "localhost")) { resp ("403 Forbidden", "text/plain", "", 0); return; }      // site de fora nao se passa pela mesa
    if (via == "/ws")
    {
        const auto k = cab ("Sec-WebSocket-Key"); if (k.isEmpty() || cab ("Origin") != "http://" + host) { resp ("403 Forbidden", "text/plain", "", 0); return; }
        const auto h = sha1 ((k + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").toStdString()); c.out += "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + J::Base64::toBase64 (h.data(), h.size()).toStdString() + "\r\n\r\n"; c.ws = true; if (! c.in.empty()) quadros (c); return;
    }
    if (via == "/") resp ("200 OK", "text/html; charset=utf-8", BinaryData::ipad_html, (size_t) BinaryData::ipad_htmlSize);
    else if (via == "/icone.png") resp ("200 OK", "image/png", BinaryData::icone_png, (size_t) BinaryData::icone_pngSize);
    else if (via == "/app.json") { const std::string j = R"({"name":"Rack Live","short_name":"Rack Live","start_url":"/","display":"fullscreen","background_color":"#0f1319","theme_color":"#0f1319","icons":[{"src":"/icone.png","sizes":"180x180","type":"image/png"}]})"; resp ("200 OK", "application/manifest+json", j.data(), j.size()); }
    else resp ("404 Not Found", "text/plain", "", 0);
}

void Rede::quadros (Cliente& c)
{
    while (! c.fim && c.in.size() >= 2)
    {
        const auto* p = (const unsigned char*) c.in.data(); const int tipo = p[0] & 15; size_t n = p[1] & 127, q = 2; if (! (p[0] & 128) || (p[0] & 0x70) || ! (p[1] & 128) || n == 127) { c.fim = true; return; }
        if (n == 126) { if (c.in.size() < 4) return; n = (size_t) p[2] << 8 | p[3]; q = 4; } if (n > 16384) { c.fim = true; return; } if (c.in.size() < q + 4 + n) return;
        std::string d (n, 0); for (size_t i = 0; i < n; ++i) d[i] = (char) (p[q + 4 + i] ^ p[q + i % 4]); c.in.erase (0, q + 4 + n);
        if (tipo == 8) { c.fim = true; return; } if (tipo == 9) quadro (c, d.data(), std::min<size_t> (d.size(), 125), 10); if (tipo == 1) mensagem (c, d);
    }
}
void Rede::mensagem (Cliente& c, const std::string& s)
{
    if (! J::CharPointer_UTF8::isValidString (s.data(), (int) s.size())) { c.fim = true; return; } auto v = J::JSON::parse (J::String::fromUTF8 (s.data(), (int) s.size())); const auto o = v["c"].toString(); if (o == "oi") { if (c.entrou) quadro (c, "{\"t\":\"oi\"}", 10); return; } if (o.isEmpty()) return;      // responde daqui mesmo: o iPad sabe se caiu a rede ou se o programa esta ocupado
    if (! c.entrou)
    {
        auto diz = [&] (const char* t) { quadro (c, t, std::strlen (t)); }; if (o != "entrar") return; auto& e = erros[c.ip]; const auto t = J::Time::getMillisecondCounter(); if (e.first >= 5 && t - e.second < 60000) { diz (R"({"t":"espera"})"); return; } if (e.first >= 5) e.first = 0;
        if (iguais (v["chave"].toString(), chave) || iguais (v["senha"].toString(), senha)) { e.first = 0; c.entrou = true; const auto r = "{\"t\":\"entrou\",\"chave\":\"" + chave + "\",\"id\":" + J::String (c.id) + "}"; quadro (c, r.toRawUTF8(), r.getNumBytesAsUTF8()); { std::lock_guard<std::mutex> g (trava); auto* d = new J::DynamicObject(); d->setProperty ("c", "novo"); lista.push_back ({ c.id, c.ip }); fila.push_back ({ c.id, J::var (d) }); } if (chegou) chegou(); return; }
        if (v["senha"].toString().isNotEmpty()) { ++e.first; e.second = t; diz (R"({"t":"errada"})"); } else diz (R"({"t":"senha"})"); return;
    }
    if (socorro && socorro (v)) return;
    { std::lock_guard<std::mutex> g (trava); if (fila.size() > 4000) return; fila.push_back ({ c.id, v }); } if (chegou) chegou();
}

std::vector<std::vector<bool>> fazerQr (const std::string& s)      // versoes 1 a 5, correcao L, um bloco so
{
    static const int dados[] { 0, 19, 34, 55, 80, 108 }, cor[] { 0, 7, 10, 15, 20, 26 }; int v = 1; while (v <= 5 && (int) s.size() + 2 > dados[v]) ++v; if (v > 5) return {}; const int N = 17 + 4 * v;
    std::vector<bool> bits; auto poe = [&] (int x, int n) { while (n--) bits.push_back (x >> n & 1); }; poe (4, 4); poe ((int) s.size(), 8); for (unsigned char c : s) poe (c, 8); poe (0, std::min (4, dados[v] * 8 - (int) bits.size())); while (bits.size() % 8) bits.push_back (false); for (int k = 0; (int) bits.size() < dados[v] * 8; ++k) poe (k % 2 ? 0x11 : 0xEC, 8);
    auto mul = [] (int a, int b) { int z = 0; for (int i = 7; i >= 0; --i) { z = (z << 1) ^ ((z >> 7) * 0x11D); z ^= (b >> i & 1) * a; } return z & 255; };
    const int ne = cor[v]; std::vector<int> g ((size_t) ne), r ((size_t) ne); g[(size_t) ne - 1] = 1; int raiz = 1; for (int i = 0; i < ne; ++i) { for (int j = 0; j < ne; ++j) { g[(size_t) j] = mul (g[(size_t) j], raiz); if (j + 1 < ne) g[(size_t) j] ^= g[(size_t) j + 1]; } raiz = mul (raiz, 2); }
    for (size_t i = 0; i < bits.size(); i += 8) { int b = 0; for (size_t k = 0; k < 8; ++k) b = b << 1 | bits[i + k]; const int f = b ^ r[0]; r.erase (r.begin()); r.push_back (0); for (int j = 0; j < ne; ++j) r[(size_t) j] ^= mul (g[(size_t) j], f); } for (int x : r) poe (x, 8);
    std::vector<std::vector<bool>> m ((size_t) N, std::vector<bool> ((size_t) N)), fx = m; auto por = [&] (int x, int y, bool on) { if (x >= 0 && y >= 0 && x < N && y < N) { m[(size_t) y][(size_t) x] = on; fx[(size_t) y][(size_t) x] = true; } };
    for (int i = 0; i < N; ++i) { por (6, i, i % 2 == 0); por (i, 6, i % 2 == 0); } for (auto [cx, cy] : { std::pair { 3, 3 }, { N - 4, 3 }, { 3, N - 4 } }) for (int y = -4; y <= 4; ++y) for (int x = -4; x <= 4; ++x) { const int d = std::max (std::abs (x), std::abs (y)); por (cx + x, cy + y, d != 2 && d != 4); }
    if (v > 1) for (int y = -2; y <= 2; ++y) for (int x = -2; x <= 2; ++x) por (N - 7 + x, N - 7 + y, std::max (std::abs (x), std::abs (y)) != 1);
    int f = 1 << 3, rem = f; for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537); f = (f << 10 | rem) ^ 0x5412; auto bit = [&] (int i) { return (f >> i & 1) != 0; };      // L, mascara 0
    for (int i = 0; i <= 5; ++i) por (8, i, bit (i)); por (8, 7, bit (6)); por (8, 8, bit (7)); por (7, 8, bit (8)); for (int i = 9; i < 15; ++i) por (14 - i, 8, bit (i)); for (int i = 0; i < 8; ++i) por (N - 1 - i, 8, bit (i)); for (int i = 8; i < 15; ++i) por (8, N - 15 + i, bit (i)); por (8, N - 8, true);
    size_t k = 0; for (int d = N - 1; d >= 1; d -= 2) { if (d == 6) d = 5; for (int z = 0; z < N; ++z) for (int j = 0; j < 2; ++j) { const int x = d - j, y = ((d + 1) & 2) == 0 ? N - 1 - z : z; if (fx[(size_t) y][(size_t) x]) continue; const bool b = k < bits.size() && bits[k]; ++k; m[(size_t) y][(size_t) x] = b != ((x + y) % 2 == 0); } }
    return m;
}
