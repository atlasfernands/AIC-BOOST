        const auto &a=m.autoMap;
        const auto &q = m.quick;
        bool missing = q.root.empty(), running = m.job == QuickWarm;
        bool available = free && !q.blocked && !missing;
        bool ready = available && (q.changes || !q.map.empty());
        text(28,91,317,40,"Point Blank",29,fg,1);
        text(29,134,478,24,a.enabled?"Catálogo local de cenas e texturas do jogo.":missing && q.blocked ? "A pasta será detectada quando o PB fechar." : missing ? "Localize a pasta que contém PointBlank.exe." : q.root.u8string(),14,muted);
        if(a.enabled){
            btn(MapTest,521,104,220,40,"Testar RAM",0,!a.held,14);
            btn(MapCSV,756,104,176,40,"Salvar CSV",0,a.log,14);
        }else{
        if(a.log)btn(MapCSV,354,104,155,40,"Salvar CSV",0,true,14);
        btn(QuickUndo,521,104,220,40,"Desfazer ajuste de vídeo",0,available && q.restore,14);
        btn(QuickFolder,756,104,176,40,"Trocar pasta",0,available,14);
        }
        box(28,175,904,161,16,0x10292D,0x225050);
        if(a.enabled){
            tag(52,193,"FASTMAP AUTOMÁTICO",accent,216);
            text(50,220,558,44,a.stage,25,fg,1);
            text(51,267,558,25,a.detail,14,muted);
            text(51,293,558,22,a.last,13,sub);
            btn(MapLog,625,216,281,73,"Histórico",1,true,19);
        }else{
        tag(52,193,"ANTES DE JOGAR",accent);
        string head = running ? "Preparando o mapa…" : q.blocked ? q.blocker :
            missing ? "Escolha a pasta do jogo" : q.done ? "Pronto para jogar" :
            !q.videoAvailable ? (q.map.empty() ? "Configure o vídeo no jogo" : "Prepare apenas o mapa") :
            !q.changes && q.map.empty() ? "Vídeo sem ajustes pendentes" : "Acelere sua próxima partida";
        text(50,220,543,44,head,25,fg,1);
        string hint = running ? "Aguarde a leitura antes de abrir o jogo." : q.blocked ?
            "O botão será liberado assim que o jogo e o launcher fecharem." :
            missing ? "Clique em Localizar jogo para começar." : q.done ? q.last :
            !q.videoAvailable ? "O vídeo está indisponível. Você ainda pode preparar um mapa." :
            !q.changes && !q.map.empty() ? "Vamos preparar o mapa e manter o vídeo atual." :
            !q.changes ? "Escolha um mapa para antecipar a leitura dos arquivos." :
            q.map.empty() ? "O perfil de vídeo ficará salvo até você desfazer." :
            "Um clique aplica o perfil de vídeo e prepara o mapa.";
        text(51,267,555,25,hint,14,muted);
        if (running) bar(52,306,515,double(m.progress->done.load())/max<U>(1,m.progress->total.load()),accent);
        else text(51,293,560,22,q.done && !q.blocked ? "Abra o jogo pelo launcher oficial." : "A meta de FPS e a frequência da tela serão mantidas.",13,sub);
        btn(running ? Cancel : QuickGo,625,216,281,73,
            running ? "Cancelar leitura" : q.blocked ? "Aguardar" : missing ? "Localizar jogo" : q.done && !q.map.empty() ? "Preparar de novo" : q.done ? "Aplicado" : "Acelerar",
            1,running || (!q.blocked && (missing ? free : ready)),22);
        }
        box(28,353,444,156);
        if(a.enabled){
            tag(49,368,"TEXTURAS NA RAM",accent,181);
            text(48,393,404,30,a.held?sizeText(a.held)+" fixados":a.ram?"Fixação automática":"Somente pré-leitura",19,fg,1);
            text(48,426,408,24,a.info,13,muted);
            btn(MapPin,48,457,404,36,a.ram?"Liberar RAM e desligar fixação":"Ativar fixação na RAM",a.ram?2:0,true,14);
        }else{
        tag(49,368,"VÍDEO",accent,125);
        text(48,393,404,30,q.resolution.empty() ? "Preferências do jogo" : q.resolution,19,fg,1);
        text(48,426,408,24,q.videoText.empty() ? "Selecione o jogo para conferir o perfil." : q.videoText,13,muted);
        btn(QuickSize,48,457,404,36,q.restore ? "Use Desfazer para trocar o perfil" : !q.videoAvailable ? "Vídeo indisponível" :
            q.reduced ? "Manter resolução original" :
            q.smaller.valid() ? "Reduzir para "+q.smaller.size()+" (menos nitidez)" : "Manter resolução",q.reduced ? 2 : 0,
            available && q.smaller.valid() && !q.restore,13);
        }
        box(488,353,444,156);
        tag(509,368,"FASTMAP",accent,145);
        if(a.enabled){
            text(508,393,406,30,"Leitura automática ligada",19,fg,1);
            text(508,426,405,24,"O vídeo e a posição da janela ficam como estão.",13,muted);
            btn(MapAuto,508,457,404,36,"Desligar FastMap Auto",2,true,14);
        }else{
            text(508,393,406,30,q.map.empty()?"Manual · sem mapa":"Manual · "+q.map,19,fg,1);
            text(508,426,405,24,"Auto prioriza texturas e tenta fixar até 64 MiB.",13,muted);
            btn(QuickMap,508,457,151,36,"Escolher mapa",0,available,13);
            btn(MapAuto,668,457,244,36,"Ativar FastMap Auto",1,free,14);
        }
        btn(PcFocus,28,521,444,42,m.pcFocus ? "Desligar foco no PB" : "Ligar foco no PB",m.pcFocus ? 2 : 0,free,15);
        text(28,567,444,24,m.focusPending ? "Restaurando prioridades…" :
            m.focusInGame ? "Prioridade reduzida em segundo plano." :
            m.pcFocus ? "Ativo quando o PB estiver em primeiro plano." :
            "Reduz a prioridade de tarefas de fundo na CPU e GPU.",13,m.focusPending ? orange : muted,0,1);
        btn(TrainingDot,488,521,444,42,m.centerDot?"Desligar ponto verde":"Ligar ponto verde",m.centerDot?2:0,m.live.enabled,15);
        text(488,567,444,24,"Centro da tela principal, independente do mapa.",13,muted,0,1);
