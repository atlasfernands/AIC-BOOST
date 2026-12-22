#pragma once
#include "engine.hpp"
namespace aic {
// Only conventional self-contained client profiles. Do not interpret opaque credential blocks.
inline string profileCheck(const string &source) {
    if (source.empty() || source.size() > 2 * MiB || source.find(char(0)) != string::npos)
        return "O perfil precisa ser um arquivo de texto de até 2 MiB.";
    static const set<string> plain = {"client",
                                      "remote",
                                      "proto",
                                      "dev",
                                      "nobind",
                                      "persist-key",
                                      "persist-tun",
                                      "resolv-retry",
                                      "connect-retry",
                                      "connect-retry-max",
                                      "connect-timeout",
                                      "remote-random",
                                      "remote-random-hostname",
                                      "float",
                                      "tun-mtu",
                                      "mssfix",
                                      "sndbuf",
                                      "rcvbuf",
                                      "auth",
                                      "cipher",
                                      "data-ciphers",
                                      "data-ciphers-fallback",
                                      "remote-cert-tls",
                                      "verify-x509-name",
                                      "tls-version-min",
                                      "tls-cipher",
                                      "tls-ciphersuites",
                                      "tls-client",
                                      "tls-timeout",
                                      "tls-exit",
                                      "key-direction",
                                      "auth-user-pass",
                                      "auth-nocache",
                                      "verb",
                                      "mute",
                                      "mute-replay-warnings",
                                      "ping",
                                      "ping-restart",
                                      "keepalive",
                                      "explicit-exit-notify",
                                      "redirect-gateway",
                                      "redirect-private",
                                      "dhcp-option",
                                      "pull",
                                      "route",
                                      "route-ipv6",
                                      "route-nopull",
                                      "route-metric",
                                      "block-outside-dns",
                                      "block-ipv6",
                                      "allow-compression",
                                      "fast-io",
                                      "passtos",
                                      "tcp-nodelay",
                                      "proto-force",
                                      "remote-random-hostname",
                                      "topology",
                                      "reneg-sec",
                                      "setenv",
                                      "tls-cert-profile",
                                      "auth-retry",
                                      "register-dns"};
    static const set<string> blocks = {"ca",        "cert",         "key",         "tls-auth",
                                       "tls-crypt", "tls-crypt-v2", "extra-certs", "pkcs12"};
    bool client = false, remote = false, tun = false, check = false, ca = false;
    set<string> seen;
    string block, line;
    istringstream stream(source);
    int index = 0;
    while (getline(stream, line)) {
        ++index;
        if (index == 1 && line.rfind("\xef\xbb\xbf", 0) == 0)
            line.erase(0, 3);
        if (line.size() > 24000 || (block.empty() && line.size() > 230))
            return "Linha extensa demais no perfil.";
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        for (unsigned char ch : line)
            if (ch < 32 && ch != 9)
                return "Formato binário ou controle inesperado.";
        auto pos = line.find_first_not_of(" \t");
        if (pos == string::npos)
            continue;
        line = line.substr(pos, line.find_last_not_of(" \t") - pos + 1);
        if (!block.empty()) {
            if (line.find("ENCRYPTED") != string::npos)
                return "O perfil solicita uma senha. Use um perfil para conexão por certificado sem "
                       "interação.";
            if (line == "</" + block + ">") {
                block.clear();
                continue;
            }
            if (line.find_first_of("<>") != string::npos)
                return "Bloco interno do perfil inválido.";
            continue;
        }
        if (line[0] == '#' || line[0] == ';')
            continue;
        if (line[0] == '<' && line.size() > 2 && line.back() == '>') {
            block = line.substr(1, line.size() - 2);
            if (!blocks.count(block) || !seen.insert(block).second)
                return "Bloco não suportado no perfil.";
            if (block == "ca" || block == "pkcs12")
                ca = true;
            continue;
        }
        if (line.size() > 230 || line.find_first_of("\\\"'<>") != string::npos)
            return "Use um perfil autocontido com parâmetros simples. Linha " + to_string(index) + ".";
        istringstream words(line);
        string cmd, arg, more, extra;
        words >> cmd >> arg >> more >> extra;
        if (!plain.count(cmd))
            return "Opção não suportada no perfil. Linha " + to_string(index) + ".";
        if (cmd == "setenv" && !(arg == "opt" && more == "block-outside-dns" && extra.empty()))
            return "Variáveis externas não são aceitas.";
        if (cmd == "auth-user-pass")
            return "Use um perfil de certificado sem solicitação de usuário ou senha.";
        if (cmd == "dev" && arg != "tun")
            return "O perfil deve ser do tipo TUN.";
        if (cmd == "remote-cert-tls" && arg != "server")
            return "Exija a identificação de servidor no perfil.";
        if (cmd == "tls-version-min" && arg != "1.2" && arg != "1.3")
            return "Use um perfil atualizado do provedor.";
        if (cmd == "allow-compression" && arg != "no")
            return "Use um perfil sem compressão.";
        if (cmd == "verb" && (!arg.empty() && (arg.size() != 1 || arg[0] < '0' || arg[0] > '4')))
            return "Use registro normal, nível de 0 a 4.";
        if (cmd == "tls-cert-profile" && arg != "preferred" && arg != "suiteb")
            return "Use um perfil recente do provedor.";
        if (cmd == "client")
            client = true;
        if (cmd == "remote" && !arg.empty())
            remote = true;
        if (cmd == "dev")
            tun = true;
        if (cmd == "remote-cert-tls")
            check = true;
    }
    if (!block.empty())
        return "Bloco não encerrado.";
    if (!client || !remote || !tun || !check || !ca || !seen.count("ca") || !seen.count("cert") ||
        !seen.count("key") || seen.count("pkcs12"))
        return "Escolha um perfil cliente TUN com servidor, CA, certificado, chave incorporada e "
               "remote-cert-tls server.";
    return {};
}
} // namespace aic
