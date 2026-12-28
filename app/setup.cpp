#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <iterator>
#include "install-id.hpp"
using namespace std;
constexpr auto title=aic::InstallTitle;
constexpr auto regpath=L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\AICBoost073";
constexpr const wchar_t* parts[]={L"AIC-Boost.exe",L"Desinstalar.exe",L"LEIA-ME.txt",L"AIC-Arena.html",L"AIC-Voz.html",L"Cadencia.html",L"LOADINGMAP-Laboratorio.html",L"MinGW-w64.txt",L"LLVM.txt"};
static wstring home,app,removeExe,self;
static vector<wstring> links;
static int msg(wstring s,UINT flags=MB_ICONINFORMATION){return MessageBoxW(nullptr,s.c_str(),title,flags|MB_SETFOREGROUND);}
static wstring known(REFKNOWNFOLDERID id){
 PWSTR p=nullptr;if(FAILED(SHGetKnownFolderPath(id,KF_FLAG_DEFAULT,nullptr,&p)))return {};
 wstring result(p);CoTaskMemFree(p);return result;
}
static bool plain(const wstring& name,bool dir){
 DWORD a=GetFileAttributesW(name.c_str());
 return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_REPARSE_POINT)&&bool(a&FILE_ATTRIBUTE_DIRECTORY)==dir;
}
static bool shortcut(const wstring& path,bool add){
 IShellLinkW* sl=nullptr;IPersistFile* file=nullptr;bool ok=false;
 if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&sl))))return false;
 if(SUCCEEDED(sl->QueryInterface(IID_PPV_ARGS(&file)))){
  if(add){
   auto tmp=home+L"\\atalho.lnk";
   ok=SUCCEEDED(sl->SetPath(app.c_str()))&&SUCCEEDED(sl->SetWorkingDirectory(home.c_str()))&&
    SUCCEEDED(sl->SetIconLocation(app.c_str(),0))&&SUCCEEDED(file->Save(tmp.c_str(),TRUE))&&CopyFileW(tmp.c_str(),path.c_str(),TRUE);
   DeleteFileW(tmp.c_str());
  }else if(plain(path,false)&&SUCCEEDED(file->Load(path.c_str(),STGM_READ))){
   wchar_t target[32768]{};
   if(sl->GetPath(target,32768,nullptr,SLGP_RAWPATH)==S_OK&&!_wcsicmp(target,app.c_str()))ok=DeleteFileW(path.c_str());
  }
  file->Release();
 }
 sl->Release();return ok;
}
#ifndef REMOVE_APP
static bool extract(int id,const wstring& dest){
 auto r=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
 if(!r)return false;
 DWORD bytes=SizeofResource(nullptr,r),w=0;
 auto data=LockResource(LoadResource(nullptr,r));
 if(!bytes||!data)return false;
 auto h=CreateFileW(dest.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(h==INVALID_HANDLE_VALUE)return false;
 bool ok=WriteFile(h,data,bytes,&w,nullptr)&&w==bytes&&FlushFileBuffers(h);CloseHandle(h);
 if(!ok)DeleteFileW(dest.c_str());
 return ok;
}
static bool registration(){
 HKEY key=nullptr;DWORD d=0;
 if(RegCreateKeyExW(HKEY_LOCAL_MACHINE,regpath,0,nullptr,0,KEY_SET_VALUE|KEY_WOW64_64KEY,nullptr,&key,&d))return false;
 if(d!=REG_CREATED_NEW_KEY){RegCloseKey(key);return false;}
 auto set=[&](const wchar_t* name,wstring v){return !RegSetValueExW(key,name,0,REG_SZ,(BYTE*)v.c_str(),DWORD((v.size()+1)*sizeof(wchar_t)));};
 DWORD one=1;
 bool ok=set(L"DisplayName",title)&&set(L"DisplayVersion",L"0.7.3")&&set(L"Publisher",L"AIC")&&
   set(L"InstallLocation",home)&&set(L"DisplayIcon",app)&&set(L"UninstallString",L"\""+removeExe+L"\"")&&
   !RegSetValueExW(key,L"NoModify",0,REG_DWORD,(BYTE*)&one,4)&&!RegSetValueExW(key,L"NoRepair",0,REG_DWORD,(BYTE*)&one,4);
 RegCloseKey(key);if(!ok)RegDeleteKeyExW(HKEY_LOCAL_MACHINE,regpath,KEY_WOW64_64KEY,0);return ok;
}
static int work(){
 if(!CreateDirectoryW(home.c_str(),nullptr)){
  msg(L"Não foi possível criar a pasta\n"+home+L"\n\nSe a versão 0.7.3 já estiver instalada, use o atalho ou desinstale essa versão antes de reinstalar. Se acabou de desinstalar, reinicie o Windows.",MB_ICONWARNING);return 1;
 }
 size_t n=0,k=0;
 for(;n<size(parts);++n)if(!extract(int(501+n),home+L"\\"+parts[n]))break;
 if(n==size(parts)){
  for(;k<links.size();++k)if(!shortcut(links[k],true))break;
  if(k==links.size()&&registration())return 0;
 }
 while(k)DeleteFileW(links[--k].c_str());
 while(n)DeleteFileW((home+L"\\"+parts[--n]).c_str());
 RemoveDirectoryW(home.c_str());msg(L"Falha ao gravar os componentes, atalhos ou registro. Verifique espaço e permissões.",MB_ICONERROR);return 2;
}
#else
static int work(){
 if(!plain(home,true)||_wcsicmp(self.c_str(),removeExe.c_str())||!plain(removeExe,false))return 3;
 if(FindWindowW(L"AIC_Boost_05",nullptr)||FindWindowW(L"AIC_Boost_071_Control",nullptr)||FindWindowW(L"AIC_Boost_05_Admin",nullptr)){
  msg(L"Feche o Boost, inclusive os painéis auxiliares, e tente novamente.",MB_ICONWARNING);return 4;
 }
 for(auto part:parts){
  wstring f=home+L"\\"+part;if(f==removeExe)continue;
  if(GetFileAttributesW(f.c_str())==INVALID_FILE_ATTRIBUTES&&GetLastError()==ERROR_FILE_NOT_FOUND)continue;
  if(!plain(f,false)||!DeleteFileW(f.c_str())){msg(L"Não foi possível remover "+f+L". Feche o aplicativo e tente de novo.",MB_ICONWARNING);return 5;}
 }
 for(auto& link:links)shortcut(link,false);
 if(!MoveFileExW(removeExe.c_str(),nullptr,MOVEFILE_DELAY_UNTIL_REBOOT)){
  msg(L"O Windows não conseguiu agendar a remoção do desinstalador. Tente novamente.",MB_ICONWARNING);return 6;
 }
 MoveFileExW(home.c_str(),nullptr,MOVEFILE_DELAY_UNTIL_REBOOT);
 auto e=RegDeleteKeyExW(HKEY_LOCAL_MACHINE,regpath,KEY_WOW64_64KEY,0);
 if(e&&e!=ERROR_FILE_NOT_FOUND){msg(L"A entrada em Aplicativos não pôde ser removida.",MB_ICONWARNING);return 7;}
 msg(L"Boost 0.7.3 removido. O Windows concluirá a limpeza na próxima reinicialização. Seus perfis e outras versões foram preservados.");return 0;
}
#endif
static int mainUI(PCWSTR args){
 wchar_t f[32768]{};DWORD len=GetModuleFileNameW(nullptr,f,32768);if(!len||len>=32768)return 1;self=f;
 auto pf=known(FOLDERID_ProgramFilesX64),desk=known(FOLDERID_PublicDesktop),menu=known(FOLDERID_CommonPrograms);
 if(pf.empty()||menu.empty()||desk.empty()||!plain(pf,true)){msg(L"Não foi possível localizar as pastas do Windows.",MB_ICONERROR);return 1;}
 home=pf+L"\\"+title;app=home+L"\\"+parts[0];removeExe=home+L"\\"+parts[1];
 for(auto d:{menu,desk})links.push_back(d+L"\\"+title+L".lnk");
 if(!wcscmp(args,L"--confirmado"))return IsUserAnAdmin()?work():ERROR_ACCESS_DENIED;
#ifdef REMOVE_APP
 if(msg(L"Remover o AIC Boost 0.7.3 e seus atalhos? Seus perfis e outras versões serão mantidos.",MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)!=IDYES)return 0;
#else
 if(msg(L"Instalar o AIC Boost 0.7.3 com FastMap Auto para todos os usuários?\n\n"+home+L"\n\nSerão criados atalhos na área de trabalho e no menu Iniciar. As versões anteriores serão mantidas.",MB_ICONQUESTION|MB_YESNO)!=IDYES)return 0;
#endif
 bool elevated=IsUserAnAdmin()!=FALSE;DWORD rc=1;
 if(elevated)rc=work();
 else{
  SHELLEXECUTEINFOW info{};info.cbSize=sizeof(info);info.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC;
  info.lpFile=self.c_str();info.lpVerb=L"runas";info.lpParameters=L"--confirmado";info.nShow=SW_SHOWNORMAL;
  if(!ShellExecuteExW(&info)||!info.hProcess){msg(L"Instalação ou remoção cancelada pelo Windows.",MB_ICONWARNING);return 1;}
  if(WaitForSingleObject(info.hProcess,INFINITE)==WAIT_OBJECT_0)GetExitCodeProcess(info.hProcess,&rc);
  CloseHandle(info.hProcess);
 }
#ifndef REMOVE_APP
 if(!rc){
  if(elevated||FindWindowW(L"AIC_Boost_05",nullptr))msg(L"Instalado. Feche qualquer Boost aberto e use o atalho AIC Boost 0.7.3 no menu Iniciar.");
  else if(msg(L"Instalação concluída. Abrir o AIC Boost 0.7.3 agora?",MB_YESNO|MB_ICONINFORMATION)==IDYES)
   if((INT_PTR)ShellExecuteW(nullptr,L"open",app.c_str(),nullptr,home.c_str(),SW_SHOWNORMAL)<=32)
    msg(L"O Windows não abriu o Boost. Use o atalho no menu Iniciar.",MB_ICONWARNING);
 }
#endif
 return int(rc);
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR args,int){
 SetDllDirectoryW(L"");
 auto hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
 if(FAILED(hr))return 1;
 int code=mainUI(args);CoUninitialize();return code;
}
