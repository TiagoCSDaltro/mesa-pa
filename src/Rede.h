// Servidor da rede local para iPad e celular. Uma linha de execucao so dele: nunca fala com a do audio nem espera por ela.
#pragma once
#include <juce_core/juce_core.h>
#include <deque>
#include <functional>
#include <mutex>
class Rede : juce::Thread
{
public:
    struct Pedido { int cliente; juce::var dados; }; struct Quem { int id; juce::String ip; };
    std::function<void()> chegou;                                   // chamado na linha da rede: so avise a tela
    std::function<juce::String()> vigia; std::function<bool (const juce::var&)> socorro;      // tambem na linha da rede: a tela travou? o que ainda da para fazer daqui
    Rede() : Thread ("Rede do Rack Live") {} ~Rede() override { desligar(); }
    juce::String ligar (int porta, juce::String senha, juce::String chave);      // vazio = certo; senao, o motivo
    void desligar(); bool ligada() const { return isThreadRunning(); }
    bool pegar (Pedido&); void mandar (int cliente, const juce::String&);       // cliente 0 = todos os que entraram
    std::vector<Quem> clientes() const; static juce::StringArray enderecos();     // IPs deste Mac e o nome .local
    static juce::String sorteio (int letras, bool soNumeros);
private:
    struct Cliente { int fd = -1, id = 0; juce::String ip; std::string in, out; bool ws = false, entrou = false, fim = false; juce::uint32 t0 = 0, visto = 0; };
    void run() override; void http (Cliente&); void quadros (Cliente&); void mensagem (Cliente&, const std::string&); void acordar(); static void quadro (Cliente&, const char*, size_t, int tipo = 1);
    int ouve = -1, sino[2] { -1, -1 }, proximo = 1; juce::String senha, chave; std::vector<std::unique_ptr<Cliente>> cs; std::map<juce::String, std::pair<int, juce::uint32>> erros;
    mutable std::mutex trava; std::deque<Pedido> fila; std::vector<std::pair<int, juce::String>> saida; std::vector<Quem> lista;
};
// QR pequeno (ate 106 letras), para abrir o endereco com a camera
std::vector<std::vector<bool>> fazerQr (const std::string&);
