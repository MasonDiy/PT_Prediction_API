#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <cwchar>
#include <bit>
#include <cstddef>
#include <utility>
#include "pt_prediction_api.h"

namespace pt_prediction {
inline constexpr uint32_t transport_slots=16;
inline constexpr uint64_t heartbeat_timeout_ms=2000;
inline constexpr uint64_t request_timeout_ms=1000;
inline constexpr uint64_t result_timeout_ms=500;
struct ticket {
    uint64_t epoch=0,client_id=0,sequence=0;
    uint32_t slot=transport_slots;
};
struct service_info {
    uint64_t epoch=0,heartbeat_age_ms=0;
    uint32_t enabled=0,provider_version=0,queued=0;
};
struct work_item {
    ticket key{};
    request input{};
};
namespace transport_detail {
inline constexpr uint64_t magic=0x5054505245443031ull;
inline constexpr uint64_t layout_signature=(uint64_t(sizeof(request))<<48)
    ^(uint64_t(sizeof(result))<<32)^(uint64_t(offsetof(request,spell))<<24)
    ^(uint64_t(offsetof(result,observed_at))<<16)^(uint64_t(offsetof(result,profile))<<8)
    ^uint64_t(alignof(result));
inline bool finite_time(double value) {
    return (std::bit_cast<uint64_t>(value)&0x7ff0000000000000ull)!=0x7ff0000000000000ull;
}
enum class slot_state : uint32_t { free,queued,working,complete };
struct slot {
    slot_state state=slot_state::free;
    uint32_t reserved=0;
    uint64_t client_id=0,sequence=0,submitted=0,completed=0;
    request input{};
    result output{};
};
struct shared_state {
    uint64_t signature=magic;
    uint32_t abi=abi_version,bytes=sizeof(shared_state);
    uint32_t request_bytes=sizeof(request),result_bytes=sizeof(result);
    uint32_t provider_version=plugin_version,slots=transport_slots;
    uint64_t layout=layout_signature;
    uint64_t epoch=0,next_client=0,next_sequence=0,heartbeat=0;
    uint32_t online=0,enabled=0;
    slot queue[transport_slots]{};
};
static_assert(std::is_trivially_copyable_v<shared_state>);
inline uint64_t seed() {
    LARGE_INTEGER counter{};
    QueryPerformanceCounter(&counter);
    return static_cast<uint64_t>(counter.QuadPart)|1ull;
}
inline uint64_t increment(uint64_t& counter) {
    if(++counter==0) ++counter;
    return counter;
}
inline bool compatible(const shared_state& state) {
    return state.signature==magic && state.abi==abi_version && state.bytes==sizeof(shared_state)
        && state.request_bytes==sizeof(request) && state.result_bytes==sizeof(result)
        && state.slots==transport_slots && state.layout==layout_signature;
}
inline void invalidate(shared_state& state) {
    state.online=state.enabled=0;
    increment(state.epoch);
    for(auto& entry:state.queue) entry=slot{};
}
inline status availability(const shared_state& state,uint64_t now) {
    if(!state.online) return status::unavailable;
    if(now<state.heartbeat || now-state.heartbeat>heartbeat_timeout_ms) return status::stale;
    return state.enabled?status::ok:status::disabled;
}
inline bool expired(const slot& entry,uint64_t now) {
    if(entry.state==slot_state::free) return false;
    const auto since=entry.state==slot_state::complete?entry.completed:entry.submitted;
    const auto timeout=entry.state==slot_state::complete?result_timeout_ms:request_timeout_ms;
    return now<since || now-since>=timeout;
}
inline void collect(shared_state& state,uint64_t now) {
    for(auto& entry:state.queue) if(expired(entry,now)) entry=slot{};
}
inline bool matches(const slot& entry,const ticket& key) {
    return entry.state!=slot_state::free && entry.client_id==key.client_id && entry.sequence==key.sequence;
}
class lock {
    HANDLE mutex_=nullptr;
public:
    bool acquired=false,abandoned=false;
    explicit lock(HANDLE mutex):mutex_(mutex) {
        if(!mutex) return;
        const DWORD value=WaitForSingleObject(mutex,0);
        acquired=value==WAIT_OBJECT_0 || value==WAIT_ABANDONED;
        abandoned=value==WAIT_ABANDONED;
    }
    ~lock(){if(acquired)ReleaseMutex(mutex_);}
    lock(const lock&)=delete;
    lock& operator=(const lock&)=delete;
};
class channel {
protected:
    HANDLE mapping_=nullptr,mutex_=nullptr;
    shared_state* shared_=nullptr;
    void close_channel() {
        if(shared_)UnmapViewOfFile(shared_);
        if(mapping_)CloseHandle(mapping_);
        if(mutex_)CloseHandle(mutex_);
        shared_=nullptr;mapping_=mutex_=nullptr;
    }
    status open_channel(bool create) {
        if(shared_) return status::ok;
        wchar_t name[96]{};
        swprintf_s(name,L"Local\\PTPrediction.v1.%lu.mutex",GetCurrentProcessId());
        mutex_=create?CreateMutexW(nullptr,FALSE,name):OpenMutexW(SYNCHRONIZE|MUTEX_MODIFY_STATE,FALSE,name);
        if(!mutex_)return status::unavailable;
        swprintf_s(name,L"Local\\PTPrediction.v1.%lu.map",GetCurrentProcessId());
        mapping_=create?CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(shared_state),name)
            :OpenFileMappingW(FILE_MAP_READ|FILE_MAP_WRITE,FALSE,name);
        if(!mapping_){close_channel();return status::unavailable;}
        shared_=static_cast<shared_state*>(MapViewOfFile(mapping_,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(shared_state)));
        if(!shared_){close_channel();return status::incompatible;}
        return status::ok;
    }
public:
    channel()=default;
    ~channel(){close_channel();}
    channel(const channel&)=delete;
    channel& operator=(const channel&)=delete;
};
}

}
