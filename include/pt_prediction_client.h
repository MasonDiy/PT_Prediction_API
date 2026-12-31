#pragma once
#include "pt_prediction_transport.h"

namespace pt_prediction {
class client : private transport_detail::channel {
    uint64_t client_id_=0;
    status initialize_client() {
        const auto opened=open_channel(false);
        if(opened!=status::ok)return opened;
        return status::ok;
    }
public:
    client()=default;
    ~client(){close();}
    void close() {
        if(shared_) {
            transport_detail::lock guard(mutex_);
            if(guard.acquired && transport_detail::compatible(*shared_)) {
                if(guard.abandoned)transport_detail::invalidate(*shared_);
                for(auto& entry:shared_->queue)if(entry.client_id==client_id_)entry={};
            }
        }
        client_id_=0;close_channel();
    }
    status connect() {
        service_info info;
        return inspect(info);
    }
    status inspect(service_info& info) {
        info={};
        const auto opened=initialize_client();
        if(opened!=status::ok)return opened;
        transport_detail::lock guard(mutex_);
        if(!guard.acquired)return status::busy;
        if(!transport_detail::compatible(*shared_))return status::incompatible;
        if(guard.abandoned){transport_detail::invalidate(*shared_);return status::stale;}
        if(!client_id_)client_id_=transport_detail::increment(shared_->next_client);
        const auto now=GetTickCount64();
        info.epoch=shared_->epoch;info.provider_version=shared_->provider_version;info.enabled=shared_->enabled;
        info.heartbeat_age_ms=now>=shared_->heartbeat?now-shared_->heartbeat:heartbeat_timeout_ms+1;
        for(const auto& entry:shared_->queue)if(entry.state!=transport_detail::slot_state::free)++info.queued;
        return transport_detail::availability(*shared_,now);
    }
    status submit(const request& input,ticket& key) {
        if(input.struct_size!=sizeof(request)||(input.reserved&&input.reserved!=caller_filters_score)||input.spell.reserved
            ||(input.op!=operation::predict&&input.op!=operation::profile))return status::invalid_request;
        const auto opened=initialize_client();
        if(opened!=status::ok)return opened;
        transport_detail::lock guard(mutex_);
        if(!guard.acquired)return status::busy;
        if(!transport_detail::compatible(*shared_))return status::incompatible;
        if(guard.abandoned){transport_detail::invalidate(*shared_);return status::stale;}
        const auto now=GetTickCount64();
        const auto state=transport_detail::availability(*shared_,now);
        if(state!=status::ok)return state;
        if(!client_id_)client_id_=transport_detail::increment(shared_->next_client);
        transport_detail::collect(*shared_,now);
        for(uint32_t index=0;index<transport_slots;++index) {
            auto& entry=shared_->queue[index];
            if(entry.state!=transport_detail::slot_state::free)continue;
            entry={};entry.client_id=client_id_;entry.sequence=transport_detail::increment(shared_->next_sequence);
            entry.submitted=now;entry.input=input;entry.state=transport_detail::slot_state::queued;
            key={shared_->epoch,client_id_,entry.sequence,index};
            return status::ok;
        }
        return status::busy;
    }
    status poll(ticket& key,result& output,double game_time=-1) {
        output=result{};
        if(!shared_||!client_id_)return status::unavailable;
        if(key.slot>=transport_slots||key.client_id!=client_id_||!key.sequence)return status::invalid_request;
        transport_detail::lock guard(mutex_);
        if(!guard.acquired)return status::busy;
        if(!transport_detail::compatible(*shared_))return status::incompatible;
        if(guard.abandoned){transport_detail::invalidate(*shared_);return status::stale;}
        if(key.epoch!=shared_->epoch){key={};return status::stale;}
        const auto now=GetTickCount64();
        const auto state=transport_detail::availability(*shared_,now);
        if(state!=status::ok&&state!=status::disabled)return state;
        auto& entry=shared_->queue[key.slot];
        if(!transport_detail::matches(entry,key)){key={};return status::expired;}
        if(transport_detail::expired(entry,now)){entry={};key={};return status::expired;}
        if(entry.state!=transport_detail::slot_state::complete)return status::pending;
        output=entry.output;entry={};key={};
        if(output.struct_size!=sizeof(result))return status::incompatible;
        if(state==status::disabled){output.code=status::disabled;return status::disabled;}
        if(game_time!=-1 && output.code==status::ok
            && (!transport_detail::finite_time(game_time)||!transport_detail::finite_time(output.observed_at)||!transport_detail::finite_time(output.valid_until)
                || game_time<output.observed_at || game_time>output.valid_until)) {
            output.code=status::expired;return status::expired;
        }
        return output.code;
    }
};
}
