# AIC Boost 0.7.3 · Windows x64

Abra **AIC-Boost-0.7.3-Setup-x64.exe** e confirme a instalação. O instalador offline cria atalhos no menu Iniciar e na área de trabalho. A pasta é **AIC Boost 0.7.3** em Arquivos de Programas. Feche o Boost anterior antes de abrir a nova versão. O desinstalador mantém as versões anteriores e os perfis do usuário.

## Primeiro uso do FastMap Auto

1. Feche as versões anteriores. Abra o atalho **AIC Boost 0.7.3**, clique em **Ligar FastMap** e autorize o Windows na mesma conta.
2. Abra o PB pelo launcher oficial, entre em um mapa e confira **O que o FastMap fez**. A tela diferencia aguardando, leitura em andamento, concluída, parcial, interrompida e falha. Ela mostra os bytes realmente lidos pelo Boost, não só os arquivos abertos pelo jogo.
3. A aba **Contador FPS** é separada. Com o jogo em foco, **Ctrl + Shift + F8** abre os controles do contador, inclusive **Ligar ponto verde**. Tela cheia exclusiva pode esconder a janela do contador; o ponto segue a visibilidade dela.

**Avançado** mantém os ajustes anteriores, o histórico, o CSV e o teste de RAM. Nenhum deles é necessário para começar. A 0.7.3 também corrige uma divergência da 0.7.2: o instalador criava a pasta nova, mas a autorização do observador ainda exigia a pasta 0.7.1. A pasta é agora compartilhada entre o código do instalador e o do FastMap.

## Funcionamento e limites

O observador elevado usa ETW e filtra o PID do cliente confirmado na mesma conta e sessão. A janela principal só compara identificadores de pacotes locais em Pack. Não acessa o conteúdo da memória do cliente. O mapa depende de nomes compatíveis e de eventos de abertura disponíveis. O foco da janela, o cursor e as sequências de pacotes ajudam a estimar o lobby, o carregamento e a partida. Uma prévia pode corresponder a outro mapa.

O Auto tenta preparar primeiro as texturas e lê até 128 MiB por tentativa. O plano de NPort requer os oito arquivos com os tamanhos medidos. Se os tamanhos mudarem, o Auto descarta as faixas medidas e tenta uma seleção pelos pacotes locais compatíveis. O Boost tenta fixar até 64 MiB em mapeamentos próprios somente para leitura, conforme a RAM disponível e as permissões do Windows. A pré-leitura pode ocorrer sem fixação. O cliente pode já ter carregado o conteúdo quando o observador receber o evento.

Esta edição foi reconstruída sobre os fontes disponíveis da 0.6.2, com um novo painel de sistema. É independente da instalação 0.7.0. A integração com a VPN usa a instalação antiga se disponível. Nenhum driver, serviço permanente ou pacote do jogo é distribuído.

## Compilação do instalador

Na pasta app, com LLVM-MinGW para Windows x64 no PATH, Bash, Python 3 e g++ para os testes portáveis, execute

    bash build-release.sh
    bash validate.sh

O instalador fica em app/out/AIC-Boost-0.7.3-Setup-x64.exe. O script check-package.py confere o formato PE, as versões, o manifesto e a igualdade byte a byte dos nove arquivos embarcados. Os scripts legados de MSI não participam deste build. compilar.ps1 compila o aplicativo separadamente. No Windows, testar.ps1 compila e executa os testes locais com MinGW-w64. A opção -Local consulta uma instalação local com o jogo fechado.

## Validação de laboratório

- 114 verificações gerais, 6 do plano original e 33 do Auto passaram no Linux. O teste de leitura usou arquivos sintéticos e conferiu 43.011.967 bytes em 33 faixas de NPort.
- O teste de interface simulou 21 telas. Foram verificadas as áreas dos controles ativos e as ações dos novos painéis.
- A verificação estática confere os recursos embarcados no instalador. Veja [resultados](validacao/testes.txt) e [integridade do pacote](validacao/pacote.txt). O [CSV de exemplo](validacao/exemplo-sintetico.csv) contém somente dados simulados.
- O instalador não é assinado. Ainda faltam execução no Windows, teste da elevação, detecção de pacotes reais, fixação de RAM, abertura dos atalhos, restauração do painel Sistema e desinstalação. Não há ganho de FPS ou redução do tempo de entrada comprovados.

Para medir o efeito, compare várias entradas no mesmo mapa, com a mesma resolução, estado inicial do cache semelhante e o mesmo ponto de início e fim de medição. Registre separadamente o tempo até a primeira imagem e até a câmera responder. O CSV sozinho não mede esses tempos.
