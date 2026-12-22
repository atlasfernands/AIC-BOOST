# AIC Boost 0.6.0 — FastMap Edition

Utilitário experimental para Windows x64, escrito em C++17/Win32. Inclui monitor de FPS por ETW, painel de desempenho, diagnóstico de rede, preparação por pré-leitura de arquivos e cliente VPN separado.

A pré-leitura utiliza o cache de arquivos do sistema operacional; o ganho de carregamento no jogo não foi comprovado. O programa não injeta código, não lê/escreve a memória do jogo e não altera o executável do jogo. Consulte as regras da publicadora antes de usar ferramentas externas.

## Fontes e compilação

- `app/`: código do painel, VPN, FastMap, recursos de interface, testes e scripts de empacotamento.
- `terceiros/`: cabeçalhos e avisos de licenças de terceiros.

Para compilar o painel e o cliente VPN, use Linux x64, MinGW-w64 POSIX x64 e binutils-mingw-w64-x86-64:

```sh
bash app/build.sh
```

Para reconstruir o MSI completo, obtenha também os arquivos de fontes originais do OpenVPN 2.6.24 (incluindo o snapshot da tag) e OpenSSL 3.5.10. Coloque-os em `terceiros/` com os nomes `ovpn.tar.gz`, `ovpn-snapshot.tar.gz` e `ssl.tar.gz`, respectivamente. O script `app/build_vpn.sh` verifica as somas esperadas e obtém o Wintun oficial. Consulte as licenças próprias de cada dependência.

- [OpenVPN](https://github.com/OpenVPN/openvpn/releases/tag/v2.6.24)
- [OpenSSL](https://github.com/openssl/openssl/releases/tag/openssl-3.5.10)
- [Wintun](https://www.wintun.net/)

```sh
(cd terceiros && bash ../app/build_vpn.sh)
python3 app/package.py terceiros stage AIC-Boost-0.6.0-Windows-x64.msi
```

Os testes de lógica podem ser executados em Linux, sem executar o jogo:

```sh
g++ -std=c++17 -O2 app/test.cpp -o /tmp/aic-boost-test
/tmp/aic-boost-test
g++ -std=c++17 -O2 app/test_fastmap.cpp -o /tmp/aic-fastmap-test
/tmp/aic-fastmap-test
```

Esta publicação preserva os fontes da versão, não um instalador validado. Dependências de terceiros volumosas, capturas e evidências de investigação, executáveis e dados locais estão fora do repositório.
