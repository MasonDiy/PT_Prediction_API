# PT Prediction API · 연동 가이드

[中文](README.md) · [English](readme_en.md) · [日本語](readme_jp.md) · [한국어](readme_kr.md)

**PT Prediction 0.9 · ABI 1 · Windows x64**

자, 딱 이것만 챙기면 된다! Windows x64에 C++20, Windows SDK 준비하고 `NOMINMAX` 정의해라. 저장소 맨 위 폴더를 헤더 검색 경로에 넣고 `include/`랑 `examples/`는 그대로 둬라. 여긴 클라이언트랑 통신 규격만 들어 있다. [PT_Prediction.os](https://github.com/MasonDiy/PT_Prediction_API/releases/download/v0.9.0/PT_Prediction.os) 내려받아서 같은 프로세스에 켜 놓으면 된데이!

## 1. `simple_client`

동시에 돌릴 요청마다 `simple_client` 하나씩 만들어 두고 매 프레임 대상 네트워크 ID, 월드 좌표, 게임 시간(초)을 넘기면 된다. 첫판에 `pending` 뜬다고 당황하지 마라. 예제가 true를 돌려줄 때만 `answer.cast_position` 쓰면 된다. `eta`는 초 단위고 `score`는 점수지, 명중 확률은 아이다.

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

`caller_filters_score`를 쓰면 서비스 기준이 0.74라도 여기선 0.60부터 통과다. 서비스 설정 그대로 쓸라카면 대입하는 줄이랑 점수 비교를 둘 다 빼라. 다섯 단계는 낮은 순서대로 0.50, 0.55, 0.60, 0.65, 0.70이다.

## 3. `status`

`pending`이나 `busy`면 다음 프레임까지 기다리면 된다. `expired`랑 `stale`은 버리고 `blocked`랑 `no_solution`은 건너뛰라. `unavailable`이나 `disabled`면 플러그인부터 확인하고 `incompatible`이면 버전 맞춰라. 끝날 때 `client.clear()`도 잊지 마이소!
