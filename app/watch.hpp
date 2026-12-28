#pragma once
#include <wtsapi32.h>
#include "texture.hpp"
namespace aic::fm {
struct Handle{
 HANDLE h=nullptr;explicit Handle(HANDLE p=nullptr):h(p){}
 Handle(const Handle&)=delete;Handle&operator=(const Handle&)=delete;
 void reset(HANDLE p=nullptr){if(h)CloseHandle(h);h=p;}
 HANDLE take(){auto p=h;h=nullptr;return p;}
 bool alive()const{return h&&WaitForSingleObject(h,0)==WAIT_TIMEOUT;}
 ~Handle(){reset();}
};
inline HANDLE inspect(DWORD pid,bool adjust=false){return OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE|(adjust?PROCESS_SET_INFORMATION:0),FALSE,pid);}
inline Path exe(HANDLE h){
 vector<wchar_t> v(32768);DWORD n=DWORD(v.size());
 if(!h||!QueryFullProcessImageNameW(h,0,v.data(),&n)||!n)return {};
 return Path(wstring(v.data(),n));
}
inline bool token(HANDLE p,vector<BYTE>& buf){
 HANDLE h=nullptr;if(!OpenProcessToken(p,TOKEN_QUERY,&h))return false;
 Handle guard(h);DWORD n=0;GetTokenInformation(h,TokenUser,nullptr,0,&n);if(!n||n>65536)return false;
 buf.resize(n);return GetTokenInformation(h,TokenUser,buf.data(),n,&n)!=FALSE;
}
inline bool mine(HANDLE p){
 DWORD a=0,b=0;vector<BYTE>x,y;
 return p&&ProcessIdToSessionId(GetProcessId(p),&a)&&a&&ProcessIdToSessionId(GetCurrentProcessId(),&b)&&a==b&&
  token(p,x)&&token(GetCurrentProcess(),y)&&EqualSid(reinterpret_cast<TOKEN_USER*>(x.data())->User.Sid,reinterpret_cast<TOKEN_USER*>(y.data())->User.Sid);
}
inline bool isGame(const string& name){auto n=low(name);return n.rfind("pointblank",0)==0&&gameName(n);}
static Handle parent;
constexpr auto prop=L"AIC.FastMap.071.PID";
constexpr auto panel=L"AIC_Boost_071_Control";
constexpr UINT signalMsg=WM_APP+91,watchMsg=WM_APP+92;
static bool installed(HANDLE p){
 auto d=appFolder(),f=d/L"AIC-Boost.exe";
 return !d.empty()&&validRoot(d)&&ordinary(f)&&!_wcsicmp(exe(p).c_str(),f.c_str());
}
static bool parentOK(const wchar_t* arg){
 if(!arg||!*arg||wcslen(arg)>10||!IsUserAnAdmin()||!installed(GetCurrentProcess()))return false;
 U pid=0;for(auto x=arg;*x;++x){if(*x<L'0'||*x>L'9')return false;pid=10*pid+(*x-L'0');}
 if(pid<=4||pid>MAXDWORD||pid==GetCurrentProcessId())return false;
 DWORD actual=0;auto w=FindWindowW(L"AIC_Boost_05",nullptr);
 if(!w||!GetWindowThreadProcessId(w,&actual)||actual!=pid)return false;
 parent.reset(inspect(actual));return parent.alive()&&mine(parent.h)&&installed(parent.h);
}
static bool elevate(Handle& child,const wchar_t* flag){
 if(!installed(GetCurrentProcess())){status("Abra o AIC Boost 0.7.3 instalado pelo atalho.",true);return false;}
 auto dir=appFolder(),file=dir/L"AIC-Boost.exe";auto args=wstring(flag)+to_wstring(GetCurrentProcessId());
 SHELLEXECUTEINFOW r{};r.cbSize=sizeof(r);r.hwnd=win;r.lpVerb=L"runas";
 r.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI;
 r.lpFile=file.c_str();r.lpDirectory=dir.c_str();r.lpParameters=args.c_str();r.nShow=SW_SHOWNORMAL;
 ModalGuard g;
 if(!ShellExecuteExW(&r)||!r.hProcess){status("Autorização do Windows cancelada ou indisponível.",true);return false;}
 child.reset(r.hProcess);return true;
}
static constexpr GUID provider={0xedd08927,0x9cc4,0x4e65,{0xb9,0x70,0xc2,0x56,0x0f,0xb5,0xc2,0x89}};
// Session-local ETW consumer. Only package IDs, never arbitrary paths or commands, reach the GUI.
struct Trace{
 HWND dest=nullptr;DWORD pid=0;wstring dos,nt;
 struct Config{EVENT_TRACE_PROPERTIES p;wchar_t name[160];} cfg{};
 TRACEHANDLE session=0,reader=INVALID_PROCESSTRACE_HANDLE;thread consumer;
 atomic<bool> done{false},lost{false};
 ~Trace(){
  if(session)ControlTraceW(session,nullptr,&cfg.p,EVENT_TRACE_CONTROL_STOP);
  if(reader!=INVALID_PROCESSTRACE_HANDLE)CloseTrace(reader);
  if(consumer.joinable())consumer.join();
 }
 U code(const wchar_t* p,size_t n)const{
  if(n<9||_wcsnicmp(p+n-7,L".i3pack",7))return 0;
  if(!_wcsnicmp(p,L"\\\\?\\",4)||!_wcsnicmp(p,L"\\??\\",4)){p+=4;n-=4;}
  size_t offset=0;
  for(auto &base:{&dos,&nt})if(!base->empty()&&n>base->size()&&!_wcsnicmp(p,base->c_str(),base->size())){offset=base->size();break;}
  if(!offset||n-offset>132)return 0;
  string name;for(size_t i=offset;i<n;++i){if(!p[i]||p[i]>127)return 0;name+=char(p[i]);}
  return idOf(name);
 }
 static void WINAPI onFile(PEVENT_RECORD r){
  auto s=static_cast<Trace*>(r->UserContext);auto& h=r->EventHeader;
  if(!s||h.ProcessId!=s->pid||h.ProviderId!=provider||h.EventDescriptor.Id!=12||!r->UserData)return;
  try{
   PROPERTY_DATA_DESCRIPTOR k{};k.ArrayIndex=ULONG_MAX;ULONG bytes=0;
   k.PropertyName=reinterpret_cast<ULONGLONG>(L"FileName");
   if(TdhGetPropertySize(r,0,nullptr,1,&k,&bytes)){
    k.PropertyName=reinterpret_cast<ULONGLONG>(L"OpenPath");if(TdhGetPropertySize(r,0,nullptr,1,&k,&bytes))return;
   }
   if(bytes<16||bytes>65534||bytes%2)return;
   vector<wchar_t> data(bytes/2+1);
   if(TdhGetProperty(r,0,nullptr,1,&k,bytes,reinterpret_cast<PBYTE>(data.data())))return;
   auto n=bytes/2;while(n&&data[n-1]==0)--n;
   auto code=s->code(data.data(),n);
   if(code&&!PostMessageW(s->dest,signalMsg,s->pid,LPARAM(code)))s->lost=true;
  }catch(...){s->lost=true;}
 }
 ULONG start(HWND w,DWORD target,const Path& dir){
  dest=w;pid=target;dos=dir.wstring()+L"\\";
  wchar_t dev[4096]{};
  if(QueryDosDeviceW(dir.root_name().c_str(),dev,4096))nt=wstring(dev)+dos.substr(2);
  auto name=L"AICBoost.FastMap."+to_wstring(GetCurrentProcessId());auto &p=cfg.p;
  p.Wnode.BufferSize=sizeof(cfg);p.Wnode.Flags=WNODE_FLAG_TRACED_GUID;p.Wnode.ClientContext=1;
  p.BufferSize=32;p.MinimumBuffers=4;p.MaximumBuffers=24;p.FlushTimer=1;p.LoggerNameOffset=offsetof(Config,name);
  p.LogFileMode=EVENT_TRACE_REAL_TIME_MODE|EVENT_TRACE_NO_PER_PROCESSOR_BUFFERING;
  TRACEHANDLE own=0;ULONG ec=StartTraceW(&own,name.c_str(),&p);if(ec)return ec;
  session=own;
  EVENT_TRACE_LOGFILEW log{};log.LoggerName=name.data();log.Context=this;
  log.ProcessTraceMode=PROCESS_TRACE_MODE_REAL_TIME|PROCESS_TRACE_MODE_EVENT_RECORD;log.EventRecordCallback=onFile;
  reader=OpenTraceW(&log);if(reader==INVALID_PROCESSTRACE_HANDLE)return GetLastError();
  EVENT_FILTER_DESCRIPTOR fd{};fd.Type=0x80000004UL;fd.Size=sizeof(pid);fd.Ptr=reinterpret_cast<ULONGLONG>(&pid);
  ENABLE_TRACE_PARAMETERS par{};par.Version=ENABLE_TRACE_PARAMETERS_VERSION_2;par.EnableFilterDesc=&fd;par.FilterDescCount=1;
  ec=EnableTraceEx2(session,&provider,EVENT_CONTROL_CODE_ENABLE_PROVIDER,TRACE_LEVEL_INFORMATION,0x80ULL,0,2000,&par);
  if(ec)return ec;
  PostMessageW(w,watchMsg,pid,0);
  consumer=thread([this]{ProcessTrace(&reader,1,nullptr,nullptr);done=true;});return 0;
 }
};
static int observe(){
 auto w=FindWindowW(L"AIC_Boost_05",nullptr);
 auto current=[&]()->DWORD{
  DWORD id=0;
  if(!parent.alive()||!w||!GetWindowThreadProcessId(w,&id)||id!=GetProcessId(parent.h))return 0;
  return DWORD(reinterpret_cast<ULONG_PTR>(GetPropW(w,prop)));
 };
 DWORD rejected=0;
 while(DWORD pid=current()){
  if(pid<=4){rejected=0;Sleep(200);continue;}
  if(pid==rejected){Sleep(250);continue;}
  Handle pb(inspect(pid));auto path=exe(pb.h);
  if(!pb.alive()||!mine(pb.h)||!path.is_absolute()||!isGame(path.filename().u8string())||GetDriveTypeW(path.root_path().c_str())!=DRIVE_FIXED){
   rejected=pid;PostMessageW(w,watchMsg,pid,ERROR_ACCESS_DENIED);continue;
  }
  Trace tr;auto ec=tr.start(w,pid,path.parent_path()/L"Pack");
  if(ec){PostMessageW(w,watchMsg,pid,ec);rejected=pid;continue;}
  while(current()==pid&&pb.alive()&&!tr.done){if(tr.lost.exchange(false))PostMessageW(w,watchMsg,pid,ERROR_MORE_DATA);Sleep(180);}
  if(tr.done&&current()==pid&&pb.alive()){PostMessageW(w,watchMsg,pid,ERROR_CANCELLED);rejected=pid;}
 }
 return 0;
}
}
