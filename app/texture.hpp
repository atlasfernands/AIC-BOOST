#pragma once
#include "quickplan.hpp"
namespace aic::fm{
struct Batch{MapLoad data;U textures=0;bool measured=false;};
inline Batch setup(const Path& root,const Files& m,U cap){
 Path dir=root/L"Pack";cap=min<U>(cap,128*MiB);
 if(!validRoot(dir)||!known(m.name)||!m.has(Scene)||!m.has(Textures)||!cap)throw runtime_error("Textura, cena ou memória indisponível");
 Batch b;
 if(low(m.name)=="nport"&&m.list.at(Textures).size()==1&&low(m.list.at(Textures)[0].filename().u8string())=="nport_textures.i3pack"){
  try{
   auto profile=prepareMap(root,m.name,cap);auto& spans=profile.plan.spans;
   auto tex=[&](const Span& x){return low(profile.inv.files.at(x.file).path.filename().u8string())=="nport_textures.i3pack";};
   stable_partition(spans.begin(),spans.end(),tex);
   for(auto x:spans)if(tex(x))b.textures+=x.len;
   if(b.textures){b.measured=true;b.data=move(profile);return b;}
  }catch(const runtime_error&){}
 }
 auto &l=b.data;Spans all;
 for(unsigned p:{Textures,Scene,Sub,Main,Env,Hero,Col,Preview}){
  if(!m.has(p))continue;
  for(auto &file:m.list.at(p)){
   error_code ec;
   if(file.parent_path()!=dir||!ordinary(file)||!fs::is_regular_file(file,ec)||ec)throw runtime_error("Pacote alterado");
   U n=fs::file_size(file,ec);if(ec||!n)throw runtime_error("Pacote indisponível");
   if(n>cap-l.inv.bytes){if(p==Textures)throw runtime_error("Textura acima do limite");continue;}
   all.push_back({l.inv.files.size(),0,n});l.inv.files.push_back({file,n,0});l.inv.bytes+=n;
   if(p==Textures)b.textures+=n;
  }
 }
 l.plan=makePlan(l.inv,cap,&all);
 if(!b.textures||l.plan.bytes!=l.inv.bytes)throw runtime_error("Plano incompleto");
 return b;
}
}
