        using fm::ReadState;
        const auto &a=m.autoMap;
        const bool failed=!a.block.empty();
        text(28,92,904,44,"FastMap",30,fg,1);
        text(28,137,904,30,"Antecipação de leitura dos arquivos de mapa. Não muda vídeo, FPS ou rede.",15,muted);
        box(28,184,904,160,16,0x10292D,0x225050);
        tag(49,204,a.enabled ? "FASTMAP LIGADO" : "FASTMAP DESLIGADO",a.enabled?accent:muted,240);
        text(49,232,550,38,a.enabled ? a.stage : failed ? "FastMap não iniciou" : "Pronto para iniciar",24,fg,1);
        text(49,276,550,46,a.enabled ? a.detail : failed ? a.block :
             "Ligue, autorize o Windows e abra o PB pelo launcher.",15,failed?orange:muted);
        btn(MapAuto,630,227,280,66,a.enabled?"Desligar FastMap":"Ligar FastMap",a.enabled?2:1,a.enabled||free,21);
        box(28,362,904,218);
        tag(49,380,"O QUE O FASTMAP FEZ",accent,260);
        string result;
        switch(a.read){
            case ReadState::None: result="Ainda não leu nenhum arquivo de mapa";break;
            case ReadState::Reading: result="Lendo arquivos · "+a.map;break;
            case ReadState::Complete: result="Pré-leitura concluída · "+a.map;break;
            case ReadState::Partial: result="Leitura parcial · "+a.map;break;
            case ReadState::Cancelled: result="Leitura interrompida · "+a.map;break;
            case ReadState::Error: result="Falha de leitura · "+a.map;break;
            case ReadState::NoTexture: result="Texturas não reconhecidas · "+a.map;break;
        }
        text(49,407,860,38,result,23,fg,1);
        text(49,453,860,32,a.read==ReadState::None ?
             to_string(a.opened)+" aberturas de pacotes reconhecidas. Isso não conta como leitura do Boost." :
             sizeText(a.bytes)+" lidos"+(a.planned?" de "+sizeText(a.planned)+" previstos.":"."),15,muted);
        text(49,492,855,40,"Bytes lidos não provam que o mapa carregou mais rápido.",14,muted);
