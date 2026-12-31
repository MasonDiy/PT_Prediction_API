# PT Prediction API · 中文接入指南

[中文](README.md) · [English](readme_en.md) · [日本語](readme_jp.md) · [한국어](readme_kr.md)

**PT Prediction 0.9 · ABI 1 · Windows x64**

在 Windows x64 上用 C++20 和 Windows SDK 编译，定义 `NOMINMAX`。将本仓库根目录加入包含路径，保留 `include/` 和 `examples/` 的相对结构。在同一进程加载并启用 [PT_Prediction.os](https://github.com/MasonDiy/PT_Prediction_API/releases/download/v0.9.0/PT_Prediction.os)。

## 1. `simple_client`

每个并发查询保留一个 `simple_client`，每帧传入目标网络 ID、世界坐标和游戏时间（秒）。首次通常返回 `pending`，下一帧继续调用。只有示例返回 true 时才读取 `answer.cast_position`。`eta` 为预计到达秒数，`score` 为评分，不代表实际命中概率。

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

保留 `query.reserved = caller_filters_score` 时由调用方决定门槛。即使服务最低评分是 0.74，示例也接受 0.60。删去该行和本地评分比较即可使用服务默认值。五档从极低到极高依次为 0.50、0.55、0.60、0.65、0.70。

## 3. `status`

`pending` 或 `busy` 时等下一帧。`expired` 或 `stale` 时丢弃旧结果。`unavailable` 或 `disabled` 时检查运行时。`incompatible` 时同步头文件和插件。`blocked` 或 `no_solution` 时跳过本次结果。卸载时调用 `client.clear()`。
