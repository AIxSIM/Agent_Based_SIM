#ifndef SALT_ROUTE_DIAGNOSIS_H
#define SALT_ROUTE_DIAGNOSIS_H
#include <Object/Agent/VehicleInterface.h>
#include <Object/Agent/Route.h>
#include <Object/VehicleManager.h>
#include <Object/Network/CellInterface.h>
#include <Object/Network/Link.h>
#include <Object/NetworkManager.h>
#include <SimScenarioInfo.h>
#include <boost/filesystem.hpp>
#include <fstream>
#include <map>
#include <array>
#include <iomanip>
#include <set>
#include <sstream>
#include <memory>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <exception>
#include <cmath>
namespace SALT { namespace routeobs {
inline std::string csv(const std::string& x){std::string r="\"";for(char c:x){r+=c;if(c=='\"')r+='\"';}return r+'\"';}
inline std::vector<std::string> remaining(VehicleInterface* v){
 std::vector<std::string> out;if(!v||!v->getMyRoute())return out;auto r=v->getMyRoute();
 const long long start=static_cast<long long>(r->myLocalRouteOffset)+v->getMyLinkIndex();
 if(start<0||start>=static_cast<long long>(r->myGlobalRoute.size()))return out;
 out.assign(r->myGlobalRoute.begin()+start,r->myGlobalRoute.end());return out;
}
inline std::string joined(const std::vector<std::string>& v){std::ostringstream s;for(size_t i=0;i<v.size();++i){if(i)s<<' ';s<<v[i];}return s.str();}
inline const char* outcome(RouteReplacementOutcome x){switch(x){case RouteReplacementOutcome::CHANGED:return "CHANGED";case RouteReplacementOutcome::UNCHANGED:return "UNCHANGED";case RouteReplacementOutcome::DEFERRED_INTERLINK_TRANSFER:return "DEFERRED";case RouteReplacementOutcome::NO_CANDIDATE:return "NO_CANDIDATE";case RouteReplacementOutcome::CURRENT_CELL_UNRESOLVED:return "UNRESOLVED_CELL";case RouteReplacementOutcome::VALIDATION_FAILED:return "VALIDATION_FAILED";default:return "NOT_ATTEMPTED";}}
struct Context {
 bool enabled=false,costEnabled=false,batchActive=false;long long step=0;unsigned long long batch=0,attempts=0;std::ofstream routes,demand,cost;
 void fail()noexcept{std::fputs("[RouteDiagnosis] INCOMPLETE: output/observation failure\n",stderr);enabled=false;routes.close();demand.close();cost.close();}
 void begin(SimScenarioInfo* s){step=s->simbegin;const char* f=std::getenv("SALT_C3_ROUTE_DIAGNOSTICS");if(!f||std::strcmp(f,"1"))return;
  for(const char* name:{"RouteReassignment.csv","AssignedRouteDemand.csv","RoutingEdgeCosts.csv"})if(boost::filesystem::exists(s->outputDir+"/"+name))throw std::runtime_error("route diagnosis collision");
  routes.open(s->outputDir+"/RouteReassignment.csv");demand.open(s->outputDir+"/AssignedRouteDemand.csv");if(!routes||!demand)throw std::runtime_error("route diagnosis open");
  routes<<"schema_version,step,batch,origin,vehicle_id,vehicle_type,preferred_rs,outcome,route_link,physical_link,section,lane,position_status,candidate,old_remaining,new_remaining\n";
  demand<<"schema_version,step,batch,phase,link_id,assigned_remaining_vehicles,assigned_future_vehicles,remaining_route_occurrences,known_population,status\n";
  const char* c=std::getenv("SALT_C3_ROUTE_COSTS");costEnabled=c&&std::strcmp(c,"1")==0;
  if(costEnabled){cost.open(s->outputDir+"/RoutingEdgeCosts.csv");if(!cost)throw std::runtime_error("cost observation open");cost<<"schema_version,step,rs,from_link,to_link,edge_cost,finite,from_restriction,to_restriction\n";}
  enabled=true;
 }
 void snapshot(VehicleManager* vm,NetworkManager* nm,const char* phase){
  std::map<std::string,std::array<uint64_t,3>> counts;for(auto l:nm->getLinkList())counts[l->getID()]={{0,0,0}};
  std::map<std::string,VehicleInterface*> vehicles;for(auto v:vm->getStandbyList())vehicles.emplace(v->getMyName(),v);for(auto v:vm->getRunningSet())vehicles.emplace(v->getMyName(),v);
  uint64_t unknown=0;
  for(const auto& p:vehicles){auto path=remaining(p.second);if(path.empty()){++unknown;continue;}std::set<std::string> all(path.begin(),path.end()),future(path.begin()+1,path.end());
   for(const auto& id:all)++counts[id][0];for(const auto& id:future)++counts[id][1];for(const auto& id:path)++counts[id][2];
  }
  for(const auto& p:counts)demand<<"1,"<<step<<','<<batch<<','<<phase<<','<<csv(p.first)<<','<<p.second[0]<<','<<p.second[1]<<','<<p.second[2]<<','<<vehicles.size()<<','<<(unknown?"ROUTE_IDENTITY_INCOMPLETE":"OBSERVED")<<'\n';
  demand.flush();if(!demand)throw std::runtime_error("demand observation write");
 }
};
inline std::unique_ptr<Context>& storage(){static std::unique_ptr<Context> c;return c;}
inline Context* context(){auto c=storage().get();return c&&c->enabled?c:nullptr;}
template<class F>inline void observe(F fn)noexcept{auto c=context();if(c)try{fn(*c);}catch(...){c->fail();}}
inline void begin(SimScenarioInfo* s)noexcept{try{storage().reset(new Context());storage()->begin(s);}catch(...){if(storage())storage()->fail();}}
inline void tick(long long t)noexcept{observe([&](Context& c){c.step=t;});}
inline void finish()noexcept{auto c=storage().get();if(!c)return;c->routes.close();c->demand.close();c->cost.close();c->enabled=false;}
struct Batch {
 VehicleManager* vm;NetworkManager* nm;bool active=false;
 Batch(VehicleManager* v,NetworkManager* n,long long t):vm(v),nm(n){observe([&](Context& c){c.step=t;++c.batch;c.batchActive=true;c.snapshot(vm,nm,"BEFORE");active=true;});}
 ~Batch(){if(active)observe([&](Context& c){c.snapshot(vm,nm,std::uncaught_exception()?"AFTER_EXCEPTION":"AFTER");c.batchActive=false;});}
};
struct Attempt {
 VehicleInterface* v;bool active=false;std::vector<std::string> before;std::string physical,candidate;int section=-1,lane=-1,preference=-1;
 explicit Attempt(VehicleInterface* vehicle):v(vehicle){observe([&](Context& c){before=remaining(v);active=true;++c.attempts;});}
 void position(CellInterface* cell)noexcept{if(!active||!cell)return;try{physical=cell->getMyLink()->getID();section=cell->getSection();lane=cell->getLane();}catch(...){if(context())context()->fail();}}
 void proposed(const std::string& p,int rs)noexcept{if(!active)return;try{candidate=p;preference=rs;}catch(...){if(context())context()->fail();}}
 ~Attempt(){if(active)observe([&](Context& c){const auto after=remaining(v);c.routes<<"1,"<<c.step<<','<<c.batch<<','<<(c.batchActive?"MPDUA_BATCH":"UNSCOPED_CALL")<<','<<csv(v->getMyName())<<','<<(v->getMyType()==COMMON?"C":(v->getMyType()==SPECIAL?"E":"UNKNOWN"))<<','<<preference<<','<<(std::uncaught_exception()?"EXCEPTION":outcome(v->getLastRouteReplacementOutcome()))<<','<<csv(before.empty()?"":before.front())<<','<<csv(physical)<<','<<section<<','<<lane<<','<<(physical.empty()?"NOT_OBSERVED":"EXISTING_RESOLVED_CELL")<<','<<csv(candidate)<<','<<csv(joined(before))<<','<<csv(joined(after))<<'\n';c.routes.flush();if(!c.routes)throw std::runtime_error("route observation write");});}
};
inline bool costsEnabled()noexcept{auto c=context();return c&&c->costEnabled;}
inline void edgeCost(long long t,int rs,Link* from,Link* to,double weight)noexcept{observe([&](Context& c){if(!c.costEnabled||!from||!to)return;c.cost<<"1,"<<t<<','<<rs<<','<<csv(from->getID())<<','<<csv(to->getID())<<',';if(std::isfinite(weight))c.cost<<std::setprecision(17)<<weight;c.cost<<','<<std::isfinite(weight)<<','<<int(from->getMyACState())<<','<<int(to->getMyACState())<<'\n';if(!c.cost)throw std::runtime_error("cost observation write");});}
inline void flushCosts()noexcept{observe([](Context& c){if(c.costEnabled){c.cost.flush();if(!c.cost)throw std::runtime_error("cost flush");}});}
}}
#endif
