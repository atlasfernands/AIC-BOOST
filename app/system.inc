        const auto& s=m.sys;
        bool edit=free&&!s.locked(),pin=s.mode==2;
        text(28,88,584,42,"Prioridade de processos",28,fg,1);
        text(29,131,650,24,"Ajustes temporários para aplicativos da sua sessão do Windows.",14,muted);
        if(!s.admin)btn(SysAdmin,693,97,239,42,s.child?"Ver administrador":"Modo administrador",0,edit||s.child,14);
        box(28,173,904,136);
        tag(49,188,"APLICATIVO",accent);
        btn(SysGame,48,214,221,44,"Point Blank",s.mode==0?2:0,edit,15);
        btn(SysFollow,280,214,224,44,"Janela ativa",s.mode==1?2:0,edit,15);
        btn(SysPin,515,214,395,44,pin&&s.pin?s.choice:"Escolher aplicativo…",pin?2:0,edit,15);
        text(49,268,860,25,pin?"A seleção vale para esta execução do aplicativo.":s.mode==1?
          "A prioridade acompanha a janela em primeiro plano e volta ao trocar de aplicativo.":
          "O ajuste só vale enquanto o Point Blank estiver em primeiro plano.",14,muted);
        box(28,323,427,253);
        tag(49,340,"AJUSTES",accent);
        btn(SysLevel,48,372,386,39,s.lower?"CPU · Abaixo do normal":"CPU · Acima do normal",0,edit&&pin,14);
        text(49,415,386,24,pin?"Clique para alternar a prioridade.":"Para reduzir a prioridade, escolha um aplicativo.",13,muted);
        btn(SysEnergy,48,447,386,39,s.energy?"Alto desempenho · ligado":"Alto desempenho · desligado",s.energy?2:0,edit,14);
        text(49,495,386,24,"O plano opcional exige alimentação externa.",13,muted);
        text(49,531,386,24,s.ac?"Na tomada":"Bateria ou alimentação desconhecida",14,s.ac?accent:muted,1);
        box(470,323,462,253,14,0x10272B,0x24504D);
        tag(491,340,s.pending?"RESTAURAÇÃO":s.active?"SESSÃO ATIVA":s.child?"ADMINISTRADOR":"SESSÃO",accent,200);
        btn(SysLog,795,333,117,32,"Histórico",0,!s.events.empty(),13);
        text(490,372,420,30,s.app,19,fg,1);
        text(490,408,420,24,s.cpu,14,muted);
        text(490,434,420,24,s.plan,14,muted);
        text(490,465,420,26,s.detail,13,s.pending?orange:sub);
        btn(SysToggle,491,504,420,51,s.child?"Ver painel de admin":s.pending?"Tentar restaurar":s.active?"Restaurar e parar":"Ativar sessão",s.active?2:1,s.locked()||(free&&(!pin||s.pin)),16);
