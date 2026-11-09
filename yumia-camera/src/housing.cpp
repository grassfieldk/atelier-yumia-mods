// ハウジングモードでのキャラクターの移動範囲
#include "common.h"
#include "patterns.h"

void InstallHousingHooks(std::span<uint8_t> text) {
    auto r = Scan(text, Patterns::HousingMoveClamp);
    if (r.size() != 1) {
        Log("Housing move area: パターンが見つかりません");
        return;
    }
    // エリアが見つからなかったものとして扱い、速度をエリア内に収める処理を飛ばす
    Hook("Housing move area", r[0] + 0x19, [](safetyhook::Context& c) {
        if (g_settings.housingMoveOutsideArea) c.rax = 0;
    });
}
