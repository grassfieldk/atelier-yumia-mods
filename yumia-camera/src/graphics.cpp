// 画面の周囲を暗くする周辺減光（ビネット）
#include "common.h"
#include "patterns.h"

namespace {

// 周辺減光を消すときに使う値（大きいほど周囲が暗くならない）
constexpr float kNoVignette = 1000000.0f;

}  // namespace

void InstallGraphicsHooks(std::span<uint8_t> text) {
    auto r = Scan(text, Patterns::LimbDarkening);
    if (r.size() != 1) {
        Log("Vignette: パターンが見つかりません");
        return;
    }
    // 周辺減光の値（rbx+0xE0 から 3 つ）をシェーダーへ書き込む直前に、3 つ目の値を強さで割る
    // 周囲が暗くなる量はこの値にほぼ反比例するため、割ることで強さが倍率どおりに変わる
    Hook("Vignette", r[0] + 9, [](safetyhook::Context& c) {
        float strength = g_settings.vignetteStrength;
        if (strength == 1.0f) return;
        float& fade = reinterpret_cast<float*>(c.rbx + 0xE0)[2];
        fade = strength > 0.0f ? fade / strength : kNoVignette;
    });
}
