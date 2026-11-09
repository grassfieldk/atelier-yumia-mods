// フィールドのカメラの視野角、距離、回転、見下ろす限界、注視点、スティックの遊び
#include "common.h"
#include "patterns.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace {

constexpr float kDegToRad = 0.017453292f;
// 見下ろす限界を広げたときの上限（ラジアン、85 度）、いっぱいまで見下ろしたときにカメラの向きが反転しないようにする
constexpr float kMaxPitch = 85.0f * kDegToRad;

// 回転し続けている時間、入力がなくなってからの時間、入力中の最後の回転の速さ（縦と横で別々に保持する）
struct RotationState {
    float heldSeconds = 0.0f;
    float releasedSeconds = 0.0f;
    float velocity = 0.0f;  // 1 秒あたりの回転量
    std::chrono::steady_clock::time_point last;
} g_rotation[2];

/// 0 から 1 の経過割合を、始めと終わりの変化が緩やかな曲線に変換する
float SmoothStep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/// 1 フレームの回転量に倍率を掛け、回転し続けた時間に応じて加速させる
/// 入力がなくなった後は、速さによらず一定の時間をかけて直前の速さから 0 まで減速させる
/// 加速と減速はどちらも始めと終わりが緩やかになるよう曲線で変化させる
float ScaleRotation(float delta, RotationState& state) {
    auto now = std::chrono::steady_clock::now();
    float dt = std::min(std::chrono::duration<float>(now - state.last).count(), 0.1f);
    state.last = now;
    if (dt <= 0.0f) return delta * g_settings.fieldRotationSpeed;
    if (delta == 0.0f) {
        state.heldSeconds = 0.0f;
        state.releasedSeconds += dt;
        float inertia = g_settings.fieldRotationInertia;
        float remaining = inertia > 0.0f ? 1.0f - SmoothStep(state.releasedSeconds / inertia) : 0.0f;
        return state.velocity * remaining * dt;
    }
    state.releasedSeconds = 0.0f;
    state.heldSeconds += dt;
    float ramp = SmoothStep(state.heldSeconds / g_settings.fieldRotationAccelerationTime);
    float scaled = delta * g_settings.fieldRotationSpeed * (1.0f + g_settings.fieldRotationAcceleration * ramp);
    state.velocity = scaled / dt;
    return scaled;
}

}  // namespace

void InstallFieldHooks(std::span<uint8_t> text) {
    for (auto p : Scan(text, Patterns::FieldFov)) {
        Hook("Field FOV", p + 12, [](safetyhook::Context& c) { c.xmm0.f32[0] = ScaleFov(c.xmm0.f32[0], g_settings.fieldFov); });
    }
    if (auto r = Scan(text, Patterns::FieldFovSync); r.size() == 1) {
        Hook("Field FOV sync", r[0] + 12, [](safetyhook::Context& c) { c.xmm1.f32[0] /= g_settings.fieldFov; });
    }
    if (auto r = Scan(text, Patterns::FieldDistance); r.size() == 1) {
        Hook("Field distance", r[0] + 9, [](safetyhook::Context& c) { c.xmm0.f32[0] *= g_settings.fieldDistance; });
    }
    if (auto r = Scan(text, Patterns::FieldDistanceAlt); r.size() == 1) {
        Hook("Field distance alt", r[0] + 4, [](safetyhook::Context& c) { c.xmm3.f32[0] *= g_settings.fieldDistance; });
    }
    if (auto r = Scan(text, Patterns::FieldRotation); r.size() == 2) {
        Hook("Field rotation", r[0] + 5, [](safetyhook::Context& c) { c.xmm7.f32[0] = ScaleRotation(c.xmm7.f32[0], g_rotation[0]); });
        Hook("Field rotation", r[1] + 5, [](safetyhook::Context& c) { c.xmm7.f32[0] = ScaleRotation(c.xmm7.f32[0], g_rotation[1]); });
    }
    if (auto r = Scan(text, Patterns::FieldTargetOffset); r.size() == 1) {
        Hook("Field target height", r[0] + 0x49, [](safetyhook::Context& c) { c.xmm0.f32[0] *= g_settings.fieldTargetHeight; });
    }
    // 見上げる側は限界の手前から注視点を持ち上げる動きに切り替わるため、見下ろす側だけを広げる
    if (auto r = Scan(text, Patterns::FieldPitchLimit); r.size() == 1) {
        Hook("Field look down limit", r[0] + 0x1A, [](safetyhook::Context& c) {
            float& limit = c.xmm1.f32[0];
            limit = std::max(limit, std::min(limit + g_settings.fieldLookDownLimitExtension * kDegToRad, kMaxPitch));
        });
    }
    if (auto r = Scan(text, Patterns::FieldLookUpRaise); r.size() == 1) {
        // 有効フラグの je の直前で ZF を立て、持ち上げる処理を飛ばす
        Hook("Field look up raise", r[0] + 4, [](safetyhook::Context& c) {
            if (g_settings.fieldDisableLookUpRaise) c.rflags |= kZeroFlag;
        });
    }
    // スティックの入力は、しきい値の判定を通った後にデッドゾーンの外側から曲線で立ち上がるため、両方を狭める
    if (auto r = Scan(text, Patterns::FieldStickThreshold); r.size() == 1) {
        // xmm8 は後でマウスの感度にも使われるため、しきい値ではなく比較する入力の側を書き換える
        auto threshold = [](safetyhook::Context& c) {
            float& value = c.xmm0.f32[0];
            value = value > c.xmm8.f32[0] * g_settings.fieldStickDeadZone ? c.xmm8.f32[0] + 1.0f : 0.0f;
        };
        Hook("Field stick threshold", r[0] + 0x1D, threshold);
        Hook("Field stick threshold", r[0] + 0x3E, threshold);
    }
    if (auto r = Scan(text, Patterns::FieldStickCurve); r.size() == 1) {
        for (int offset : {0x0F, 0x21, 0x35}) {
            Hook("Field stick dead zone", r[0] + offset, [](safetyhook::Context& c) { c.xmm2.f32[0] *= g_settings.fieldStickDeadZone; });
        }
    }

    // 距離の書き戻しは、呼び出し先が距離設定関数であることを確認してからフックする
    auto collision = Scan(text, Patterns::FieldDistanceCollision);
    if (collision.size() != 1) {
        Log("Field distance collision: パターンが見つからないため距離の書き戻し補正を行いません");
        return;
    }
    auto setter = CallTarget(collision[0] + 14);
    auto divide = [](safetyhook::Context& c) { c.xmm1.f32[0] /= g_settings.fieldDistance; };
    std::vector<std::pair<const char*, uint8_t*>> writeBacks{
        {"Field distance collision", collision[0] + 14},
        {"Field distance collision", collision[0] + 36},
    };
    if (auto r = Scan(text, Patterns::FieldDistanceSync); r.size() == 1) writeBacks.emplace_back("Field distance sync", r[0] + 8);
    if (auto r = Scan(text, Patterns::FieldDistanceCamera); r.size() == 1) writeBacks.emplace_back("Field distance camera", r[0] + 6);
    for (auto [name, p] : writeBacks) {
        if (CallTarget(p) == setter) {
            Hook(name, p, divide);
        } else {
            Log("{}: 呼び出し先が一致しないためスキップ", name);
        }
    }
}
