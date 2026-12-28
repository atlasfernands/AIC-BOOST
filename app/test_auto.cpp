#include "texture.hpp"
#include <iostream>
#include <fstream>
using namespace aic;
using namespace aic::fm;
static int total=0;
static void check(bool ok,const string& message){
 if(!ok)throw runtime_error(message);++total;cout<<"OK  "<<message<<"\n";
}
struct Fixture{
 Path root=fs::absolute("dados-auto-"+to_string(Clock::now().time_since_epoch().count()));
 Fixture(){if(!fs::create_directory(root)||!fs::create_directory(root/"Pack"))throw runtime_error("Falha ao criar teste.");}
 ~Fixture(){error_code ec;fs::remove_all(root,ec);}
 void add(string n,U bytes){
  auto p=root/"Pack"/(n+".i3Pack");
  ofstream f(p,ios::binary);if(!f.seekp(bytes-1).put('A'))throw runtime_error("Erro no arquivo de teste");
 }
};
int main(){
 try{
 Fixture f;
 for(auto item:vector<pair<string,U>>{{"_Scene",204950},{"_SubData",526403},{"",7868764},{"_Textures",29595516},
  {"_Col_Hero",427458},{"_Col",1705139},{"_Environment",8623984},{"_TabMinimap",263357}})
  f.add("NPort"+item.first,item.second);
 for(string n:{"Port_Scene","Port_Texture_01","Port_Textures2","Port","NPortExtra_Textures","Orfa_Scene","Lobby_Scene","UI_Lobby","Outro_Textures","NPort_Arquivo"})f.add(n,128);
 Index ix;ix.scanFolder(f.root);
 auto sig=[&](string name){return ix.find(idOf(name+".i3pack"));};
 check(ix.maps.size()==3&&ix.textured==2,"Cenas com e sem textura");
 check(sig("loBBy_Scene").part==Lobby&&sig("UI_Lobby").part==Lobby,"Pacotes de menu separados dos mapas");
 check(!sig("NPortExtra_Textures").part&&!sig("NPort_Arquivo").part&&!sig("Outro_Textures").part,"Prefixos parecidos e arquivos órfãos ignorados");
 check(sig("NPORT_Scene").name=="NPort"&&sig("port").name=="Port","Mapas separados por nome");
 check(!idOf("../NPort.i3Pack")&&!idOf("Pack\\a")&&!known("n.port"),"Rejeição de caminhos e nomes inválidos");
 auto& np=ix.maps.at("nport");auto b=setup(f.root,np,96*MiB);
 auto& p=b.data.plan;
 check(b.measured&&p.spans.size()==33&&p.count==8&&p.bytes==43011967,"Perfil NPort de 33 faixas em oito pacotes");
 check(b.data.inv.files.at(p.spans[0].file).path.filename()=="NPort_Textures.i3Pack"&&b.textures>0,"Textura de NPort primeiro");
 Progress pro;auto mem=[](){return Mem{8*GiB,4*GiB};};
 auto r=warm(f.root,b.data.inv,p,pro,mem);
 check(!r.errors&&r.bytes==43011967&&r.files==8&&pro.done==p.bytes,"Pré-leitura real de 43.011.967 bytes sintéticos");
 Progress lowram;auto l=warm(f.root,b.data.inv,p,lowram,[]{return Mem{8*GiB,MiB};});
 check(!l.bytes&&l.pressure,"Interrupção por falta de RAM");
 Progress stop;stop.stop=true;auto c=warm(f.root,b.data.inv,p,stop,mem);
 check(!c.bytes&&c.stopped,"Cancelamento antes da leitura");
 check(readOutcome(r,p.bytes,false,false)==ReadState::Complete,"Só exibe concluído com todos os bytes");
 check(readOutcome(l,p.bytes,false,false)==ReadState::Partial,"Pressão de memória não vira sucesso");
 check(readOutcome(c,p.bytes,false,false)==ReadState::Cancelled,"Cancelamento não vira sucesso");
 check(readOutcome(r,p.bytes,true,false)==ReadState::Error,"Falha explícita não vira sucesso");
 check(readOutcome(Result{},0,false,false)==ReadState::Partial,"Zero bytes não vira sucesso");
 auto pt=setup(f.root,ix.maps.at("port"),MiB);
 check(pt.textures==256&&pt.data.plan.bytes==512&&pt.data.plan.spans.front().file==0,"Texturas numeradas e mapa alternativo");
 auto rejects=[&](const Files& v,U limit){try{setup(f.root,v,limit);return false;}catch(const runtime_error&){return true;}};
 check(rejects(ix.maps.at("orfa"),MiB),"Cena sem textura não inicia leitura automática");
 check(rejects(ix.maps.at("port"),128)&&rejects(np,0),"Recusa de textura fora do orçamento");
 auto altered=np;altered.name="Outro";altered.list[Textures][0]=f.root/"arquivo.i3Pack";
 check(rejects(altered,MiB),"Restrição de pacotes à pasta Pack");
 f.add("NPort_Scene",204951);
 auto remade=setup(f.root,np,96*MiB);
 check(!remade.measured&&remade.data.plan.bytes!=43011967,"Mudança do tamanho invalida o plano medido");
 fs::remove(f.root/"Pack"/"NPort_Textures.i3Pack");
 check(rejects(np,96*MiB),"Arquivo removido depois do catálogo");
 check(pinBudget(mem())==64*MiB&&pinBudget({4*GiB,3*GiB})==32*MiB&&pinBudget({8*GiB,GiB})==0,"Limite adaptativo de fixação");
 Detector d;d.tick(1,true,1);d.tick(2600,true,1);
 check(d.phase==Phase::Menu&&!d.explicitMenu,"Cursor visível sugere menu");
 d.input(sig("NPort_TabMinimap"),3200);check(d.request(3600).empty()&&d.request(4250)=="NPort","Espera por prévia estável");
 d.tick(4260,false,0);check(d.request(4300).empty(),"Sem leitura nova fora de foco");
 d.tick(4400,true,0);d.input(sig("NPort_Scene"),4500);
 check(d.phase==Phase::Possible&&d.request(4500).empty()&&d.request(4900)=="NPort","Cena isolada aguarda antes de preparar");
 d.input(sig("NPort_SubData"),5000);
 check(d.phase==Phase::Loading&&d.request(5100)=="NPort","Dois pacotes corroboram o carregamento");
 d.tick(5100,true,0);d.tick(6400,true,0);
 check(d.phase==Phase::Playing&&d.request(6500).empty(),"Partida provável não reinicia leituras");
 d.input(sig("UI_Lobby"),7000);check(d.phase==Phase::Menu&&d.explicitMenu&&d.name.empty(),"Volta ao lobby");
 d.input(sig("Port_Scene"),7100);d.input(sig("NPort_Scene"),7200);d.input(sig("NPort_SubData"),7300);
 check(d.request(7400).empty(),"Abertura em sequência de múltiplos mapas restringe a leitura");
 d.tick(60000,true,0);check(d.phase==Phase::Waiting,"Expiração da hipótese de carregamento");
 Log log;log.begin(1000,1234);log.put(1100,"PB","lobby");log.put(2000,"PB","abrir","NPort",Preview);
 log.put(3500,"AIC","ler","NPort");log.put(3900,"AIC","completo","NPort",0,r.bytes);
 log.put(4300,"PB","abrir","NPort",Scene);log.put(4500,"PB","abrir","NPort",Sub);
 log.put(4700,"PB","abrir","NPort",Textures);log.put(6500,"INFERENCIA","partida","NPort");log.stop(9000);
 check(log.rows.size()==10&&log.csv().find("43011967")!=string::npos,"CSV distingue eventos do PB, do AIC e inferências");
 ofstream("exemplo-sintetico.csv",ios::binary)<<log.csv();
 log.begin(10000,1500);for(U i=0;i<8300;++i)log.put(10100+i,"PB","lobby");
 check(log.rows.size()==8192&&log.csv().find(",perda,")!=string::npos,"Rotação do histórico marca perda");
 cout<<total<<" verificações automáticas concluídas.\n";
 return 0;
 }catch(const exception& e){cerr<<"FALHA  "<<e.what()<<"\n";return 1;}
}
