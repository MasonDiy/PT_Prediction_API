# PT Prediction API · 導入ガイド

[中文](README.md) · [English](readme_en.md) · [日本語](readme_jp.md) · [한국어](readme_kr.md)

**PT Prediction 0.9 · ABI 1 · Windows x64**

Windows x64、C++20、Windows SDK を使用し、`NOMINMAX` を定義します。リポジトリのルートをインクルードパスに追加し、`include/` と `examples/` の配置を保ちます。[PT_Prediction.os](https://github.com/MasonDiy/PT_Prediction_API/releases/download/v0.9.0/PT_Prediction.os) をダウンロードし、同じプロセスで有効にしてください。

## 1. `simple_client`

同時に処理するリクエストごとに `simple_client` を保持し、毎フレーム対象のネットワーク ID、ワールド座標、ゲーム内時刻（秒）を渡します。初回は通常 `pending` です。サンプルが true を返したときだけ `answer.cast_position` を使用します。`eta` は秒単位で、`score` は命中確率ではありません。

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

`caller_filters_score` を指定すると、サービスの最低値が 0.74 でもサンプルは 0.60 以上を受け付けます。サービスの設定に従う場合は代入とスコア比較を両方削除します。5 段階の値は低い順に 0.50、0.55、0.60、0.65、0.70 です。

## 3. `status`

`pending`、`busy` は次のフレームで再試行します。`expired`、`stale` は破棄、`blocked`、`no_solution` はスキップします。`unavailable`、`disabled` なら起動状態を、`incompatible` ならバージョンを確認します。終了時に `client.clear()` を呼びます。
