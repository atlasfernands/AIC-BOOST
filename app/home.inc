        const auto &q = m.quick;
        bool missing = q.root.empty(), running = m.job == QuickWarm;
        bool available = free && !q.blocked && !missing;
        bool ready = available && (q.changes || !q.map.empty());
        text(28,91,550,40,"Point Blank",29,fg,1);
        text(29,134,478,24,missing && q.blocked ? "A pasta será detectada quando o PB fechar." : missing ? "Localize a pasta que contém PointBlank.exe." : q.root.u8string(),14,muted);
        btn(QuickUndo,521,104,220,40,"Desfazer ajuste de vídeo",0,available && q.restore,14);
        btn(QuickFolder,756,104,176,40,"Trocar pasta",0,available,14);
        box(28,175,904,161,16,0x10292D,0x225050);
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
        box(28,353,444,156);
        tag(49,368,"VÍDEO",accent,125);
        text(48,393,404,30,q.resolution.empty() ? "Preferências do jogo" : q.resolution,19,fg,1);
        text(48,426,408,24,q.videoText.empty() ? "Selecione o jogo para conferir o perfil." : q.videoText,13,muted);
        btn(QuickSize,48,457,404,36,q.restore ? "Use Desfazer para trocar o perfil" : !q.videoAvailable ? "Vídeo indisponível" :
            q.reduced ? "Manter resolução original" :
            q.smaller.valid() ? "Reduzir para "+q.smaller.size()+" (menos nitidez)" : "Manter resolução",q.reduced ? 2 : 0,
            available && q.smaller.valid() && !q.restore,13);
        box(488,353,444,156);
        tag(509,368,"MAPA",accent,200);
        text(508,393,406,30,q.map.empty() ? "Somente vídeo" : q.map,19,fg,1);
        text(508,426,405,24,q.map.empty() ? "A preparação de arquivos está desligada." :
             "Antecipa a leitura de arquivos para a próxima partida.",13,muted);
        btn(QuickMap,508,457,404,36,"Escolher mapa",0,available,14);
        btn(PcFocus,28,521,444,42,m.pcFocus ? "Desligar foco no PB" : "Ligar foco no PB",m.pcFocus ? 2 : 0,free,15);
        text(28,567,444,24,m.focusPending ? "Restaurando prioridades…" :
            m.focusInGame ? "Prioridade reduzida em segundo plano." :
            m.pcFocus ? "Ativo quando o PB estiver em primeiro plano." :
            "Reduz a prioridade de tarefas de fundo na CPU e GPU.",13,m.focusPending ? orange : muted,0,1);
        btn(TrainingDot,488,521,444,42,m.centerDot ? "Desligar ponto central" : "Ligar ponto central",m.centerDot ? 2 : 0,free && (!q.blocked||m.centerDot),15);
        text(488,567,444,24,"Treino fora do PB. Desliga ao abrir o launcher.",13,muted,0,1);
