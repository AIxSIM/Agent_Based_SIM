#ifndef ABTS_RUNNINGQ_TEST_OBSERVATION_H
#define ABTS_RUNNINGQ_TEST_OBSERVATION_H
#ifdef ABTS_RUNNINGQ_TIER1_TESTS
#include <cstdint>
#include <cstring>
namespace SALT { class CellInterface; class VehicleInterface; class RandomGenerator;
namespace tier1 {
enum Kind { ENTRY=1, VALIDATION, CLASSIFIED, GROUP, PRE_RESTORE, POST_RESTORE,
 CALLBACK_ENTER, CALLBACK_EXIT, CALLBACK_THROW, QUEUE, VEHICLE, CELL_STATE,
 DESTRUCTION, RNG_ENTER, RNG_EXIT, RNG_THROW, BOUNDARY, PASSING, MANAGER };
void event(int kind,const void* cell=nullptr,const void* vehicle=nullptr,
           long long a=0,long long b=0,long long c=0,long long d=0) noexcept;
inline long long bits(float v) noexcept { std::uint32_t u; std::memcpy(&u,&v,4);return u; }
struct ConsumerContext {
 const void* oldCell; const void* oldVehicle;
 ConsumerContext(const void* cell,const void* vehicle) noexcept;
 ~ConsumerContext() noexcept;
 ConsumerContext(const ConsumerContext&)=delete;
 ConsumerContext& operator=(const ConsumerContext&)=delete;
};
struct RngCall {
 const void* engine; unsigned long long id; bool done;
 RngCall(const void* engine,int api,long long low,long long high) noexcept;
 void result(long long value) noexcept;
 ~RngCall() noexcept;
};
} }
#endif
#endif
