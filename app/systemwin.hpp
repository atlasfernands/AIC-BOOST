#pragma once
#include "autowin.hpp"
namespace aic::sysctrl {
static auto& s=m.sys;
static fm::Handle current,picked,child;
static DWORD last=0,original=0,ours=0;
static GUID before{};
static bool ownPlan=false,blocked=false;
static constexpr auto backup=L"Software\\AIC\\Boost\\Sistema071";
static void note(string line){s.detail=line;fm::note(s.events,line);}
static bool allowed(HANDLE h,string& name){
 if(!h||GetCurrentProcessId()==GetProcessId(h)||!fm::mine(h))return false;
 BOOL critical=TRUE;PROCESS_PROTECTION_LEVEL_INFORMATION level{};
 if(!IsProcessCritical(h,&critical)||critical||
    !GetProcessInformation(h,ProcessProtectionLevelInfo,&level,sizeof(level))||level.ProtectionLevel!=PROTECTION_LEVEL_NONE)return false;
 auto file=fm::exe(h);
 static const Path system=specialDir(FOLDERID_Windows);
 if(system.empty()||!file.is_absolute()||below(system,file)||GetDriveTypeW(file.root_path().c_str())!=DRIVE_FIXED)return false;
 name=file.filename().u8string();auto n=low(name);
 return !n.empty()&&n!="aic-boost.exe"&&n!="aic-vpn.exe"&&n!="cb.exe"&&!isLauncher(n)&&!backgroundTask(n);
}
static bool restoreCPU(){
 if(current.alive()&&ours){
  DWORD now=GetPriorityClass(current.h);if(!now)return false;
  if(now==ours){
   if(!SetPriorityClass(current.h,original)||GetPriorityClass(current.h)!=original)return false;
   note("Prioridade anterior restaurada.");
  }else note("Alteração externa preservada.");
 }
 current.reset();original=ours=0;s.cpu="Sem alteração";s.app="Nenhum aplicativo";return true;
}
static bool restorePlan(){
 if(!ownPlan)return true;
 GUID now{};if(!currentScheme(now))return false;
 if(now==highPlan&&(PowerSetActiveScheme(nullptr,&before)||!currentScheme(now)||now!=before))return false;
 RegDeleteKeyValueW(HKEY_CURRENT_USER,backup,L"Anterior");ownPlan=false;
 s.plan=now==before?"Plano de energia restaurado":"Alteração externa preservada";note(s.plan);return true;
}
static void recover(){
 DWORD n=sizeof(before);GUID now{};
 if(RegGetValueW(HKEY_CURRENT_USER,backup,L"Anterior",RRF_RT_REG_BINARY,nullptr,&before,&n)||n!=sizeof(before)||!currentScheme(now))return;
 if(now==highPlan&&before!=now&&alert(L"A última sessão do Sistema foi interrompida. Restaurar o plano de energia anterior?",MB_YESNO|MB_ICONQUESTION)==IDYES){
  ownPlan=true;s.pending=!restorePlan();
 }else RegDeleteKeyValueW(HKEY_CURRENT_USER,backup,L"Anterior");
}
static void energy(){
 if(!s.energy||blocked||!s.ac||!current.alive()||!ours)return;
 GUID now{};
 if(!currentScheme(now))return;
 if(ownPlan){
  if(now!=highPlan){blocked=true;restorePlan();}
  return;
 }
 if(now==highPlan){s.plan="Alto desempenho já estava ativo";blocked=true;return;}
 before=now;
 if(RegSetKeyValueW(HKEY_CURRENT_USER,backup,L"Anterior",REG_BINARY,&before,sizeof(before))||
    !currentScheme(now)||now!=before||PowerSetActiveScheme(nullptr,&highPlan)){
  blocked=true;s.plan="Alto desempenho indisponível";note(s.plan);
  RegDeleteKeyValueW(HKEY_CURRENT_USER,backup,L"Anterior");return;
 }
 ownPlan=true;
 if(!currentScheme(now)||now!=highPlan){blocked=true;s.plan="Plano sem confirmação";restorePlan();return;}
 s.plan="Alto desempenho temporário";note(s.plan);
}
static bool restore(){
 bool cpu=restoreCPU(),power=restorePlan();
 s.pending=!(cpu&&power);
 if(s.pending){s.active=false;s.detail="O Windows não confirmou a restauração.";}
 return !s.pending;
}
static void stop(){
 s.active=false;last=0;
 if(restore())s.detail="Sessão encerrada.";
}
static void adjust(DWORD pid){
 fm::Handle proc(fm::inspect(pid,true));string name;
 if(!proc.alive()||!allowed(proc.h,name)||(s.mode!=2&&foregroundPid()!=pid)||
   (s.mode==2&&(!picked.alive()||GetProcessId(picked.h)!=pid))){
  s.detail="Aplicativo indisponível ou protegido.";return;
 }
 if(!s.mode&&!fm::isGame(name)){s.detail="Aguardando o PB em primeiro plano.";return;}
 DWORD prev=GetPriorityClass(proc.h);
 if(prev!=NORMAL_PRIORITY_CLASS){s.detail="Prioridade atual preservada.";return;}
 DWORD next=s.lower?BELOW_NORMAL_PRIORITY_CLASS:ABOVE_NORMAL_PRIORITY_CLASS;
 if(!SetPriorityClass(proc.h,next)){note("O Windows recusou a alteração.");return;}
 original=prev;ours=next;current.reset(proc.take());s.app=name+" · "+to_string(pid);
 if(GetPriorityClass(current.h)!=ours){stop();return;}
 s.cpu=s.lower?"CPU · Abaixo do normal":"CPU · Acima do normal";note(s.app+" · "+s.cpu);
}
static void tick(){
 if(exiting)return;
 if(s.admin&&!fm::parent.alive()&&!modal){PostMessageW(win,WM_CLOSE,0,0);return;}
 if(s.child&&!child.alive()){s.child=false;child.reset();note("Administrador fechado.");}
 if(m.tab!=SysPanel&&!s.active&&!s.pending)return;
 SYSTEM_POWER_STATUS ps{};s.ac=GetSystemPowerStatus(&ps)&&ps.ACLineStatus==1;
 if(s.mode==2&&s.pin&&!picked.alive()){s.pin=0;s.choice.clear();if(s.active)stop();s.detail="O aplicativo escolhido foi fechado.";}
 if(s.pending){stop();}
 else if(s.active){
  DWORD next=fm::paused?0:s.mode==2?s.pin:foregroundPid();
  if(next==GetCurrentProcessId()||next<=4)next=0;
  if(next!=last){
   if(restore()){last=next;s.detail=next?"Verificando aplicativo…":"Aguardando aplicativo.";}
  }else if(current.h&&(!current.alive()||GetPriorityClass(current.h)!=ours)){
   if(restore())s.detail="Alteração externa ou janela encerrada.";
  }else if(current.h){
   if(!s.ac&&ownPlan&&!restorePlan())stop();else energy();
  }else if(next&&s.detail=="Verificando aplicativo…")adjust(next);
 }
 if(m.tab==SysPanel&&!IsIconic(win))redraw();
}
static void choose(){
 if(!refreshApps())return;
 vector<AppProc> options;HMENU menu=CreatePopupMenu();if(!menu)return;
 for(auto& a:apps){
  if(!a.window||options.size()>=64)continue;
  fm::Handle h(fm::inspect(a.pid));string name;
  if(!h.alive()||!allowed(h.h,name)||low(name)!=low(a.name))continue;
  options.push_back(a);auto label=wide(name)+L"  "+to_wstring(a.pid);
  AppendMenuW(menu,MF_STRING,options.size(),label.c_str());
 }
 POINT pt{};GetCursorPos(&pt);
 UINT i=0;
 if(!options.empty()){ModalGuard guard;i=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,win,nullptr);}
 DestroyMenu(menu);
 if(options.empty()){status("Nenhum aplicativo elegível com janela aberta.",true);return;}
 if(!i||i>options.size())return;
 auto& a=options[i-1];fm::Handle h(fm::inspect(a.pid));string name;
 if(!h.alive()||!allowed(h.h,name)||name!=a.name)return;
 picked.reset(h.take());s.pin=a.pid;s.mode=2;s.choice=name+" · "+to_string(a.pid);s.lower=false;
}
static void action(int id){
 if(id==SysPanel){m.tab=SysPanel;m.focus=0;status("Sistema · para sair, restaure a sessão ou feche o Boost.");return;}
 if(id==SysBack){if(s.admin)PostMessageW(win,WM_CLOSE,0,0);else {m.tab=Home;m.focus=0;}return;}
 if(id==SysHelp){alert(L"Escolha o PB, a janela ativa ou um aplicativo aberto da sua conta. O Boost ajusta uma prioridade normal e tenta restaurá-la ao trocar de foco ou parar.\n\nAlto desempenho é opcional e pode consumir mais energia. O modo administrador usa a confirmação do Windows e fecha junto com o Boost. Processos protegidos e do sistema ficam de fora.");return;}
 if(id==SysLog){fm::logs(s.events,false);return;}
 if(s.child){
  HWND h=FindWindowW(fm::panel,nullptr);DWORD pid=0;
  if(h&&GetWindowThreadProcessId(h,&pid)&&pid==GetProcessId(child.h)){ShowWindowAsync(h,SW_RESTORE);SetForegroundWindow(h);}return;
 }
 if(id==SysToggle&&(s.pending||s.active)){stop();return;}
 if(s.locked())return;
 if(id==SysGame||id==SysFollow){s.mode=id==SysFollow;s.pin=0;picked.reset();s.lower=false;return;}
 if(id==SysPin){choose();return;}
 if(id==SysLevel&&s.mode==2){s.lower=!s.lower;return;}
 if(id==SysEnergy){s.energy=!s.energy;return;}
 if(id==SysTest){
  auto p=GetCurrentProcess();auto old=GetPriorityClass(p);bool ok=false;
  if(old==NORMAL_PRIORITY_CLASS&&SetPriorityClass(p,ABOVE_NORMAL_PRIORITY_CLASS)){
   ok=GetPriorityClass(p)==ABOVE_NORMAL_PRIORITY_CLASS;
   if(!SetPriorityClass(p,old)||GetPriorityClass(p)!=old)ok=false;
  }
  note(ok?"Teste de prioridade do Boost aprovado.":"Teste sem confirmação.");return;
 }
 if(m.live.boost||m.priority||m.waiting||m.pcFocus||m.focusPending){status("Desative os ajustes de prioridade, foco e energia em uso.",true);return;}
 if(id==SysAdmin&&!s.admin){s.child=fm::elevate(child,L"--sistema ");if(s.child)note("Sessão em outra janela.");return;}
 if(id==SysToggle&&(s.mode!=2||picked.alive())){
  if(s.energy&&alert(L"Usar o plano Alto desempenho na tomada durante o ajuste? Isso pode aumentar o consumo e a temperatura.",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
  s.active=true;blocked=false;last=0;s.plan="Plano mantido";note("Aguardando aplicativo.");
 }
}
}
