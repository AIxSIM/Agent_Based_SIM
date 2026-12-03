#ifndef SALT_CORE_TRAFFIC_STATE_H
#define SALT_CORE_TRAFFIC_STATE_H
// C3: opt-in traffic STATE outputs. Independent of diagnostic-event counters.
#include <Object/NetworkManager.h>
#include <Object/VehicleManager.h>
#include <Object/Network/CellInterface.h>
#include <Object/Network/Link.h>
#include <SimScenarioInfo.h>
#include <json/json.h>
#include <boost/filesystem.hpp>
#include <map>
#include <array>
#include <cstdint>
#include <set>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <memory>
#include <cstdlib>
#include <cstdio>
#include <limits>
namespace SALT { namespace corestate {
inline std::string csv(const std::string& s) { std::string r="\"";for(char c:s){r+=c;if(c=='\"')r+='\"';}return r+'\"'; }
struct Population { SALTTime depart=0, terminalAt=-1; std::string type,terminal; bool departed=false; std::uintptr_t identity=0; };
struct Queues { long long volume=0,running=0,waiting=0,receiving=0,pending=0,cells=0; };
struct LinkState {
 Link* link=nullptr; long long resident=0,opening=0; SALTTime at=0;
 uint64_t in=0,out=0,depart=0,arrive=0,transferIn=0,transferOut=0,virtualIn=0,virtualOut=0;
 long double area=0;
 void integrate(SALTTime t){if(t<at)throw std::runtime_error("C3 nonmonotonic residence event");area+=static_cast<long double>(resident)*(t-at);at=t;}
 void reset(SALTTime t){opening=resident;at=t;in=out=depart=arrive=transferIn=transferOut=virtualIn=virtualOut=0;area=0;}
};
struct Position {std::string queue;CellInterface* physical=nullptr;CellInterface* target=nullptr;int occurrences=0;};
// Immutable value snapshots; no Core object pointers escape via the API.
struct CompletedLinkStats {
 std::string linkID,coverage;bool hasValues=false,meanResidentAvailable=false;
 uint64_t in=0,out=0,depart=0,arrive=0,transferIn=0,transferOut=0,virtualIn=0,virtualOut=0;
 long long opening=0,resident=0,running=0,waiting=0,receiving=0,pending=0;
 double meanResident=0;
};
struct CompletedWindow {
 std::string coverage;
 SALTTime start=-1,end=-1,nominal=-1;uint64_t samples=0;
 std::map<std::string,CompletedLinkStats> links;
};
struct Context {
 NetworkManager* nm=nullptr;VehicleManager* vm=nullptr;
 bool active=false,valid=true,finished=false,frame=false,window=false,gap=false;
 SALTTime begin=0,end=0,current=-1,last=-1,start=0,nominal=0;int period=0;
 uint64_t samples=0,duplicateIds=0;char error[160]{};
 std::string dir;std::map<std::string,LinkState> links;std::map<std::string,Population> population;
 std::ofstream state;
 std::shared_ptr<const CompletedWindow> completed;
 std::shared_ptr<const CompletedWindow> completedWindow()const{return std::atomic_load(&completed);}
 void fail(const char* why) noexcept {valid=false;std::snprintf(error,sizeof(error),"%s",why);std::fprintf(stderr,"[CoreTrafficState] INCOMPLETE: %s\n",error);}
 void registerVehicle(VehicleInterface* v){
  if(!v)return;
  const std::string id=v->getMyName();auto found=population.find(id);
  if(found!=population.end()){if(found->second.identity!=reinterpret_cast<std::uintptr_t>(v)){++duplicateIds;fail("C3 duplicate loaded vehicle ID");}return;}
  Population p;p.identity=reinterpret_cast<std::uintptr_t>(v);p.depart=v->getMyDepartTime();p.type=v->getMyType()==COMMON?"C":(v->getMyType()==SPECIAL?"E":"UNKNOWN");population.emplace(id,p);
 }
 std::map<std::string,Queues> queues(){
  std::map<std::string,Queues> q;for(const auto& x:links)q[x.first];
  for(auto c:nm->getValidCellList()) {auto& a=q[c->getMyLink()->getID()];a.cells++;a.volume+=c->getMyCurrentVolume();a.running+=c->getMyCurrentRunningVolume();a.waiting+=c->getMyCurrentWaitingVolume();a.receiving+=c->getMyCurrentReceivingVolume();a.pending+=c->getMyCurrentPendingVolume();}
  return q;
 }
 void init(SimScenarioInfo* s,NetworkManager* n,VehicleManager* v){
  nm=n;vm=v;begin=s->simbegin;end=s->simend;period=s->outputperiod;dir=s->outputDir;
  if(begin<0||end<begin||end==std::numeric_limits<SALTTime>::max()||period<=0)throw std::runtime_error("C3 invalid range/period");
#ifdef DISTRIBUTED
  throw std::runtime_error("C3 state observation requires standalone runtime");
#endif
  boost::filesystem::create_directories(dir);
  for(const char* f:{"LinkState.csv","VehicleState.csv","NonArrivalByLink.csv","VehicleConservation.json"})
   if(boost::filesystem::exists(dir+"/"+f))throw std::runtime_error("C3 output collision");
  state.open(dir+"/LinkState.csv");if(!state)throw std::runtime_error("C3 LinkState open");
  state<<"window_start,window_end_exclusive,nominal_window_start,link_id,coverage,samples,link_inflow,link_outflow,departures,transfer_in,transfer_out,terminal_arrivals,virtual_in,virtual_out,resident_start,resident_end,mean_resident,running_q_end,waiting_q_end,receiving_q_end,pending_q_end\n";
  for(auto link:nm->getLinkList()){LinkState x;x.link=link;links.emplace(link->getID(),x);}
  for(auto x:vm->getStandbyList())registerVehicle(x);for(auto x:vm->getRunningSet())registerVehicle(x);
  active=true;
 }
 void startStep(SALTTime t){
  if(t<begin)return;
  if(frame)throw std::runtime_error("C3 previous Step incomplete");
  if(t>end)throw std::runtime_error("C3 Step exceeds configured end");
  current=t;frame=true;
  if(!window){
   start=t;nominal=begin+((t-begin)/period)*period;gap=(start!=nominal);samples=0;
   auto q=queues();for(auto& x:links){x.second.resident=q[x.first].volume;x.second.reset(t);}window=true;
  }
  if(last>=0&&t!=last+1)gap=true;
 }
 void event(Link* link,SALTTime t,int delta,const char* kind){
  if(!frame||t<begin)return;
  if(t!=current||!link)throw std::runtime_error("C3 event outside current Step");
  auto& x=links.at(link->getID());x.integrate(t);x.resident+=delta;
  if(x.resident<0)throw std::runtime_error("C3 negative resident balance");
  if(delta>0)++x.in;else ++x.out;
  const std::string k(kind);
  if(k=="DEPART")++x.depart;else if(k=="ARRIVE")++x.arrive;
  else if(k=="TRANSFER"){if(delta>0)++x.transferIn;else ++x.transferOut;}
  else if(k=="VIRTUAL"){if(delta>0)++x.virtualIn;else ++x.virtualOut;}
 }
 void flush(SALTTime exclusive,bool early){
  if(!window)return;
  auto q=queues();
  std::shared_ptr<CompletedWindow> next;
  if(!early){next.reset(new CompletedWindow());next->start=start;next->end=exclusive;next->nominal=nominal;next->samples=samples;next->coverage=gap?"GAP":"OBSERVED";}
  for(auto& item:links){auto& x=item.second;const auto& a=q.at(item.first);x.integrate(exclusive);
   const bool correct=x.resident==a.volume && x.opening+static_cast<long long>(x.in)-static_cast<long long>(x.out)==a.volume;
   if(!correct)fail("C3 Link residence conservation mismatch");
   std::string coverage=!a.cells?"NO_PHYSICAL_CELLS":(!valid?"INCOMPLETE":(gap?"GAP":(early?"EARLY_CLOSE":"OBSERVED")));
   const bool hasMean=a.cells&&valid&&!gap&&samples==uint64_t(exclusive-start);
   const long double mean=hasMean?x.area/(exclusive-start):0;
   if(next){CompletedLinkStats r;r.linkID=item.first;r.coverage=coverage;r.hasValues=a.cells;r.meanResidentAvailable=hasMean;
    if(a.cells){r.in=x.in;r.out=x.out;r.depart=x.depart;r.arrive=x.arrive;r.transferIn=x.transferIn;r.transferOut=x.transferOut;r.virtualIn=x.virtualIn;r.virtualOut=x.virtualOut;r.opening=x.opening;r.resident=a.volume;r.meanResident=static_cast<double>(mean);r.running=a.running;r.waiting=a.waiting;r.receiving=a.receiving;r.pending=a.pending;}
    next->links.emplace(item.first,std::move(r));
   }
   state<<start<<','<<exclusive<<','<<nominal<<','<<csv(item.first)<<','<<coverage<<','<<samples<<',';
   if(a.cells){state<<x.in<<','<<x.out<<','<<x.depart<<','<<x.transferIn<<','<<x.transferOut<<','<<x.arrive<<','<<x.virtualIn<<','<<x.virtualOut<<','<<x.opening<<','<<a.volume<<',';
    if(hasMean)state<<std::setprecision(12)<<mean;
    state<<','<<a.running<<','<<a.waiting<<','<<a.receiving<<','<<a.pending;
   }else state<<",,,,,,,,,,,,,,";
   state<<'\n';
  }
  state.flush();if(!state)throw std::runtime_error("C3 LinkState write");
  // Publish all Links together only after successful existing CSV flush. Early Stop
  // retains the preceding completed interval; configured final partial is committed.
  if(next&&valid){std::shared_ptr<const CompletedWindow> published=next;std::atomic_store(&completed,published);}
  window=false;
 }
 void endStep(SALTTime t){
  if(t<begin)return;
  if(!frame||t!=current)throw std::runtime_error("C3 Step close mismatch");
  frame=false;last=t;++samples;
  if((t-begin+1)%period==0||t==end)flush(t+1,false);
 }
 void terminal(VehicleInterface* v,VehicleTerminationReason reason,SALTTime t){
  registerVehicle(v);auto& p=population.at(v->getMyName());
  if(!p.terminal.empty()){++duplicateIds;throw std::runtime_error("C3 duplicate terminal identity");}
  switch(reason){case VehicleTerminationReason::ARRIVED:p.terminal="ARRIVED";break;case VehicleTerminationReason::NO_VALID_ROUTE:p.terminal="NO_VALID_ROUTE";break;case VehicleTerminationReason::REROUTE_TIMEOUT:p.terminal="REROUTE_TIMEOUT";break;case VehicleTerminationReason::TELEPORT_FAILED:p.terminal="TELEPORT_FAILED";break;case VehicleTerminationReason::RECOVERY_LIMIT_EXCEEDED:p.terminal="RECOVERY_LIMIT_EXCEEDED";break;case VehicleTerminationReason::INVALID_ROUTE:p.terminal="INVALID_ROUTE";break;default:throw std::runtime_error("C3 invalid terminal reason");}
  p.terminalAt=t;
 }
 void census(){
  std::set<CellInterface*> liveCells;for(auto c:nm->getValidCellList())liveCells.insert(c);
  std::map<std::string,Position> positions;
  for(auto c:liveCells)c->visitTrafficState([&](VehicleInterface* v,const char* queue,CellInterface* physical){
   auto& p=positions[v->getMyName()];++p.occurrences;p.queue=queue;p.target=c;
   p.physical=(p.queue!="PENDING"&&liveCells.count(physical))?physical:nullptr;
  });
  std::map<std::string,VehicleInterface*> standby,running;
  uint64_t duplicateMembership=0;
  for(auto v:vm->getStandbyList()){registerVehicle(v);if(!standby.emplace(v->getMyName(),v).second)++duplicateMembership;}
  for(auto v:vm->getRunningSet()){registerVehicle(v);if(!running.emplace(v->getMyName(),v).second)++duplicateMembership;}
  std::ofstream vehicles(dir+"/VehicleState.csv"),spatial(dir+"/NonArrivalByLink.csv");
  if(!vehicles||!spatial)throw std::runtime_error("C3 census output open");
  vehicles<<"vehicle_id,vehicle_type,population_state,scheduled_departure,actually_departed,terminal_time,observation_step,location_state,physical_link,section,lane,target_link,position_status\n";
  spatial<<"link_id,running_with_physical_location,pending_assigned,receiving_target,observation_step,status\n";
  std::map<std::string,uint64_t> partition;std::map<std::string,std::array<uint64_t,3>> concentration;
  for(const auto& x:links)concentration[x.first]={{0,0,0}};
  uint64_t unknownPositions=0;
  for(const auto& item:population){const auto& id=item.first;const auto& v=item.second;std::string kind;
   const bool st=standby.count(id),rn=running.count(id),tr=!v.terminal.empty();
   if(int(st)+int(rn)+int(tr)!=1){kind="UNKNOWN";if(int(st)+int(rn)+int(tr)>1)++duplicateMembership;}
   else kind=tr?v.terminal:(st?"STANDBY":"RUNNING");
   ++partition[kind];vehicles<<csv(id)<<','<<v.type<<','<<kind<<','<<v.depart<<','<<int(v.departed)<<',';
   if(tr)vehicles<<v.terminalAt;vehicles<<','<<last<<',';
   auto found=positions.find(id);
   if(kind=="RUNNING"&&found!=positions.end()&&found->second.occurrences==1){
    const auto& p=found->second;vehicles<<p.queue<<',';
    if(p.physical){vehicles<<csv(p.physical->getMyLink()->getID())<<','<<p.physical->getSection()<<','<<p.physical->getLane();++concentration[p.physical->getMyLink()->getID()][0];}
    else{vehicles<<",,";++unknownPositions;}
    vehicles<<','<<csv(p.target->getMyLink()->getID())<<','<<(p.physical?"OBSERVED":"NO_PHYSICAL_POSITION")<<'\n';
    if(p.queue=="PENDING")++concentration[p.target->getMyLink()->getID()][1];
    if(p.queue=="RECEIVING")++concentration[p.target->getMyLink()->getID()][2];
   }else{
    const auto live=running.find(id);
    const bool virtualState=live!=running.end() && (live->second->getVirtualTransitState()==VirtualTransitState::IN_TRANSIT || live->second->getVirtualTransitState()==VirtualTransitState::READY_TO_REINSERT || live->second->getVirtualTransitState()==VirtualTransitState::REINSERTION_WAIT);
    std::string location=virtualState?"VIRTUAL_TRANSIT":"NOT_AVAILABLE";
    vehicles<<location<<",,,,,UNKNOWN\n";if(kind=="RUNNING")++unknownPositions;
    if(found!=positions.end()&&found->second.occurrences>1)++duplicateMembership;
   }
  }
  for(const auto& x:concentration){
   spatial<<csv(x.first)<<',';
   if(links.at(x.first).link->isExceptionalLink())spatial<<",,,"<<last<<",NO_PHYSICAL_CELLS\n";
   else spatial<<x.second[0]<<','<<x.second[1]<<','<<x.second[2]<<','<<last<<",OBSERVED\n";
  }
  vehicles.close();spatial.close();if(!vehicles||!spatial)throw std::runtime_error("C3 census write/close");
  uint64_t classified=0;for(const auto& x:partition)classified+=x.second;
  const bool conservation=classified==population.size()&&partition["UNKNOWN"]==0&&duplicateMembership==0&&duplicateIds==0&&partition["ARRIVED"]==vm->getTerminationCount(VehicleTerminationReason::ARRIVED);
  Json::Value summary;summary["schema"]="c3-core-traffic-state-v1";summary["status"]=valid&&conservation?"OBSERVED_KNOWN_POPULATION":"INCOMPLETE";
  summary["known_loaded_unique"]=Json::UInt64(population.size());summary["partition"]=Json::Value(Json::objectValue);for(const auto& x:partition)summary["partition"][x.first]=Json::UInt64(x.second);
  summary["known_population_conservation"]=conservation;summary["duplicate_membership"]=Json::UInt64(duplicateMembership);summary["duplicate_terminal_identities"]=Json::UInt64(duplicateIds);
  summary["running_positions_unavailable"]=Json::UInt64(unknownPositions);summary["input_total_unique"]=Json::Value();summary["policy_excluded"]=Json::Value();summary["input_population_coverage"]="LOADED_VEHICLES_ONLY; unloaded/parser-excluded input IDs NOT_OBSERVED";
  summary["execution_observation"]=last>=0?"COMPLETED_STEPS_OBSERVED":"NO_COMPLETED_STEPS";summary["last_completed_step"]=last;summary["interrupted_step"]=frame;summary["configured_begin"]=begin;summary["configured_end"]=end;summary["observer_valid"]=valid;summary["error"]=error;
  std::ofstream f(dir+"/VehicleConservation.json");Json::StreamWriterBuilder writer;f<<Json::writeString(writer,summary)<<'\n';f.close();if(!f)throw std::runtime_error("C3 summary write/close");
 }
 void finish(){if(finished)return;if(frame){gap=true;fail("C3 interrupted Step");}if(window&&last>=start)flush(last+1,true);census();state.close();if(!state)throw std::runtime_error("C3 LinkState close");finished=true;active=false;}
};
inline std::unique_ptr<Context>& storage(){static std::unique_ptr<Context> value;return value;}
inline Context* context(){auto p=storage().get();return p&&p->active?p:nullptr;}
template<class F> inline void observe(F fn) noexcept {auto p=context();if(p&&p->valid)try{fn(*p);}catch(const std::exception& e){p->fail(e.what());}catch(...){p->fail("C3 observer exception");}}
inline void begin(SimScenarioInfo* s,NetworkManager* n,VehicleManager* v) noexcept {
 storage().reset();const char* flag=std::getenv("SALT_CORE_TRAFFIC_STATS");if(!flag||std::string(flag)=="0")return;
 if(std::string(flag)!="1"){std::fputs("[CoreTrafficState] invalid enable flag\n",stderr);return;}
 try{storage().reset(new Context());storage()->init(s,n,v);}catch(const std::exception& e){if(storage())storage()->fail(e.what());else std::fputs("[CoreTrafficState] allocation failed; observation unavailable\n",stderr);}
}
inline void startStep(SALTTime t) noexcept {observe([&](Context& c){c.startStep(t);});}
inline void endStep(SALTTime t) noexcept {observe([&](Context& c){c.endStep(t);});}
inline void registered(VehicleInterface* v) noexcept {observe([&](Context& c){c.registerVehicle(v);});}
inline void departed(VehicleInterface* v,Link* link,SALTTime t) noexcept {observe([&](Context& c){c.registerVehicle(v);c.population.at(v->getMyName()).departed=true;c.event(link,t,1,"DEPART");});}
inline void transfer(Link* from,Link* to,SALTTime t) noexcept {if(from==to)return;observe([&](Context& c){c.event(from,t,-1,"TRANSFER");c.event(to,t,1,"TRANSFER");});}
inline void virtualEvent(Link* link,SALTTime t,bool entering) noexcept {observe([&](Context& c){c.event(link,t,entering?1:-1,"VIRTUAL");});}
inline void terminal(VehicleInterface* v,VehicleTerminationReason why,SALTTime t,CellInterface* cell=nullptr) noexcept {observe([&](Context& c){c.terminal(v,why,t);if(why==VehicleTerminationReason::ARRIVED&&cell)c.event(cell->getMyLink(),t,-1,"ARRIVE");});}
inline void finish() noexcept {
 auto p=context();if(!p)return;
 try{p->finish();}catch(const std::exception& e){p->fail(e.what());}catch(...){p->fail("C3 finish error");}
 // Detach observation even after output failure, before Core owners are destroyed.
 p->state.close();p->active=false;p->finished=true;p->nm=nullptr;p->vm=nullptr;
}
}}
#endif
