#pragma once
#include "watch.hpp"
namespace aic::fm {
// The only working set affected is the Boost's own. Never write a mapped page.
struct Resident{
 vector<pair<void*,SIZE_T>> blocks;U locked=0;
 SIZE_T oldMin=0,oldMax=0,ourMin=0,ourMax=0;DWORD flags=0;bool changed=false;
 Resident()=default;Resident(const Resident&)=delete;Resident& operator=(const Resident&)=delete;
 ~Resident(){release();}
 void release(){
  for(auto& b:blocks){VirtualUnlock(b.first,b.second);UnmapViewOfFile(b.first);}
  blocks.clear();locked=0;
  if(changed){
   SIZE_T a=0,b=0;DWORD f=0;auto h=GetCurrentProcess();
   if(GetProcessWorkingSetSizeEx(h,&a,&b,&f)&&a==ourMin&&b==ourMax&&f==flags)SetProcessWorkingSetSizeEx(h,oldMin,oldMax,flags);
   changed=false;
  }
 }
 bool acquire(Path root,const Files& files,const Batch& plan,const atomic<bool>& stop){
  if(locked||!files.has(Textures)||stop)return false;
  SYSTEM_INFO si{};GetSystemInfo(&si);U page=si.dwPageSize,cap=pinBudget(memory()),total=0;if(!page||!cap)return false;
  vector<File> list;
  for(auto &path:files.list.at(Textures)){
   auto &all=plan.data.inv.files;
   auto i=find_if(all.begin(),all.end(),[&](const File& f){return pathKey(f.path)==pathKey(path);});
   if(i==all.end()||path.parent_path()!=root/L"Pack"||!i->size||i->size>cap)return false;
   total+=(i->size+page-1)/page*page;if(total>cap)return false;list.push_back(*i);
  }
  blocks.reserve(list.size());auto h=GetCurrentProcess();
  if(!GetProcessWorkingSetSizeEx(h,&oldMin,&oldMax,&flags))return false;
  ourMin=max<SIZE_T>(oldMin,total+4*MiB);ourMax=max<SIZE_T>(oldMax,ourMin+4*MiB);
  if(ourMin>oldMin){
   if(!SetProcessWorkingSetSizeEx(h,ourMin,ourMax,flags))return false;
   changed=true;DWORD f=0;GetProcessWorkingSetSizeEx(h,&ourMin,&ourMax,&f);
  }
  for(auto& f:list){
   class aic::Reader r;auto ram=memory();
   if(stop||ram.free<reserveRam(ram)+128*MiB||!r.attach(f,root)){release();return false;}
   Handle section(r.readOnlySection());
   void *p=section.h?MapViewOfFile(section.h,FILE_MAP_READ,0,0,SIZE_T(f.size)):nullptr;
   if(!p||!VirtualLock(p,SIZE_T(f.size))){if(p)UnmapViewOfFile(p);release();return false;}
   blocks.emplace_back(p,SIZE_T(f.size));locked+=f.size;
  }
  if(stop){release();return false;}return locked!=0;
 }
};
struct Trial{
 Path root,dir,scene,tex;bool a=false,b=false,c=false,d=false;
 ~Trial(){if(d)DeleteFileW(tex.c_str());if(c)DeleteFileW(scene.c_str());if(b)RemoveDirectoryW(dir.c_str());if(a)RemoveDirectoryW(root.c_str());}
 bool run(){
  if(!validRoot(stateDir))return false;
  root=stateDir/(L"Teste-RAM-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64()));
  dir=root/L"Pack";scene=dir/L"Teste_Scene.i3Pack";tex=dir/L"Teste_Textures.i3Pack";
  if(!(a=CreateDirectoryW(root.c_str(),nullptr))||!(b=CreateDirectoryW(dir.c_str(),nullptr))||!validRoot(dir)||
     !(c=newFile(scene,"AIC"))||!(d=newFile(tex,string(MiB,'A'))))return false;
  Index i;i.scanFolder(root);auto &f=i.maps.at("teste");auto plan=setup(root,f,2*MiB);
  Progress test;auto r=warm(root,plan.data.inv,plan.data.plan,test,[](){return memory();});Resident pages;
  if(r.errors||r.bytes!=MiB+3||!pages.acquire(root,f,plan,test.stop)||pages.locked!=MiB)return false;
  pages.release();return !pages.locked;
 }
};
}
