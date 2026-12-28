#pragma once
// Included inside aic after the Win32 dialog and job helpers.
static VideoState quickVideo;
static bool quickRoot(const Path &root) {
    error_code ec;
    return validRoot(root) && ordinary(root/L"PointBlank.exe") &&
           fs::is_regular_file(root/L"PointBlank.exe",ec) && !ec &&
           validRoot(root/L"Pack");
}
static Path quickIni(const Path &root) { return root/L"EnvSet"/L"env_settings.ini"; }
static Path defaultGame() {
    if (!stateDir.empty()) try {
        auto saved = readIniBytes(stateDir/L"pasta-acelerar.txt");
        if (saved.size()<2048 && saved.find(char(0))==string::npos) {
            Path dir=fs::u8path(saved);
            if (dir.lexically_normal()==dir && quickRoot(dir)) return dir;
        }
    } catch (...) {}
    Path games=LR"(D:\Games\Zepetto\PointBlank)";
    if (quickRoot(games)) return games;
    return {};
}
static void quickPreview(bool first=false) {
    auto &q=m.quick;
    q.blocked=!gameClosed(&q.blocker);
    q.changes=0;
    q.videoAvailable=false;
    q.restore=false;
    q.smaller={};
    q.videoText.clear();
    q.resolution.clear();
    quickVideo={};
    if(q.blocked) {
        q.resolution="Vídeo em uso";
        q.videoText="Feche o jogo e o launcher para conferir o vídeo.";
        return;
    }
    if (q.root.empty()) return;
    if (first && q.map=="NPort") {
        try { prepareMap(q.root,q.map,128*MiB); }
        catch(const exception &) { q.map.clear(); }
    }
    try {
        auto f=quickIni(q.root);
        checkPath(f);
        quickVideo.path=f;
        quickVideo.cfg.parse(readIniBytes(f));
        try { q.restore=ordinary(recentVideoBackup(f)/L"quick.txt"); } catch (...) {}
        quickVideo.modes=m.video.modes;
        auto original=quickVideo.cfg.video();
        auto modes=quickVideo.modes;
        if(!q.restore && quickVideo.cfg.has("refreshrate") && checkVideoMode(original)) {
            while((q.smaller=lighterMode(original,modes)).valid() && !checkVideoMode(q.smaller))
                modes.erase(remove(modes.begin(),modes.end(),q.smaller),modes.end());
        }
        if(first) q.reduced=true;
        q.reduced=q.reduced && !q.restore && q.smaller.valid();
        lightVideo(quickVideo,q.reduced ? q.smaller : DisplayMode{});
        auto changes=stagedGraphics(quickVideo);
        q.changes=q.restore ? 0 : changes.size();
        q.videoAvailable=true;
        q.resolution=q.reduced ? original.size()+"  →  "+q.smaller.size() : original.label();
        if(q.reduced) {
            double ratio=double(q.smaller.width)*q.smaller.height/(double(original.width)*original.height);
            q.videoText=num((1.-ratio)*100)+"% menos pixels a "+to_string(original.hz)+" Hz. Menos nitidez.";
        } else if(q.changes)
            q.videoText="Reduz filtros e efeitos. Mantém a resolução.";
        else q.videoText=q.restore ? "Há uma cópia do vídeo anterior para restaurar." : "Os filtros e efeitos já estão no perfil leve.";
    } catch (...) {
        quickVideo={};
        q.smaller={};q.reduced=false;q.restore=false;
        q.resolution="Vídeo indisponível";
        q.videoText="Configure o vídeo no jogo antes de aplicar.";
    }
}
static void quickFolder() {
    auto dir=chooseDir();
    if(dir.empty()) return;
    dir=dir.lexically_normal();
    if(dir.filename().empty())dir=dir.parent_path();
    if(low(dir.filename().u8string())=="pack"||low(dir.filename().u8string())=="envset")dir=dir.parent_path();
    if(!quickRoot(dir) && quickRoot(dir/L"Zepetto"/L"PointBlank"))dir=dir/L"Zepetto"/L"PointBlank";
    if(!quickRoot(dir) && quickRoot(dir/L"PointBlank"))dir=dir/L"PointBlank";
    if(!quickRoot(dir))throw runtime_error("Escolha a pasta que contém PointBlank.exe e Pack.");
    m.quick={};
    m.quick.root=dir;
    quickPreview(true);
    status("Pasta selecionada. Confira o perfil e clique em Acelerar.");
    if(!stateDir.empty())writeLocal(stateDir/L"pasta-acelerar.txt",dir.u8string());
}
static void quickChooseMap() {
    ModalGuard guard;
    auto names=availableMaps(m.quick.root);
    const U cap=budget(memory(),0);
    bool nport=false;
    names.erase(remove_if(names.begin(),names.end(),[&](const string &name){
        try {prepareMap(m.quick.root,name,cap);}
        catch(const exception &) {return true;}
        if(low(name)=="nport")nport=true;
        return false;
    }),names.end());
    HMENU main=CreatePopupMenu();
    if(!main)return;
    AppendMenuW(main,MF_STRING|(m.quick.map.empty()?MF_CHECKED:0),1,L"Somente vídeo");
    if(nport)AppendMenuW(main,MF_STRING|(m.quick.map=="NPort"?MF_CHECKED:0),2,L"NPort   (FastMap)");
    AppendMenuW(main,MF_SEPARATOR,0,nullptr);
    map<wchar_t,HMENU> groups;
    for(size_t i=0;i<names.size();++i){
        if(low(names[i])=="nport") continue;
        wchar_t letter=towupper((unsigned char)names[i][0]);
        auto &sub=groups[letter];
        if(!sub){
            sub=CreatePopupMenu();
            if(!sub)continue;
            AppendMenuW(main,MF_POPUP,(UINT_PTR)sub,wstring(1,letter).c_str());
        }
        AppendMenuW(sub,MF_STRING|(m.quick.map==names[i]?MF_CHECKED:0),i+3,wide(names[i]).c_str());
    }
    POINT pt{int(516*scale),int(495*scale)};
    ClientToScreen(win,&pt);
    UINT which=TrackPopupMenu(main,TPM_RETURNCMD|TPM_LEFTALIGN,pt.x,pt.y,0,win,nullptr);
    DestroyMenu(main);
    if(!which)return;
    if(which==1)m.quick.map.clear();
    else if(which==2)m.quick.map="NPort";
    else if(which-3<names.size())m.quick.map=names[which-3];
    m.quick.done=false;
    status(m.quick.map.empty()?"Apenas o perfil de vídeo será aplicado.":"Mapa selecionado. Clique em Acelerar antes de abrir o jogo.");
}
static void finishQuick(const Output &out) {
    auto &q=m.quick;
    string video=q.applied?"Vídeo ajustado. ":"";
    if(m.progress->stop || !out.error.empty() || out.res.pressure || out.res.errors ||
       !out.res.bytes || out.res.bytes!=m.progress->total.load()) {
        q.done=false;
        string reason=m.progress->stop?"Leitura cancelada.":!out.error.empty()?out.error:
                     out.res.pressure?"Memória insuficiente para o mapa.":"Mapa incompleto. Confira a pasta.";
        status(video+reason,true);
        return;
    }
    q.done=true;
    q.last=video+q.map+" preparado.";
    status("Preparo concluído. Abra o Point Blank pelo launcher oficial.");
}
static void quickStartMap(MapLoad load) {
    m.progress=make_shared<Progress>();
    m.progress->total=load.plan.bytes;
    result=make_shared<Output>();
    m.job=QuickWarm;
    try {
        worker=thread([p=m.progress,out=result,root=m.quick.root,load=move(load)](){
            try{
                out->res=warm(root,load.inv,load.plan,*p,[p](){
                    if(!gameClosed())p->stop=true;
                    return memory();
                });
            }catch(...){out->error="Não foi possível ler os arquivos do mapa.";}
            PostMessageW(win,Completed,0,0);
        });
    }catch(...){m.job=Idle;throw runtime_error("Não foi possível iniciar o preparo do mapa.");}
    status("Preparando o mapa. Aguarde antes de abrir o jogo.");
}
static void quickAction(int id) {
    auto &q=m.quick;
    try {
        if(m.locked()||exiting)return;
        if(!gameClosed(&q.blocker)){q.blocked=true;status("Feche o jogo e o launcher antes de aplicar.",true);return;}
        if(id==QuickFolder||q.root.empty()){quickFolder();return;}
        if(id==QuickMap){quickChooseMap();return;}
        if(id==QuickSize){
            q.reduced=!q.reduced;q.done=false;quickPreview();
            status(q.reduced?"O jogo usará a resolução indicada. Você poderá desfazer.":"Sua resolução será mantida.");
            return;
        }
        if(!quickRoot(q.root))throw runtime_error("Pasta do jogo indisponível. Use Trocar pasta.");
        bool undo=id==QuickUndo;
        q.done=false;
        q.applied=false;
        auto prior=quickVideo.cfg.raw;
        auto mode=quickVideo.target;
        displayList();
        quickPreview();
        if(q.blocked)return;
        if(!undo && (quickVideo.cfg.raw!=prior || !(quickVideo.target==mode))){
            status("O vídeo mudou. Confira os novos valores antes de aplicar.",true);return;
        }
        MapLoad load;
        if(!undo && !q.map.empty()){
            try {load=prepareMap(q.root,q.map,budget(memory(),0));}
            catch(const exception &e){
                status(q.changes?"Mapa indisponível. Para ajustar só o vídeo, use Escolher mapa → Somente vídeo.":e.what(),true);
                return;
            }
        }
        if(undo||q.changes){
            if(!quickVideo.loaded() || (undo && !q.restore))throw runtime_error("Não há um ajuste de vídeo disponível.");
            // Reuse the reviewed atomic write and field-wise undo, independent of unsaved manual edits.
            swap(m.video,quickVideo);
            bool committed=false;
            try {commitVideo(undo,nullptr,true,&committed);}
            catch(...){swap(m.video,quickVideo);throw;}
            swap(m.video,quickVideo);
            if(!committed){quickPreview();return;}
            if(m.video.path==quickVideo.path){m.video.cfg=quickVideo.cfg;m.video.reset();}
            q.applied=!undo;
            q.reduced=false;
            quickPreview(undo);
            if(undo){status("Vídeo restaurado. Os arquivos do mapa não foram modificados.");return;}
        }
        if(!q.map.empty())quickStartMap(move(load));
        else if(q.applied){q.done=true;q.last="Perfil de vídeo aplicado.";status("Vídeo salvo. Use Desfazer se preferir a imagem anterior.");}
        else status(q.videoAvailable?"Não há ajustes de vídeo pendentes.":"Configure o vídeo no jogo primeiro.");
    }catch(const exception &e){status(string(q.applied?"Vídeo aplicado. ":"")+e.what(),true);}
    catch(...){status("Confira o jogo e tente novamente.",true);}
}
