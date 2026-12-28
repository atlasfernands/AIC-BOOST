// Compilar como programa de console. A janela abaixo fica oculta.
// Só --local consulta o jogo instalado, exclusivamente para leitura.
#define AIC_UI_TEST
#include "win.cpp"
#include <iostream>
using namespace aic;
static int tests=0;
static void expect(bool condition,const string &label){
    if(!condition)throw runtime_error(label+" | "+m.msg);
    cout<<"OK "<<label<<endl;
    ++tests;
}
static void renderUI(const wchar_t *file=nullptr){
    gp::Bitmap img(W,H,PixelFormat32bppPARGB);
    {
        gp::Graphics g(&img);
        g.Clear(color(bg));
        g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(gp::TextRenderingHintAntiAliasGridFit);
        Canvas c{g};
        draw(c,m);
    }
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    if(file && img.Save(file,&png,nullptr)!=gp::Ok)throw runtime_error("PNG");
}
static void clickTest(int id) {
    renderUI();
    if(!can(id))throw runtime_error("Botão inativo "+to_string(id)+" | "+m.msg);
    action(id);
    if(worker.joinable())complete();
}
static void runQA(bool local){
    Path sandbox=fs::current_path()/L"out"/(L"ensaio-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64()));
    if(!fs::create_directory(sandbox))throw runtime_error("Pasta de ensaio");
    stateDir=sandbox/L"Historico";
    fs::create_directory(stateDir);
    Path root=sandbox/L"Cliente";
    fs::create_directories(root/L"EnvSet");
    fs::create_directory(root/L"Pack");
    auto cfg=quickIni(root);
    const string original="[Graphics]\r\nScreenWidth = 1366\r\nScreenHeight = 768\r\nRefreshRate = 100\r\nTriLinearFilter = True\r\nFPSVal = 200\r\nFovValue = 80.000000\r\nVSync=False\r\n[Other]\r\nKey=keep\r\n";
    if(!newFile(root/L"PointBlank.exe","fixture")||!newFile(cfg,original)||
       !newFile(root/L"Pack"/L"Sala_Scene.i3Pack",string(2048,'S'))||
       !newFile(root/L"Pack"/L"Sala_Textures.i3Pack",string(4096,'T')))throw runtime_error("fixture");
    m.ram=memory();
    displayList();
    auto &q=m.quick;
    q.root=root;q.map="Sala";isolatedClient=&root;
    expect(quickRoot(root),"pasta isolada");
    expect(lighterMode({1366,768,100},{{1024,768,100},{1128,634,60},{1128,634,100},{1280,720,100}})==DisplayMode{1128,634,100},"modo de mesmo formato e Hz");
    expect(!lighterMode({1366,768,100},{{1024,768,100},{1128,634,60}}).valid(),"rejeita outra proporcao ou frequencia");
    quickPreview(true);
    renderUI();
    expect(can(QuickGo)&&can(QuickMap)&&!can(QuickUndo),"estado inicial com backup desativado");
    expect(!validMapName("..\\PB")&& !validMapName("")&& !validMapName("X/Y"),"nomes de mapa restritos");
    bool refused=false;
    try{prepareMap(root,"Sala",1);}catch(...){refused=true;}
    expect(refused,"limite insuficiente");
    bool smaller=q.reduced;
    DisplayMode next=quickVideo.target;
    if(smaller){
        clickTest(QuickSize);expect(!q.reduced&&q.changes==1,"manter resolucao");
        clickTest(QuickSize);expect(q.reduced&&q.changes==3,"reduzir resolucao");
    }
    q.map="NPort";
    clickTest(QuickGo);
    expect(m.warn&&!q.done&&readIniBytes(cfg)==original&&!q.restore,"mapa incompleto preserva o INI");
    q.map="Sala";
    clickTest(QuickGo);
    expect(q.done&&q.restore&&m.progress->done.load()==6144,"um clique aplica e prepara o mapa");
    renderUI();
    expect(can(QuickUndo)&&!can(QuickSize)&&can(QuickGo),"apos aplicar permite desfazer e repetir");
    string saved=readIniBytes(cfg);
    Settings check;
    check.parse(saved);
    expect(check.video()==next&&check.get("fpsval")=="200"&&check.get("fovvalue")=="80.000000"&&check.get("vsync")=="False"&&check.get("trilinearfilter")=="False"&&saved.find("Key=keep")!=string::npos,"video aplicado, FPS, FOV, VSync e outras secoes preservados");
    auto prior=recentVideoBackup(cfg);
    expect(readIniBytes(prior/L"original.ini")==original,"backup igual ao original");
    clickTest(QuickGo);
    expect(q.done&&!q.applied&&readIniBytes(cfg)==saved&&recentVideoBackup(cfg)==prior,"repetir nao reduz novamente nem duplica backup");
    clickTest(QuickUndo);
    expect(!q.restore&&readIniBytes(cfg)==original,"desfazer restaura byte a byte");
    q.map.clear();
    if(q.reduced)clickTest(QuickSize);
    clickTest(QuickGo);
    expect(q.restore&&q.done&&quickVideo.cfg.video()==DisplayMode{1366,768,100},"somente video preservando resolucao");
    string altered=readIniBytes(cfg);
    altered.replace(altered.find("Key=keep"),8,"Key=novo");
    ofstream(cfg,ios::binary|ios::trunc)<<altered;
    clickTest(QuickUndo);
    expect(!q.restore&&readIniBytes(cfg).find("Key=novo")!=string::npos,"desfazer respeita edicao alheia");
    if(q.reduced)clickTest(QuickSize);
    ofstream(cfg,ios::binary|ios::app)<<"Last=1\r\n";
    auto before=readIniBytes(cfg);
    clickTest(QuickGo);
    expect(m.warn&&before==readIniBytes(cfg)&&!q.restore,"mudanca entre previa e clique bloqueia gravacao");
    ofstream(cfg,ios::binary|ios::trunc)<<"invalid";
    quickPreview(true);renderUI();
    expect(!q.videoAvailable&&!can(QuickGo)&&!can(QuickUndo),"sem INI nao promete otimizacao");
    q.map="Sala";clickTest(QuickGo);
    expect(q.done&&readIniBytes(cfg)=="invalid","somente mapa");
    q.blocked=true;renderUI();expect(!can(QuickGo)&&!can(QuickUndo),"bloqueio do botao com jogo aberto");
    expect(!can(TrainingDot)&&can(PcFocus),"ponto bloqueado com PB aberto");
    q.blocked=false;
    clickTest(PcFocus);expect(m.pcFocus&&!m.focusInGame,"perfil armado sem jogo nao altera prioridade");
    clickTest(PcFocus);expect(!m.pcFocus&&!m.focusPending,"botao desliga perfil");
    const vector<AppProc> procs={{91,"PointBlank.exe",true},{92,"ZLauncher.exe",true},{93,"App.exe",true}};
    expect(playingPB(procs,91)&&!playingPB(procs,92)&&!playingPB(procs,93)&&!playingPB(procs,0),"foco so durante primeiro plano");
    expect(backgroundTask("SearchApp.exe")&&backgroundTask("Widgets.exe")&&
        !backgroundTask("PointBlank.exe")&&!backgroundTask("Explorer.exe")&&!backgroundTask("MsMpEng.exe")&&
        !backgroundTask("Discord.exe")&&!backgroundTask("GameBar.exe"),"lista fechada de tarefas");
    {
        DWORD pid=GetCurrentProcessId();
        auto h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_SET_INFORMATION|SYNCHRONIZE,FALSE,pid);
        FocusTask task(h);
        expect(h&&!eligibleHelper({pid,"SearchApp.exe",false},h),"recusa imagem com nome diferente");
        auto priorCpu=GetPriorityClass(h);
        GpuClass priorGpu{},during{},restored{};
        bool supported=readGpu(h,priorGpu);
        task.lower();
        auto lowered=GetPriorityClass(h);
        auto queried=readGpu(h,during);
        auto ok=task.restore();
        auto gpuBack=readGpu(h,restored);
        cout<<"CPU "<<priorCpu<<" -> "<<lowered<<" -> "<<GetPriorityClass(h)<<endl;
        cout<<"GPU "<<supported<<"/"<<int(priorGpu)<<" -> "<<queried<<"/"<<int(during)<<" -> "<<gpuBack<<"/"<<int(restored)<<endl;
        expect(ok&&GetPriorityClass(h)==priorCpu&&lowered==(priorCpu==NORMAL_PRIORITY_CLASS?BELOW_NORMAL_PRIORITY_CLASS:priorCpu),"CPU volta ao valor anterior");
        expect(!supported||(gpuBack&&restored==priorGpu),"GPU volta ao valor anterior");
        if(supported&&priorGpu==GpuClass::Normal&&queried&&during==GpuClass::BelowNormal)
            expect(true,"GPU reducao confirmada no processo isolado");
        if(priorCpu==NORMAL_PRIORITY_CLASS){
            task.lower();
            bool changed=SetPriorityClass(h,IDLE_PRIORITY_CLASS);
            bool kept=task.restore()&&GetPriorityClass(h)==IDLE_PRIORITY_CLASS;
            SetPriorityClass(h,priorCpu);
            expect(changed&&kept,"prioridade alterada por outro programa preservada");
        }
    }
    RECT rect{};
    expect(placeCenter(win,false)&&GetWindowRect(win,&rect)&&rect.left+rect.right==GetSystemMetrics(SM_CXSCREEN)&&
           rect.top+rect.bottom==GetSystemMetrics(SM_CYSCREEN),"centro exato da tela principal");
    isolatedClient=nullptr;
    if(local){
        m.quick={};
        if(!gameClosed()){
            quickPreview(true);renderUI(L"out/bloqueado.png");
            expect(q.blocked&&!can(TrainingDot)&&!can(QuickGo),"bloqueado sem ler os arquivos do jogo");
            cout<<tests<<" verificacoes concluidas."<<endl;
            return;
        }
        q.root=defaultGame();
        expect(q.root==Path(LR"(D:\Games\Zepetto\PointBlank)"),"D Games");
        m.msg=Model{}.msg;m.warn=false;
        displayList();quickPreview(true);
        renderUI(L"out/inicio.png");
        cout<<"PREVIA "<<q.resolution<<" / "<<q.videoText<<" / alteracoes "<<q.changes<<endl;
        auto all=availableMaps(q.root);
        int supported=0;
        for(auto &s:all)try{auto t=prepareMap(q.root,s,128*MiB);if(t.plan.bytes)++supported;}catch(...){}
        cout<<"MAPAS "<<supported<<"/"<<all.size()<<endl;
        expect(q.videoAvailable&&can(QuickGo)==!q.blocked,"preview com estado do launcher real");
        auto np=prepareMap(q.root,"NPort",budget(memory(),0));
        expect(np.plan.bytes==43011967&&np.plan.spans.size()==33&&np.plan.count==8,"plano NPort instalado");
        if(!gameClosed()){
            cout<<"PREPARO REAL ADIADO / "<<q.blocker<<endl;
            cout<<tests<<" verificacoes concluidas."<<endl;
            return;
        }
        auto bytes=readIniBytes(quickIni(q.root));
        quickStartMap(move(np));
        auto stats=result;
        complete();
        cout<<"LEITURA "<<q.last<<" "<<stats->res.bytes<<" bytes / "<<stats->res.sec<<" s"<<endl;
        expect(q.done&&bytes==readIniBytes(quickIni(q.root)),"leitura do NPort sem alterar INI");
    }
    cout<<tests<<" verificacoes concluidas."<<endl;
}
int main(int argc,char **argv){
    gp::GdiplusStartupInput gd;
    ULONG_PTR token=0;
    if(gp::GdiplusStartup(&token,&gd,nullptr)!=gp::Ok)return 2;
    win=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!win)return 3;
    int rc=0;
    try{runQA(argc==2&&string(argv[1])=="--local");}catch(const exception&e){cerr<<"FAIL "<<e.what()<<endl;rc=1;}
    if(worker.joinable())complete();
    DestroyWindow(win);
    gp::GdiplusShutdown(token);
    return rc;
}
