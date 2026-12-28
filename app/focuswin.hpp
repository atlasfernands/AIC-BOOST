#pragma once
// Win32, Windows 10+. No handle to the game is requested by this profile.
namespace aic {
enum class GpuClass:int { Idle, BelowNormal, Normal, AboveNormal, High, Realtime };
using ReadGpuClass=LONG (WINAPI *)(HANDLE,GpuClass*);
using SetGpuClass=LONG (WINAPI *)(HANDLE,GpuClass);
template<class Fn> static Fn gpuProc(const char* name) {
    auto mod=GetModuleHandleW(L"gdi32.dll");
    auto p=mod?GetProcAddress(mod,name):nullptr;
    Fn fn=nullptr;
    static_assert(sizeof(fn)==sizeof(p));
    memcpy(&fn,&p,sizeof(p));
    return fn;
}
static bool readGpu(HANDLE h,GpuClass& value) {
    static auto read=gpuProc<ReadGpuClass>("D3DKMTGetProcessSchedulingPriorityClass");
    return read && read(h,&value)==0;
}
static bool changeGpu(HANDLE h,GpuClass value) {
    static auto write=gpuProc<SetGpuClass>("D3DKMTSetProcessSchedulingPriorityClass");
    return write && write(h,value)==0;
}
static bool backgroundTask(const string &name) {
    static const set<string> names={"searchapp.exe","searchhost.exe","searchui.exe",
        "yourphone.exe","phoneexperiencehost.exe","widgets.exe","cortana.exe"};
    return names.count(low(name))!=0;
}
static bool eligibleHelper(const AppProc &p,HANDLE h) {
    if(!p.pid||!backgroundTask(p.name)||GetProcessId(h)!=p.pid)return false;
    wchar_t path[32768]{};
    DWORD length=DWORD(size(path));
    if(!QueryFullProcessImageNameW(h,0,path,&length))return false;
    Path file=path;
    if(low(file.filename().u8string())!=low(p.name))return false;
    static const auto sys=specialDir(FOLDERID_Windows);
    static const auto pf=specialDir(FOLDERID_ProgramFilesX64);
    return (!sys.empty()&&below(sys/L"SystemApps",file))||
           (!pf.empty()&&below(pf/L"WindowsApps",file));
}
// Keep the handle to the same process across Alt+Tab, never reopen a recycled PID.
struct FocusTask {
    HANDLE h=nullptr;
    bool cpu=false,gpu=false;
    explicit FocusTask(HANDLE process):h(process){}
    FocusTask(const FocusTask&)=delete;
    FocusTask& operator=(const FocusTask&)=delete;
    bool ended()const{return !h||WaitForSingleObject(h,0)==WAIT_OBJECT_0;}
    void lower(){
        if(ended())return;
        auto normal=GetPriorityClass(h)==NORMAL_PRIORITY_CLASS;
        GpuClass before{};
        bool normalGpu=readGpu(h,before)&&before==GpuClass::Normal;
        if(normal)cpu=SetPriorityClass(h,BELOW_NORMAL_PRIORITY_CLASS)!=FALSE;
        if(normalGpu){
            GpuClass after{};
            if(readGpu(h,after)){
                if(after==GpuClass::Normal)gpu=changeGpu(h,GpuClass::BelowNormal);
                else if(cpu&&after==GpuClass::BelowNormal)gpu=true;
            }
        }
    }
    bool restore(){
        if(ended()){cpu=gpu=false;return true;}
        if(cpu){
            DWORD current=GetPriorityClass(h);
            if(current && (current!=BELOW_NORMAL_PRIORITY_CLASS || SetPriorityClass(h,NORMAL_PRIORITY_CLASS)))
                cpu=false;
        }
        if(gpu){
            GpuClass current{};
            if(readGpu(h,current)&&(current!=GpuClass::BelowNormal||changeGpu(h,GpuClass::Normal)))gpu=false;
        }
        return !cpu&&!gpu;
    }
    ~FocusTask(){restore();if(h)CloseHandle(h);}
};
static map<DWORD,unique_ptr<FocusTask>> focusedTasks;
static bool releaseFocus(){
    m.focusInGame=false;m.focusPid=0;
    for(auto it=focusedTasks.begin();it!=focusedTasks.end();){
        if(it->second->restore())it=focusedTasks.erase(it);
        else ++it;
    }
    m.focusPending=!focusedTasks.empty();
    return !m.focusPending;
}
static bool playingPB(const vector<AppProc>& snapshot,DWORD front) {
    if(!front)return false;
    for(const auto &p:snapshot)if(p.pid==front)return gameName(p.name);
    return false;
}
static void focusTick() {
    if(!m.pcFocus||exiting||modal||m.busy()){
        if(!focusedTasks.empty()||m.focusInGame)releaseFocus();
        return;
    }
    DWORD front=foregroundPid();
    if(!front || front==GetCurrentProcessId() || !refreshApps() ||
       !playingPB(apps,front) || front!=foregroundPid()) {
        releaseFocus();
        return;
    }
    if(m.focusPending&&!releaseFocus())return;
    m.focusInGame=true;m.focusPid=front;
    for(auto it=focusedTasks.begin();it!=focusedTasks.end();){
        if(it->second->ended())it=focusedTasks.erase(it);
        else ++it;
    }
    auto consider=[&](const AppProc& p,bool self){
        if(!p.pid || p.pid==front || focusedTasks.count(p.pid) || (!self&&!backgroundTask(p.name)))return;
        auto task=make_unique<FocusTask>(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|
            PROCESS_SET_INFORMATION|SYNCHRONIZE,FALSE,p.pid));
        if(!task->h || (!self&&!eligibleHelper(p,task->h)) || foregroundPid()!=front)return;
        task->lower();
        if(task->cpu||task->gpu)focusedTasks.emplace(p.pid,move(task));
    };
    consider({GetCurrentProcessId(),"AIC",false},true);
    for(const auto &p:apps)consider(p,false);
}
static void focusToggle(){
    m.pcFocus=!m.pcFocus;
    if(!m.pcFocus){
        bool ok=releaseFocus();
        status(ok?"Foco desligado. As prioridades foram restauradas.":"O Windows ainda não restaurou tudo. Tentando de novo.",!ok);
    }else status("Mantenha o AIC aberto. Ao trocar de janela, as prioridades voltam ao normal.");
}
static HWND centerWindow=nullptr;
static LRESULT CALLBACK pointProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_NCHITTEST)return HTTRANSPARENT;
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(msg==WM_PAINT){
        PAINTSTRUCT ps{};
        HDC dc=BeginPaint(h,&ps);
        RECT rc{};GetClientRect(h,&rc);
        FillRect(dc,&rc,(HBRUSH)GetStockObject(WHITE_BRUSH));
        auto b=CreateSolidBrush(RGB(90,255,176));
        auto old=SelectObject(dc,b);
        Ellipse(dc,0,0,rc.right,rc.bottom);
        SelectObject(dc,old);DeleteObject(b);
        EndPaint(h,&ps);
        return 0;
    }
    if(msg==WM_DESTROY){m.centerDot=false;centerWindow=nullptr;return 0;}
    return DefWindowProcW(h,msg,w,l);
}
static bool placeCenter(HWND h,bool show){
    int w=GetSystemMetrics(SM_CXSCREEN),height=GetSystemMetrics(SM_CYSCREEN);
    int dw=6+(w&1),dh=6+(height&1);
    return h&&w>dw&&height>dh&&SetWindowPos(h,HWND_TOPMOST,(w-dw)/2,(height-dh)/2,dw,dh,
       SWP_NOACTIVATE|SWP_NOOWNERZORDER|(show?SWP_SHOWWINDOW:0));
}
static void closePoint(){
    m.centerDot=false;
    if(centerWindow)DestroyWindow(centerWindow);
}
static void checkPoint(){
    if(!m.centerDot)return;
    if(!gameClosed()){
        closePoint();
        status("Ponto desligado automaticamente. Use o treino fora do Point Blank.");
    }
}
static void pointToggle(){
    if(m.centerDot){closePoint();status("Ponto central desligado.");return;}
    if(!gameClosed()){status("O ponto de treino só funciona fora do PB.",true);return;}
    auto instance=GetModuleHandleW(nullptr);
    WNDCLASSW wc{};wc.lpfnWndProc=pointProc;wc.hInstance=instance;wc.lpszClassName=L"AIC_Centro_062";
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){
        status("Não foi possível criar o ponto de treino.",true);return;
    }
    centerWindow=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|
        WS_EX_TOPMOST,wc.lpszClassName,L"",WS_POPUP,0,0,6,6,nullptr,nullptr,instance,nullptr);
    if(!centerWindow||!SetLayeredWindowAttributes(centerWindow,RGB(255,255,255),255,LWA_COLORKEY)||
       !gameClosed()||!placeCenter(centerWindow,true)){
        closePoint();status("Ponto de treino indisponível.",true);return;
    }
    m.centerDot=true;
    status("Ponto no centro da tela principal. Ele se desliga ao abrir o PB ou o launcher.");
}
} // namespace aic
