#ifndef SALT_RUNNINGQ_INTEGRATION_OBSERVATION_H
#define SALT_RUNNINGQ_INTEGRATION_OBSERVATION_H
#ifdef ABTS_RUNNINGQ_INTEGRATION_TESTS
#include <exception>
namespace SALT { namespace tier1 {
void integrationBoundary(int kind, int edge, const void* object, const void* vehicle,
                         long long a=0,long long b=0,long long c=0,long long d=0) noexcept;
struct IntegrationScope {
 int kind; const void* object; const void* vehicle; long long a,b,c,d;
 long long returned=-1; bool exceptional;
 IntegrationScope(int k,const void* o,const void* v=nullptr,long long x=0,long long y=0,long long z=0,long long w=0) noexcept:
  kind(k),object(o),vehicle(v),a(x),b(y),c(z),d(w),exceptional(std::uncaught_exception()) {
  integrationBoundary(kind,0,object,vehicle,a,b,c,d);
 }
 ~IntegrationScope() noexcept {integrationBoundary(kind,std::uncaught_exception()&&!exceptional?2:1,object,vehicle,a,b,c,returned);}
 template<class T> T result(T value) noexcept {returned=static_cast<long long>(value);return value;}
};
} }
#endif
#endif
