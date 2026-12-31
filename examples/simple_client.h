#pragma once
#include "../include/pt_prediction_client.h"
#include <cmath>

namespace pt_prediction_example {
class simple_client {
    pt_prediction::client connection;
    pt_prediction::ticket pending{};
    pt_prediction::request submitted{};
    double submitted_at=0;
    uint64_t epoch=0;
    static bool same(const pt_prediction::request& first,const pt_prediction::request& second){
        const auto& left=first.spell;const auto& right=second.spell;
        const auto close=[](pt_prediction::vec3 one,pt_prediction::vec3 two){
            return std::hypot(one.x-two.x,one.z-two.z)<=25.f;
        };
        return first.op==second.op&&first.reserved==second.reserved
            &&first.target_id==second.target_id&&first.use_history==second.use_history
            &&first.max_horizon==second.max_horizon&&left.type==right.type&&left.collisions==right.collisions
            &&left.range==right.range&&left.radius==right.radius&&left.speed==right.speed&&left.delay==right.delay
            &&close(left.origin,right.origin)&&close(left.range_origin,right.range_origin);
    }
public:
    void clear(){connection.close();pending={};epoch=0;}
    pt_prediction::status update(const pt_prediction::request& query,double game_time,pt_prediction::result& output){
        using pt_prediction::status;
        output={};
        if(!pt_prediction::transport_detail::finite_time(game_time)||game_time<0){clear();return status::invalid_request;}
        pt_prediction::service_info service;
        const auto linked=connection.inspect(service);
        if(linked==status::busy)return linked;
        if(linked!=status::ok){clear();return linked;}
        if(epoch&&epoch!=service.epoch)clear();
        epoch=service.epoch;
        if(pending.sequence&&(!same(submitted,query)||game_time<submitted_at||game_time-submitted_at>.1)){
            clear();return status::expired;
        }
        if(pending.sequence){
            const auto state=connection.poll(pending,output,game_time);
            if(state!=status::pending&&state!=status::busy){
                pending={};
                if(state==status::stale||state==status::unavailable||state==status::incompatible)clear();
            }
            return state;
        }
        const auto state=connection.submit(query,pending);
        if(state==status::ok){submitted=query;submitted_at=game_time;return status::pending;}
        return state;
    }
};
}
