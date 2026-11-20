// ショップのトレード後に表示されるセリフ
#include "common.h"
#include "patterns.h"

namespace {

// 入力を判定する機器の指定（キーボード、コントローラー、マウス）で、他の画面と同じ値
constexpr uint32_t kAllInputDevices = 7;

}  // namespace

void InstallShopHooks(std::span<uint8_t> text) {
    auto r = Scan(text, Patterns::TradeTalkDecide);
    if (r.size() != 1) {
        Log("Trade talk: パターンが見つかりません");
        return;
    }
    // ゲーム本来はセリフを閉じる決定ボタンの判定で機器の指定が 0 になっており、どの機器の入力も判定されない
    Hook("Trade talk", r[0] + 8, [](safetyhook::Context& c) {
        if (g_settings.shopSkipTradeTalk) *reinterpret_cast<uint32_t*>(c.rsp + 0x20) = kAllInputDevices;
    });
}
