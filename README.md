# AIC Boost 0.7.2 · Windows x64

Abra **AIC-Boost-0.7.2-Setup-x64.exe** e confirme a instalação. O instalador offline cria atalhos no menu Iniciar e na área de trabalho. A pasta é **AIC Boost 0.7.2** em Arquivos de Programas. Feche o Boost anterior antes de abrir a nova versão. O desinstalador mantém as versões anteriores e os perfis do usuário.

## Primeiro uso do FastMap Auto

1. Abra o atalho **AIC Boost 0.7.2** normalmente e clique em **Ativar FastMap Auto**. Autorize o observador na mesma conta do Windows.
2. Se quiser testar o suporte à fixação antes da partida, use **Testar RAM**. Esse teste cria arquivos temporários do Boost, tenta fixar 1 MiB e libera as páginas.
3. Abra o PB pelo launcher oficial e deixe o Boost aberto. Entre na sala, carregue o mapa e volte ao lobby. O histórico e o CSV separam eventos observados, inferências e leituras do Boost.
4. Com o jogo em foco, abra os controles do contador com **Ctrl + Shift + F8** e clique em **Ligar ponto verde**. A mesma opção fica em **No jogo** e na tela inicial. O marcador de até 2 × 2 pixels fica no centro da janela do jogo e usa a mesma janela do contador; some quando o contador é ocultado ou o jogo perde foco. A opção começa desligada e não depende do FastMap. Tela cheia exclusiva pode ocultar o painel externo inteiro. Use onde permitido.

A leitura automática não altera o vídeo. O botão manual **Acelerar** mantém as opções de perfil de vídeo e de preparo antes de abrir o PB. O painel **Sistema** é opcional e usa permissões do Windows para ajustes temporários. O [guia instalado](app/LEIA-ME.txt) traz a sequência de restauração e o procedimento de remoção.

## Funcionamento e limites

O observador elevado usa ETW e filtra o PID do cliente confirmado na mesma conta e sessão. A janela principal só compara identificadores de pacotes locais em Pack. Não acessa o conteúdo da memória do cliente. O mapa depende de nomes compatíveis e de eventos de abertura disponíveis. O foco da janela, o cursor e as sequências de pacotes ajudam a estimar o lobby, o carregamento e a partida. Uma prévia pode corresponder a outro mapa.

O Auto tenta preparar primeiro as texturas e lê até 128 MiB por tentativa. O plano de NPort requer os oito arquivos com os tamanhos medidos. Se os tamanhos mudarem, o Auto descarta as faixas medidas e tenta uma seleção pelos pacotes locais compatíveis. O Boost tenta fixar até 64 MiB em mapeamentos próprios somente para leitura, conforme a RAM disponível e as permissões do Windows. A pré-leitura pode ocorrer sem fixação. O cliente pode já ter carregado o conteúdo quando o observador receber o evento.

Esta edição foi reconstruída sobre os fontes disponíveis da 0.6.2, com um novo painel de sistema. É independente da instalação 0.7.0. A integração com a VPN usa a instalação antiga se disponível. Nenhum driver, serviço permanente ou pacote do jogo é distribuído.

## Compilação do instalador

Na pasta app, com LLVM-MinGW para Windows x64 no PATH, Bash, Python 3 e g++ para os testes portáveis, execute

    bash build-release.sh
    bash validate.sh

O instalador fica em app/out/AIC-Boost-0.7.2-Setup-x64.exe. O script check-package.py confere o formato PE, as versões, o manifesto e a igualdade byte a byte dos nove arquivos embarcados. Os scripts legados de MSI não participam deste build. compilar.ps1 compila o aplicativo separadamente. No Windows, testar.ps1 compila e executa os testes locais com MinGW-w64. A opção -Local consulta uma instalação local com o jogo fechado.

## Validação de laboratório

- 114 verificações gerais, 6 do plano original e 28 do Auto passaram no Linux. O teste de leitura usou arquivos sintéticos e conferiu 43.011.967 bytes em 33 faixas de NPort.
- O teste de interface simulou 21 telas. Foram verificadas as áreas dos controles ativos e as ações dos novos painéis.
- A verificação estática confere os recursos embarcados no instalador. Veja [resultados](validacao/testes.txt) e [integridade do pacote](validacao/pacote.txt). O [CSV de exemplo](validacao/exemplo-sintetico.csv) contém somente dados simulados.
- O instalador não é assinado. Ainda faltam execução no Windows, teste da elevação, detecção de pacotes reais, fixação de RAM, abertura dos atalhos, restauração do painel Sistema e desinstalação. Não há ganho de FPS ou redução do tempo de entrada comprovados.

Para medir o efeito, compare várias entradas no mesmo mapa, com a mesma resolução, estado inicial do cache semelhante e o mesmo ponto de início e fim de medição. Registre separadamente o tempo até a primeira imagem e até a câmera responder. O CSV sozinho não mede esses tempos.
