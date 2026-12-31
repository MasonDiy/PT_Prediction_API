#pragma once
#include <cstdint>
#include <type_traits>

namespace pt_prediction {
inline constexpr uint32_t abi_version=1;
inline constexpr uint32_t plugin_version=0x00000900;
inline constexpr uint32_t max_waypoints=16;
inline constexpr uint32_t max_blockers=64;
enum class status : uint32_t {
    ok, pending, unavailable, disabled, busy, stale, incompatible, invalid_request,
    invalid_target, unsupported, insufficient_data, out_of_range, blocked, no_solution, expired
};
enum class operation : uint32_t { predict, profile };
enum class shape : uint32_t { linear, circle };
enum class motion : uint32_t { normal, immobile, dash, unknown };
enum collision_flags : uint32_t { collide_none=0, collide_minions=1, collide_heroes=2, collide_walls=4 };
enum result_flags : uint32_t {
    uncalibrated=1, partial_path=2, mobility_unknown=4, collision_uncertain=8,
    history_applied=16, snapshot_truncated=32, unsupported_mechanic=64
};
struct vec3 { float x=0,y=0,z=0; };
struct spell_spec {
    shape type=shape::linear;
    vec3 origin{},range_origin{};
    float range=0,radius=0,speed=0,delay=0;
    uint32_t collisions=collide_minions|collide_heroes;
    uint32_t reserved=0;
};
inline constexpr uint32_t caller_filters_score=0x50544631u;
struct request {
    uint32_t struct_size=sizeof(request);
    operation op=operation::predict;
    uint32_t target_id=0;
    uint32_t reserved=0;
    spell_spec spell{};
    float max_horizon=3.f;
    uint32_t use_history=1;
};
struct reaction_profile {
    uint32_t exposures=0;
    uint32_t reactions=0;
    uint32_t censored=0;
    uint32_t samples_in_context=0;
    float mean_delay=0;
    float delay_stddev=0;
    float reaction_weight=0;
    float left_weight=0,right_weight=0,stop_weight=0,reverse_weight=0;
};
struct result {
    uint32_t struct_size=sizeof(result);
    status code=status::unavailable;
    uint32_t flags=uncalibrated|mobility_unknown;
    uint32_t target_id=0;
    uint64_t snapshot_id=0;
    double observed_at=0;
    double valid_until=0;
    vec3 cast_position{},target_position{};
    float eta=-1;
    float score=0;
    uint32_t blocker_id=0;
    uint32_t reserved=0;
    reaction_profile profile{};
};
struct unit_snapshot {
    uint32_t id=0;
    motion state=motion::normal;
    vec3 position{};
    float speed=0,radius=0,immobile_remaining=0;
    uint32_t waypoint_count=0;
    vec3 waypoints[max_waypoints]{};
};
struct world_snapshot {
    unit_snapshot target{};
    uint32_t blocker_count=0;
    uint32_t flags=0;
    unit_snapshot blockers[max_blockers]{};
    reaction_profile profile{};
    double now=0;
    uint64_t sequence=0;
};
static_assert(std::is_trivially_copyable_v<request>);
static_assert(std::is_trivially_copyable_v<result>);
static_assert(sizeof(vec3)==12);
}
