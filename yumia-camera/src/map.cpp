// マップ画面での右スティックによる地図のスクロール
#include "common.h"
#include "patterns.h"

namespace {

using GetInputFn = void* (*)();
using GetStickFn = void (*)(void* input, float* x, float* y, int32_t keyAssign, const void* option);

// 右スティックの入力から求めた 1 フレームの地図のスクロール量
struct MapScrollState {
    GetInputFn getInput = nullptr;
    GetStickFn getRightStick = nullptr;
    int32_t keyAssign = 0;
    float x = 0.0f;
    float y = 0.0f;
} g_mapScroll;

}  // namespace

void InstallMapHooks(std::span<uint8_t> text) {
    auto stick = Scan(text, Patterns::MapCursorStick);
    auto speed = Scan(text, Patterns::MapCursorSpeed);
    auto input = Scan(text, Patterns::MapCursorInput);
    auto scroll = Scan(text, Patterns::MapScroll);
    auto right = Scan(text, Patterns::RightStick);
    if (stick.size() != 1 || speed.size() != 1 || input.size() != 1 || scroll.size() != 1 || right.size() != 1) {
        Log("Map scroll: パターンが見つかりません");
        return;
    }
    g_mapScroll.getInput = reinterpret_cast<GetInputFn>(CallTarget(stick[0]));
    g_mapScroll.keyAssign = *reinterpret_cast<int32_t*>(stick[0] + 0x1D);
    g_mapScroll.getRightStick = reinterpret_cast<GetStickFn>(CallTarget(right[0] + 0x16));
    // カーソルを画面端の外へ動かしたときと同じ量を、右スティックを倒した方向へのスクロール量とする
    Hook("Map scroll speed", speed[0] + 0x16, [](safetyhook::Context& c) {
        g_mapScroll.x = g_mapScroll.y = 0.0f;
        float multiplier = g_settings.mapRightStickScroll;
        if (multiplier <= 0.0f) return;
        float x = 0.0f, y = 0.0f;
        const uint64_t option[2]{};
        g_mapScroll.getRightStick(g_mapScroll.getInput(), &x, &y, g_mapScroll.keyAssign, option);
        float amount = c.xmm2.f32[0] * c.xmm7.f32[0] * c.xmm0.f32[0] * multiplier;
        g_mapScroll.x = -x * amount;
        g_mapScroll.y = -y * amount;
    });
    // 左スティックの入力がないと移動処理がスクロールの前で終わるため、入力があるものとして扱う
    Hook("Map scroll input", input[0] + 0x17, [](safetyhook::Context& c) {
        if (g_mapScroll.x != 0.0f || g_mapScroll.y != 0.0f) c.r15 |= 1;
    });
    Hook("Map scroll", scroll[0], [](safetyhook::Context& c) {
        c.xmm10.f32[0] += g_mapScroll.x;
        c.xmm9.f32[0] += g_mapScroll.y;
        g_mapScroll.x = g_mapScroll.y = 0.0f;
    });
}
