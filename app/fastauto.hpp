#pragma once
#include "engine.hpp"
#include <deque>
namespace aic::fm {
enum Part:unsigned {Scene=1,Sub=2,Main=4,Textures=8,Hero=16,Col=32,Env=64,Preview=128,Lobby=256};
inline string label(unsigned p){
 switch(p){case Scene:return "scene";case Main:return "main";case Sub:return "sub";case Textures:return "textures";
 case Hero:return "colhero";case Col:return "col";case Env:return "environment";case Preview:return "preview";default:return {};}
}
inline U idOf(string name){
 if(name.empty()||name.size()>132)return 0;
 U h=14695981039346656037ULL;
 for(unsigned char ch:low(name)){
  if(!(ch>='a'&&ch<='z')&&!(ch>='0'&&ch<='9')&&ch!='_'&&ch!='.'&&ch!='-')return 0;
  h=(h^ch)*1099511628211ULL;
 }
 return h;
}
struct Signal{string name;unsigned part=0;};
struct Files{
 string name;map<unsigned,vector<Path>> list;
 bool has(unsigned p)const{return list.count(p)&&!list.at(p).empty();}
};
inline bool known(const string& n){
 return !n.empty()&&n.size()<=80&&n.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==string::npos;
}
inline bool lobby(const string& n){
 static const set<string> menu={"lobby","roomlist","channellist","waitingroom","lobbyroom","game_lobby","ui_lobby","lobby_ui","lobbyui","ui_roomlist","lobbyscene"};
 return menu.count(low(n));
}
inline string textureBase(const string& stem){
 for(string marker:{"_textures","_texture"}){
  auto i=stem.rfind(marker);if(!i||i==string::npos)continue;
  auto tail=stem.substr(i+marker.size());if(tail.empty())return stem.substr(0,i);
  if(tail.front()=='_')tail.erase(0,1);
  if(!tail.empty()&&tail.size()<=3&&tail.find_first_not_of("0123456789")==string::npos)return stem.substr(0,i);
 }
 return {};
}
struct Index{
 map<string,Files> maps;map<U,Signal> lookup;unsigned textured=0;
 Signal find(U key)const{
  auto i=lookup.find(key);
  if(i==lookup.end()||(i->second.part!=Lobby&&!maps.count(low(i->second.name))))return {};
  return i->second;
 }
 void add(const Path& p,Signal s){
  U key=idOf(p.filename().u8string());if(!key)return;
  if(!lookup.emplace(key,s).second)lookup[key]={};
 }
 void scanFolder(Path root){
  *this={};auto dir=root/L"Pack";if(!validRoot(dir))return;
  error_code ec;vector<Path> all;set<string> conflict;
  for(fs::directory_iterator it(dir,ec),end;!ec&&it!=end;it.increment(ec)){
   Path path=it->path();
   if(low(path.extension().u8string())!=".i3pack"||!ordinary(path)||!it->is_regular_file(ec))continue;
   if(all.size()>=60000)throw runtime_error("Catálogo excessivo");
   all.push_back(path);auto stem=path.stem().u8string();
   if(stem.size()<=6||low(stem.substr(stem.size()-6))!="_scene")continue;
   auto name=stem.substr(0,stem.size()-6);if(!known(name)||lobby(name))continue;
   auto &f=maps[low(name)];if(!f.name.empty())conflict.insert(low(name));f.name=name;
  }
  if(ec)throw runtime_error("Leitura de Pack incompleta");
  const pair<string,unsigned> suffixes[]={{"_scene",Scene},{"_subdata",Sub},{"",Main},{"_environment",Env},{"_col",Col},{"_col_hero",Hero},{"_tabminimap",Preview}};
  for(auto& path:all){
   string stem=low(path.stem().u8string()),base=textureBase(stem);
   vector<pair<string,unsigned>> hits;bool menu=lobby(stem)||lobby(base);
   if(maps.count(base))hits.emplace_back(base,Textures);
   for(auto &a:suffixes){
    auto &end=a.first;if(stem.size()<=end.size()||stem.compare(stem.size()-end.size(),end.size(),end)!=0)continue;
    auto n=stem.substr(0,stem.size()-end.size());
    if(lobby(n))menu=true;
    if(maps.count(n))hits.emplace_back(n,a.second);
   }
   if(menu){add(path,{"",Lobby});continue;}
   if(hits.size()!=1)continue;
   auto &v=maps.at(hits.front().first);unsigned bit=hits.front().second;
   auto &group=v.list[bit];
   if(group.size()>=32||(!group.empty()&&bit!=Textures))conflict.insert(low(v.name));
   else{group.push_back(path);add(path,{v.name,bit});}
  }
  for(auto i=maps.begin();i!=maps.end();){
   auto& v=i->second;
   if(!v.has(Scene)||conflict.count(i->first)){i=maps.erase(i);continue;}
   if(v.has(Textures)){auto &g=v.list[Textures];sort(g.begin(),g.end());++textured;}
   ++i;
  }
 }
};
enum class Phase{Waiting,Menu,Possible,Loading,Playing};
struct Detector{
 Phase phase=Phase::Waiting;string name,hint;unsigned parts=0;
 U start=0,first=0,last=0,hover=0,hold=0,hidden=0,shown=0;bool focus=false,explicitMenu=false;
 void menu(bool direct){
  phase=Phase::Menu;name.clear();hint.clear();parts=0;first=last=hover=hidden=shown=0;explicitMenu=direct;
 }
 void input(Signal s,U t){
  if(!s.part)return;
  if(s.part==Lobby){menu(true);return;}
  if(s.name.empty())return;
  if(s.part==Preview){
   if(phase==Phase::Loading||phase==Phase::Playing)return;
   if(!hint.empty()&&hint!=s.name&&t<hover+1400)hold=t+2500;
   hint=s.name;hover=t;return;
  }
  if(phase==Phase::Playing&&s.name==name&&(s.part!=Scene||t<last+15000))return;
  if(!name.empty()&&name!=s.name&&t<last+900)hold=t+2400;
  if(s.name!=name||!first||phase==Phase::Playing||t>last+9000){
   name=s.name;parts=0;first=t;hidden=shown=0;phase=Phase::Possible;
  }
  hint.clear();explicitMenu=false;
  if(!(parts&s.part))last=t;
  parts|=s.part;
  if(((parts&Scene)&&(parts&(Main|Sub|Textures|Env|Col|Hero)))||((parts&Textures)&&(parts&Env)&&(parts&(Main|Sub|Col))))phase=Phase::Loading;
 }
 void tick(U t,bool front,int cursor){
  if(!start)start=t;
  focus=front;
  if(!focus){hidden=shown=0;return;}
  if(cursor==0){shown=0;if(!hidden)hidden=t;}
  else if(cursor==1){hidden=0;if(!shown)shown=t;}
  else hidden=shown=0;
  if((phase==Phase::Possible&&t>first+9500)||(phase==Phase::Loading&&t>first+45000)){*this={};return;}
  if(phase==Phase::Loading&&t>=hold&&t>=last+1150&&hidden&&t>=hidden+800)phase=Phase::Playing;
  if(shown&&t>=shown+2500&&phase!=Phase::Menu&&(phase!=Phase::Loading||t>last+10000))menu(false);
 }
 string request(U t)const{
  if(!focus||t<hold)return {};
  if(phase==Phase::Loading&&t<first+4000)return name;
  if(phase==Phase::Possible&&(parts&Scene)&&t>=first+250&&t<first+3000&&t>start+2500)return name;
  if(phase==Phase::Menu&&t>=hover+900&&t<hover+5200&&t>start+3000)return hint;
  return {};
 }
};
struct Log{
 deque<string> rows;U origin=0,index=0;unsigned pid=0;bool lost=false;
 void put(U t,string src,string e,string n={},unsigned part=0,U bytes=0){
  if(!pid||(!n.empty()&&!known(n)))return;
  if(rows.size()==8192){rows.pop_front();lost=true;}
  rows.push_back(to_string(t-origin)+","+to_string(index)+","+to_string(pid)+","+src+","+e+","+n+","+label(part)+","+to_string(bytes)+"\r\n");
 }
 void begin(U t,unsigned id){if(!index)origin=t;++index;pid=id;put(t,"AIC","inicio");}
 void stop(U t){put(t,"AIC","fim");pid=0;}
 string csv()const{
  string s="\xef\xbb\xbfms,instancia,pid,origem,evento,mapa,parte,bytes\r\n";
  if(lost&&!rows.empty()){auto&r=rows.front();s+=r.substr(0,r.find(',',r.find(',',r.find(',')+1)+1))+",AIC,perda,,,0\r\n";}
  for(auto&r:rows)s+=r;return s;
 }
};
inline U pinBudget(Mem r){
 U reserve=reserveRam(r)+256*MiB;
 if(!r.total||r.free<=reserve)return 0;
 return min<U>({64*MiB,r.total/128,(r.free-reserve)/2})/MiB*MiB;
}
enum class ReadState { None, Reading, Complete, Partial, Cancelled, Error, NoTexture };
inline ReadState readOutcome(const Result &r, U planned, bool failed, bool cancelled) {
 if (failed || r.errors) return ReadState::Error;
 if (r.stopped || cancelled) return ReadState::Cancelled;
 if (!r.pressure && planned && r.bytes == planned) return ReadState::Complete;
 return ReadState::Partial;
}
struct Status{
 ReadState read=ReadState::None;
 U bytes=0, planned=0;
 unsigned opened=0;
 string map, block;
 bool enabled=false,ram=true,log=false;U held=0;
 string stage="Aguardando o PB",detail="Abra o jogo pelo launcher oficial.",last,info="Até 64 MiB, conforme a memória disponível.";
 vector<string> events;
};
struct Sys{
 int mode=0;bool active=false,pending=false,admin=false,child=false,energy=false,lower=false,ac=false;
 unsigned pin=0;string choice,app="Nenhum aplicativo",cpu="Sem alteração",plan="Plano mantido",detail="Escolha um perfil e ative a sessão.";
 vector<string> events;
 bool locked()const{return active||pending||child;}
};
}
