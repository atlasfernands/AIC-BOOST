#pragma once
#include "resident.hpp"
namespace aic::fm{
static auto &a=m.autoMap;
static Handle helper,game;static DWORD pid=0;
static Index catalog;static Detector detector;static Log history;
static Path root;static map<string,U> attempts;
static U lastScan=0,heldAt=0;static bool ready=false,paused=false;
static string prev,heldName;static unique_ptr<Resident> held;
static void note(vector<string>& list,string line){
 SYSTEMTIME t{};GetLocalTime(&t);char ts[22]{};
 snprintf(ts,sizeof(ts),"%02u:%02u:%02u   ",unsigned(t.wHour),unsigned(t.wMinute),unsigned(t.wSecond));
 if(list.size()>=14)list.erase(list.begin());list.push_back(string(ts)+line);
}
static void event(string line){note(a.events,line);}
static void record(string src,string e,string n={},unsigned p=0,U count=0){
 history.put(GetTickCount64(),src,e,n,p,count);a.log=!history.rows.empty();
}
static void releaseRam(){
 if(held){held.reset();event("Texturas liberadas · "+heldName);}
 a.held=0;heldName.clear();a.info=a.ram?"Até 64 MiB, conforme a memória disponível.":"O Windows controla o cache dos arquivos.";
}
struct JobData{
 Progress p;thread th;Result res;string name,error;U texture=0;unique_ptr<Resident> pages;atomic<bool> done{false};
 ~JobData(){p.stop=true;if(th.joinable())th.join();}
};
static unique_ptr<JobData> job;
static void startRead(string n,U t){
 if(n.empty()||job||!ready||!game.alive()||!catalog.maps.count(low(n)))return;
 if(attempts.count(n)&&t<attempts[n]+45000)return;
 attempts[n]=t;releaseRam();
 auto files=catalog.maps.at(low(n));
 a.map=n;a.bytes=0;a.planned=0;
 if(!files.has(Textures)){a.read=ReadState::NoTexture;a.last=n+" · sem textura correspondente";event(a.last);record("AIC","erro",n);return;}
 auto next=make_unique<JobData>();auto j=next.get();j->name=n;
 next->th=thread([j,files=move(files),path=root,lock=a.ram](){
  bool bg=SetThreadPriority(GetCurrentThread(),THREAD_MODE_BACKGROUND_BEGIN)!=FALSE;
  try{
   auto b=setup(path,files,budget(memory(),0));j->texture=b.textures;
   j->res=warm(path,b.data.inv,b.data.plan,j->p,[](){return memory();});
   if(lock&&!j->p.stop&&!j->res.errors&&j->res.bytes==b.data.plan.bytes){
    try{auto pages=make_unique<Resident>();if(pages->acquire(path,files,b,j->p.stop))j->pages=move(pages);}catch(...){}
   }
  }catch(const runtime_error& e){j->error=e.what();}catch(...){j->error="Falha de leitura";}
  if(bg)SetThreadPriority(GetCurrentThread(),THREAD_MODE_BACKGROUND_END);
  j->done=true;
 });
 a.read=ReadState::Reading;job=move(next);record("AIC","ler",n);a.last="Lendo texturas · "+n;event(a.last);
}
static void finish(bool cancel=false){
 if(!job)return;
 if(cancel&&!job->done){job->p.stop=true;job->th.join();}
 if(!job->done){a.bytes=job->p.done.load();a.planned=job->p.total.load();return;}
 auto &r=job->res;auto n=job->name;
 a.bytes=r.bytes;a.planned=job->p.total.load();
 a.read=readOutcome(r,a.planned,!job->error.empty(),cancel||job->p.stop);
 bool ok=a.read==ReadState::Complete;
 string result=ok?"completo":a.read==ReadState::Error?"erro":a.read==ReadState::Cancelled?"cancelado":"parcial";
 record("AIC",result,n,0,r.bytes);
 if(ok&&a.ram&&!cancel&&!job->p.stop&&game.alive()&&a.enabled){
  if(job->pages){
   held=move(job->pages);heldName=n;heldAt=GetTickCount64();a.held=held->locked;
   a.info=n+" · até 15 min, sujeito à RAM livre.";event("Texturas fixadas · "+n+" · "+sizeText(a.held));
  }else{a.info="Sem fixação · só pré-leitura confirmada.";event(a.info);}
 }
 a.last=n+" · "+(ok?sizeText(job->texture)+" de textura · "+sizeText(r.bytes)+" no total":
   r.pressure?"RAM insuficiente":!job->error.empty()?job->error:result);
 event(a.last);job.reset();
}
static void idle(){
 if(a.enabled)SetPropW(win,prop,reinterpret_cast<HANDLE>(ULONG_PTR(1)));
 finish(true);releaseRam();history.stop(GetTickCount64());game.reset();pid=0;
 ready=false;a.opened=0;catalog={};detector={};attempts.clear();prev.clear();root.clear();
 a.stage="Aguardando o PB";a.detail="Abra o jogo pelo launcher oficial.";
}
static void off(){
 a.enabled=false;if(win)RemovePropW(win,prop);idle();lastScan=0;
 if(!helper.alive())helper.reset();
}
static void toggle(){
 if(a.enabled){off();a.block.clear();status("FastMap desligado.");return;}
 if(helper.alive()){a.block="Aguarde um instante e tente de novo.";status(a.block);return;}
 if(!SetPropW(win,prop,reinterpret_cast<HANDLE>(ULONG_PTR(1)))){a.block="O Windows não iniciou o observador.";status(a.block,true);return;}
 if(!elevate(helper,L"--fastmap ")){RemovePropW(win,prop);a.block=m.msg;return;}
 a.enabled=true;idle();a.read=ReadState::None;a.bytes=a.planned=0;a.map.clear();a.block.clear();a.last.clear();event("FastMap Auto ligado.");
 status("FastMap ligado. Ainda não houve leitura.");
}
static void save(){
 if(!a.log||!validRoot(stateDir)){status("Histórico indisponível.",true);return;}
 auto path=stateDir/(L"FastMap-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64())+L".csv");
 if(!newFile(path,history.csv())){status("Não foi possível salvar o histórico.",true);return;}
 if(alert(L"Histórico salvo em\n"+path.wstring()+L"\n\nAbrir a pasta?",MB_YESNO|MB_ICONINFORMATION)==IDYES)
  ShellExecuteW(win,L"open",stateDir.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
}
static void attach(U t){
 if(lastScan&&t<lastScan+1200)return;lastScan=t;
 if(!refreshApps())return;
 DWORD front=foregroundPid(),found=0;
 for(const auto& app:apps)if(isGame(app.name)){if(app.pid==front){found=front;break;}if(!found)found=app.pid;}
 if(!found){a.stage="Aguardando o PB";a.detail="Abra o jogo pelo launcher oficial.";return;}
 Handle h(inspect(found));auto f=exe(h.h);
 if(!h.alive()||!mine(h.h)||!f.is_absolute()||!isGame(f.filename().u8string())){
  a.stage="PB sem acesso";a.detail="O Windows não confirmou o processo.";return;
 }
 auto path=f.parent_path();catalog.scanFolder(path);
 if(catalog.maps.empty()){a.stage="Catálogo indisponível";a.detail="Sem arquivos de cena reconhecidos na pasta Pack.";return;}
 if(!SetPropW(win,prop,reinterpret_cast<HANDLE>(ULONG_PTR(found)))){a.stage="Falha do observador";return;}
 game.reset(h.take());pid=found;root=path;detector={};history.begin(t,pid);a.log=true;
 a.stage="Identificando mapa";a.detail=to_string(catalog.maps.size())+" cenas · "+to_string(catalog.textured)+" mapas com textura.";
 a.last="Aguardando eventos do Windows.";event("PB · PID "+to_string(pid)+" · "+a.detail);
}
static void receive(UINT type,WPARAM wp,LPARAM lp){
 if(!a.enabled||!pid||wp!=pid||!game.alive())return;
 if(type==watchMsg){
  ready=lp==0||lp==ERROR_MORE_DATA;
  a.last=!lp?"Leitura de pacotes disponível.":ready?"Perda de eventos.":"Eventos indisponíveis · Windows "+to_string(lp);
  if(lp)record("AIC",ready?"perda":"indisponivel");
  if(!ready){a.stage="Observador indisponível";a.detail=a.last;finish(true);releaseRam();}
  event(a.last);return;
 }
 if(!ready)return;
 auto s=catalog.find(U(lp));if(!s.part)return;
 ++a.opened;
 if(s.part==Lobby){record("PB","lobby");if(job)job->p.stop=true;releaseRam();}
 else{
  record("PB","abrir",s.name,s.part);
  if(job&&job->name!=s.name&&(s.part==Scene||s.part==Preview))job->p.stop=true;
  if(s.part==Textures)event("PB abriu textura · "+s.name);
 }
 detector.input(s,GetTickCount64());
}
static void report(){
 auto &d=detector;string phase="incerto";
 switch(d.phase){
  case Phase::Menu:a.stage=d.explicitMenu?"Pacote de lobby":"Lobby ou menu provável";a.detail=d.hint.empty()?"Aguardando o próximo mapa.":"Prévia · "+d.hint;phase="lobby";break;
  case Phase::Playing:a.stage=d.name;a.detail="Partida provável · pacotes identificados.";phase="partida";break;
  case Phase::Loading:a.stage=d.name;a.detail="Pacotes do mapa detectados.";phase="carregando";break;
  default:a.stage="PB aberto";a.detail=d.name.empty()?"Aguardando pacotes de mapa.":"Conferindo "+d.name+"…";break;
 }
 string k=a.stage+" · "+a.detail;
 if(k!=prev){prev=k;event(k);if(!d.explicitMenu)record("INFERENCIA",phase,d.name);}
}
static void tick(){
 if(!a.enabled||exiting)return;
 try{
  if(!helper.alive()){off();a.block="Observador encerrado. Confira a autorização do Windows.";status(a.block,true);return;}
  finish();U t=GetTickCount64();
  if(pid&&!game.alive()){event("PB fechado.");idle();}
  if(!pid){if(!paused)attach(t);return;}
  if(!ready)return;
  bool focus=!paused&&foregroundPid()==pid;int cursor=-1;CURSORINFO ci{};ci.cbSize=sizeof(ci);
  if(focus&&GetCursorInfo(&ci))cursor=ci.flags&CURSOR_SHOWING?1:ci.flags==0?0:-1;
  auto& d=detector;d.tick(t,focus,cursor);report();auto n=d.request(t);
  if(held){
   auto ram=memory();
   if(paused||!a.ram||t>=heldAt+900000||ram.free<=reserveRam(ram)+128*MiB||
      (!n.empty()&&n!=heldName)||(d.phase==Phase::Loading&&d.name!=heldName)||(d.phase==Phase::Menu&&d.hint!=heldName))releaseRam();
  }
  if(job&&(paused||(d.phase==Phase::Loading&&job->name!=d.name)||(d.phase==Phase::Playing&&job->p.done<job->p.total)))job->p.stop=true;
  if(!paused&&!modal&&!m.busy())startRead(n,t);
 }catch(...){off();a.block="Leitura interrompida. Confira a pasta do jogo.";status(a.block,true);}
}
static void logs(const vector<string>& events,bool fast){
 wstring msg=fast?L"FastMap Auto\n":L"Sistema\n";
 for(auto& e:events)msg+=L"\n"+wide(e);
 if(fast)msg+=L"\n\nLobby e partida são estimativas. Aberturas de pacotes não medem o tempo de entrada.";
 alert(msg);
}
static void testRam(){
 if(job||held){status("Aguarde o fim da leitura ou libere a RAM.");return;}
 bool ok=false;try{Trial t;ok=t.run();}catch(...){}
 event(ok?"Teste de 1 MiB aprovado":"Teste sem confirmação");
 alert(ok?L"O Boost leu, fixou e liberou 1 MiB de textura de teste. O limite disponível para os mapas pode variar."
         :L"A fixação de teste não foi confirmada. A pré-leitura pode funcionar mesmo sem fixar a memória.",MB_OK|(ok?MB_ICONINFORMATION:MB_ICONWARNING));
}
}
