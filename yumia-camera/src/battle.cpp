// 戦闘のカメラの視野角と距離、ガードと交代のボタンの入れ替え
#include "common.h"
#include "patterns.h"

#include <cstring>

namespace {

// 戦闘の操作名のハッシュ（ガード、交代リストを開く）
constexpr uint32_t kGuardKeyAssign = 0x8AAC30FE;
constexpr uint32_t kSwitchKeyAssign = 0x6682F1F0;
// 見つかった割り当てを返す直前（rax が割り当てを持つノード、edx が探している操作名のハッシュ、r10 が割り当ての一覧）
constexpr size_t kFindKeyAssignReturn = 0x9A;
constexpr size_t kKeyAssignOffset = 0x14;

// 1 つの操作のボタン割り当て（パッド、キーボード、マウスの順に、種類とボタンの番号）
struct KeyAssign {
    uint32_t bindings[3][2];
};
using FindKeyAssignFn = KeyAssign* (*)(void* table, const void* name);
FindKeyAssignFn g_findKeyAssign = nullptr;

void InstallCameraHook(std::span<uint8_t> text) {
    auto r = Scan(text, Patterns::Battle);
    if (r.size() != 1) return;
    Hook("Battle", r[0] + 0x21, [](safetyhook::Context& c) {
        c.xmm9.f32[0] = ScaleFov(c.xmm9.f32[0], g_settings.battleFov);
        // スタック上の視点 [rbp-0x70] を注視点 [rbp-0x60] からの距離に倍率を掛けた位置へ移動する
        float multiplier = g_settings.battleDistance;
        auto eye = reinterpret_cast<float*>(c.rbp - 0x70);
        auto target = reinterpret_cast<float*>(c.rbp - 0x60);
        for (int i = 0; i < 3; ++i) eye[i] = target[i] + (eye[i] - target[i]) * multiplier;
    });
}

void InstallButtonHook(std::span<uint8_t> text) {
    auto r = Scan(text, Patterns::FindKeyAssign);
    if (r.size() != 1 || std::memcmp(r[0] + kFindKeyAssignReturn, "\x48\x83\xC0\x14\xC3", 5) != 0) {
        Log("Battle guard switch: パターンが見つかりません");
        return;
    }
    g_findKeyAssign = reinterpret_cast<FindKeyAssignFn>(r[0]);
    // ガードと交代のどちらかを探しているときは、パッドの割り当てだけをもう一方のものに差し替えた写しを返す
    Hook("Battle guard switch", r[0] + kFindKeyAssignReturn, [](safetyhook::Context& c) {
        thread_local bool searching = false;
        thread_local KeyAssign swapped[2];
        if (searching || !g_settings.battleSwapGuardAndSwitch) return;
        auto hash = static_cast<uint32_t>(c.rdx);
        if (hash != kGuardKeyAssign && hash != kSwitchKeyAssign) return;
        bool guard = hash == kGuardKeyAssign;
        struct {
            const char* text;
            uint32_t length;
            uint32_t hash;
        } other{nullptr, 0, guard ? kSwitchKeyAssign : kGuardKeyAssign};
        searching = true;
        KeyAssign* otherAssign = g_findKeyAssign(reinterpret_cast<void*>(c.r10), &other);
        searching = false;
        if (!otherAssign) return;
        KeyAssign& result = swapped[guard ? 0 : 1];
        result = *reinterpret_cast<KeyAssign*>(c.rax + kKeyAssignOffset);
        std::memcpy(result.bindings[0], otherAssign->bindings[0], sizeof(result.bindings[0]));
        c.rax = reinterpret_cast<uintptr_t>(&result) - kKeyAssignOffset;
    });
}

}  // namespace

void InstallBattleHooks(std::span<uint8_t> text) {
    InstallCameraHook(text);
    InstallButtonHook(text);
}
