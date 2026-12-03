#ifndef SALT_TRAFFIC_OBSERVABILITY_H
#define SALT_TRAFFIC_OBSERVABILITY_H
#include <Object/Network/Link.h>
#include <array>
#include <algorithm>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <limits>
#include <map>
#include <tuple>
#include <fcntl.h>
#include <unistd.h>

namespace SALT { namespace trafficobs {
enum Event {
 RECEIVE_TIMEOUT_CONDITION, RECEIVE_TIMEOUT_COMMITTED,
 DEPART_TIMEOUT_CONDITION, DEPART_TIMEOUT_COMMITTED,
 CELL_RECEIVE_COMMITTED, CELL_DEPART_COMMITTED, ROLLBACK_COMMITTED,
 ROLLBACK_CHECKED_HEAD, ROLLBACK_UNCHECKED_TAIL,
 RESTRICTED_WAIT_ATTEMPT, RESTRICTED_WAIT_STARTED,
 VT_REQUEST_ACCEPTED, VT_STARTED, VT_COMPLETED, VT_FAILED, VT_EXHAUSTED,
 ROUTING_REBUILD_REQUESTED, ROUTING_REBUILD_COMPLETED,
 ROUTING_ALLOCATION_REQUESTED, ROUTING_ALLOCATION_COMPLETED,
 ROUTE_CHANGED, ROUTE_UNCHANGED, ROUTE_DEFERRED, ROUTE_NO_CANDIDATE,
 ROUTE_UNRESOLVED_CELL, ROUTE_VALIDATION_FAILED,
 RECEIVE_PASS_BUDGET_REJECTED, RECEIVE_ROOM_REJECTED, RECEIVE_RESTRICTION_REJECTED, SIGNAL_SEND_BLOCKED, EVENT_COUNT
};
inline const char* name(Event e) {
 static const char* n[]={"RECEIVE_TIMEOUT_CONDITION","RECEIVE_TIMEOUT_COMMITTED",
 "DEPART_TIMEOUT_CONDITION","DEPART_TIMEOUT_COMMITTED","CELL_RECEIVE_COMMITTED",
 "CELL_DEPART_COMMITTED","ROLLBACK_COMMITTED","ROLLBACK_CHECKED_HEAD",
 "ROLLBACK_UNCHECKED_TAIL","RESTRICTED_WAIT_ATTEMPT","RESTRICTED_WAIT_STARTED",
 "VT_REQUEST_ACCEPTED","VT_STARTED","VT_COMPLETED","VT_FAILED","VT_EXHAUSTED",
 "ROUTING_REBUILD_REQUESTED","ROUTING_REBUILD_COMPLETED","ROUTING_ALLOCATION_REQUESTED",
 "ROUTING_ALLOCATION_COMPLETED","ROUTE_CHANGED","ROUTE_UNCHANGED","ROUTE_DEFERRED",
 "ROUTE_NO_CANDIDATE","ROUTE_UNRESOLVED_CELL","ROUTE_VALIDATION_FAILED",
 "RECEIVE_PASS_BUDGET_REJECTED","RECEIVE_ROOM_REJECTED","RECEIVE_RESTRICTION_REJECTED","SIGNAL_SEND_BLOCKED"};
 return n[static_cast<unsigned>(e)];
}
class Context {
 bool enabled_=false, saturated_=false, unmapped_=false;
 FILE* file_=nullptr;FILE* pairs_=nullptr;
 using Pair=std::tuple<int,std::size_t,std::size_t,int,int,int,int>;
 std::map<Pair,std::uint64_t> paired_;
 long long completed_=-1,lastEvent_=-1,outputEnd_=0;std::uint64_t samples_=0;
 long long now_=0, start_=0, width_=600;
 std::string run_;
 std::unordered_map<const Link*,std::size_t> ordinal_;
 std::vector<std::string> links_;
 std::vector<std::uint64_t> counts_;
 std::array<std::uint64_t,EVENT_COUNT> totals_{};
 static std::string csv(const std::string& s) {
  std::string r="\""; for(char c:s){if(c=='\"')r+='\"';r+=c;}return r+'\"';
 }
 void error(const char* why) noexcept {
  std::fprintf(stderr,"[TrafficObservability] INCOMPLETE: %s\n",why);
  enabled_=false;if(file_){std::fclose(file_);file_=nullptr;}if(pairs_){std::fclose(pairs_);pairs_=nullptr;}
 }
 static void increment(std::uint64_t& v,bool& saturated) noexcept {
  if(v==std::numeric_limits<std::uint64_t>::max())saturated=true;else ++v;
 }
 void row(Event e,const std::string& link,std::uint64_t count,const char* status) {
  const char* validity=saturated_?"SATURATED":(unmapped_?"UNMAPPED_LINK":"COMPLETE");
  if(std::fprintf(file_,"2,%s,%s,%s,%lld,%lld,%llu,,NOT_COLLECTED,%s,%s,%lld,%llu\n",
   csv(run_).c_str(),name(e),csv(link).c_str(),start_,outputEnd_,
   static_cast<unsigned long long>(count),status,validity,now_,static_cast<unsigned long long>(samples_))<0)error("write failure");
 }
 void flush(const char* status) {
  for(int e=0;file_&&e<EVENT_COUNT;++e)row(static_cast<Event>(e),"*",totals_[e],status);
  for(std::size_t k=0;file_&&k<links_.size();++k)
   for(int e=0;file_&&e<EVENT_COUNT;++e)if(counts_[k*EVENT_COUNT+e])
    row(static_cast<Event>(e),links_[k],counts_[k*EVENT_COUNT+e],status);
  for(const auto& x:paired_) {if(!pairs_)break;const auto& k=x.first;
   if(std::fprintf(pairs_,"2,%s,%s,%s,%s,%d,%d,%d,%d,%s,%lld,%lld,%llu,NOT_COLLECTED,%s,%llu\n",
    csv(run_).c_str(),name(static_cast<Event>(std::get<0>(k))),csv(links_[std::get<1>(k)]).c_str(),csv(links_[std::get<2>(k)]).c_str(),
    std::get<3>(k),std::get<4>(k),std::get<5>(k),std::get<6>(k),std::get<1>(k)==std::get<2>(k)?"INTERNAL":"BOUNDARY",
    start_,outputEnd_,static_cast<unsigned long long>(x.second),status,static_cast<unsigned long long>(samples_))<0)error("pair write failure");
  }
  if(pairs_&&std::fflush(pairs_)!=0)error("pair flush failure");
  paired_.clear();samples_=0;
  if(file_&&(std::fflush(file_)!=0||std::ferror(file_)))error("flush failure");
  std::fill(counts_.begin(),counts_.end(),0);totals_.fill(0);saturated_=unmapped_=false;
 }
public:
 Context()=default;
 Context(const Context&)=delete;Context& operator=(const Context&)=delete;
 ~Context(){finish();}
 bool enabled()const noexcept{return enabled_;}
 long long step()const noexcept{return now_;}
 void begin(const std::vector<Link*>& links,long long first=0,long long period=600) noexcept {
  finish();now_=start_=first;width_=period;completed_=lastEvent_=-1;samples_=0;paired_.clear();saturated_=unmapped_=false;
  ordinal_.clear();links_.clear();counts_.clear();totals_.fill(0);
  const char* flag=std::getenv("SALT_TRAFFIC_OBSERVABILITY");
  if(!flag||std::strcmp(flag,"1")!=0)return;
  try {
   if(first<0||period<1||period>86400){error("invalid initial time/window");return;}
   const char* p=std::getenv("SALT_TRAFFIC_OBSERVABILITY_FILE");
   if(!p||p[0]!='/'){error("absolute output path required");return;}
   const char* w=std::getenv("SALT_TRAFFIC_OBSERVABILITY_WINDOW");
   if(w){char* end=nullptr;long long n=std::strtoll(w,&end,10);if(!end||*end||n<1||n>86400){error("invalid window");return;}width_=n;}
   const char* run=std::getenv("SALT_TRAFFIC_OBSERVABILITY_RUN_ID");run_=run?run:"run";
   links_.push_back("@NO_LINK");std::unordered_set<std::string> ids;
   for(auto* l:links){if(!l||!ids.insert(l->getID()).second){error("invalid Link binding");return;}
    ordinal_[l]=links_.size();links_.push_back(l->getID());}
   counts_.assign(links_.size()*EVENT_COUNT,0);
   int fd=::open(p,O_WRONLY|O_CREAT|O_EXCL,0644);
   if(fd<0){error("exclusive output create failed");return;}
   file_=::fdopen(fd,"w");if(!file_){::close(fd);error("fdopen failed");return;}
   if(std::fprintf(file_,"schema_version,run_id,event_type,link_id,window_start,window_end_exclusive,event_count,unique_vehicle_count,unique_vehicle_status,window_status,diagnostic_status,flush_step,observed_steps\n")<0){error("header failure");return;}
   const char* pairFlag=std::getenv("SALT_C3_RECEIVING_PAIRS");
   if(pairFlag&&std::strcmp(pairFlag,"1")==0){
    std::string path=std::string(p)+".pairs.csv";int pairfd=::open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL,0644);
    if(pairfd<0){error("pair exclusive create failed");return;}pairs_=::fdopen(pairfd,"w");if(!pairs_){::close(pairfd);error("pair fdopen");return;}
    if(std::fprintf(pairs_,"schema_version,run_id,event_type,source_link,target_link,source_section,source_lane,target_section,target_lane,mode,window_start,window_end_exclusive,event_count,unique_vehicle_status,window_status,observed_steps\n")<0){error("pair header");return;}
   }
   enabled_=true;
  }catch(...){error("initialization failure");}
 }
 void tick(long long step) noexcept {
  if(!enabled_)return;
  if(step<now_){error("time regression; reconfigure not supported");return;}
  now_=step;
  try { while(enabled_&&step>=start_+width_){
   bool any=samples_>0;for(auto n:totals_)any=any||n>0;
   if(any){outputEnd_=start_+width_;flush(samples_==static_cast<std::uint64_t>(width_)?"FULL":"PARTIAL_OR_GAP");}
   start_+=width_;
  } }
  catch(...){error("window serialization failure");}
 }
 void record(Event e,const Link* link,long long step) noexcept {
  if(!enabled_)return;
  if(static_cast<unsigned>(e)>=EVENT_COUNT){error("invalid event");return;}
  tick(step);if(!enabled_)return;
  std::size_t k=0;
  if(link){auto it=ordinal_.find(link);if(it==ordinal_.end())unmapped_=true;else k=it->second;}
  lastEvent_=step;
  increment(counts_[k*EVENT_COUNT+static_cast<unsigned>(e)],saturated_);
  increment(totals_[static_cast<unsigned>(e)],saturated_);
 }
 void complete(long long step) noexcept {if(!enabled_)return;tick(step);if(!enabled_)return;if(completed_>=0&&step<=completed_){error("duplicate completed Step");return;}completed_=step;++samples_;}
 void recordPair(Event e,const Link* source,const Link* target,long long step,int ss,int sl,int ts,int tl) noexcept {
  record(e,target,step);if(!enabled_||!pairs_)return;
  try {auto index=[&](const Link* l){auto i=ordinal_.find(l);if(i==ordinal_.end()){unmapped_=true;return std::size_t(0);}return i->second;};
   auto key=std::make_tuple(int(e),index(source),index(target),ss,sl,ts,tl);increment(paired_[key],saturated_);
  }catch(...){error("pair aggregation failure");}
 }
 void finish() noexcept {
  if(file_){try {
    bool any=samples_>0;for(auto n:totals_)any=any||n>0;
    if(enabled_&&any){outputEnd_=std::min(start_+width_,std::max(completed_,lastEvent_)+1);flush(samples_?"FINAL_PARTIAL":"EVENT_ONLY");}
   }catch(...){error("final serialization failure");}
   if(file_){if(std::fclose(file_)!=0)std::fprintf(stderr,"[TrafficObservability] INCOMPLETE: close failure\n");file_=nullptr;}}
  if(pairs_){if(std::fclose(pairs_)!=0)std::fprintf(stderr,"[TrafficObservability] INCOMPLETE: pair close failure\n");pairs_=nullptr;}
  enabled_=false;paired_.clear();ordinal_.clear();links_.clear();counts_.clear();
 }

};
inline Context& context(){static Context c;return c;}
inline void recordPair(Event e,const Link* s,const Link* d,long long t,int ss,int sl,int ts,int tl)noexcept{context().recordPair(e,s,d,t,ss,sl,ts,tl);}
inline void record(Event e,const Link* l,long long t)noexcept{context().record(e,l,t);}
} }
#endif
