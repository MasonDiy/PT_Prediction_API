# PT Prediction API · Integration guide

[中文](README.md) · [English](readme_en.md) · [日本語](readme_jp.md) · [한국어](readme_kr.md)

**PT Prediction 0.9 · ABI 1 · Windows x64**

Build for Windows x64 with C++20, the Windows SDK and `NOMINMAX`. Add the repository root to your include paths. Keep `include/` and `examples/` together. Download [PT_Prediction.os](https://github.com/MasonDiy/PT_Prediction_API/releases/download/v0.9.0/PT_Prediction.os) and enable it in the same process.

## 1. `simple_client`

Keep one `simple_client` per concurrent query. Pass the network ID, world position and game time in seconds every frame. Expect `pending` initially. Read `answer.cast_position` only when the sample returns true. `eta` is in seconds. Treat `score` as a ranking, not a probability.

```cpp
#include "examples/simple_client.h"

bool update_prediction(pt_prediction_example::simple_client& client,
                       uint32_t network_id, pt_prediction::vec3 origin,
                       double game_seconds, pt_prediction::result& answer) {
    using namespace pt_prediction;
    request query{};
    query.target_id = network_id;
    query.spell.origin = query.spell.range_origin = origin;
    query.spell.type = shape::linear;
    query.spell.range = 1000.f;
    query.spell.radius = 60.f;
    query.spell.speed = 1200.f;
    query.spell.delay = 0.25f;
    query.spell.collisions = collide_minions | collide_heroes;
    query.reserved = caller_filters_score;
    const auto state = client.update(query, game_seconds, answer);
    return state == status::ok && answer.target_id == network_id
        && game_seconds <= answer.valid_until && answer.score >= 0.60f;
}
```

## 2. `score`

With `caller_filters_score`, the sample accepts 0.60 even if the service floor is 0.74. Remove both the assignment and the score comparison to use the service default. The five PT tiers run from very low to very high at 0.50, 0.55, 0.60, 0.65 and 0.70.

## 3. `status`

Retry `pending` or `busy` next frame. Discard `expired` or `stale` results. Check the runtime for `unavailable` or `disabled`. Match headers and plugin for `incompatible`. Skip `blocked` or `no_solution`. Call `client.clear()` on unload.
