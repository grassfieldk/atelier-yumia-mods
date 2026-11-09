// 写真モードやカメラが近いときにキャラクターが消える処理の無効化
#include "common.h"
#include "patterns.h"

void InstallPhotoHooks(std::span<uint8_t> text) {
    if (auto r = Scan(text, Patterns::PhotoHide); r.size() == 1) {
        Hook("Photo hide", r[0], [](safetyhook::Context& c) {
            if (g_settings.keepCharacterVisible) c.rsi &= ~uintptr_t{0xFF};
        });
    } else {
        Log("Photo hide: パターンが見つかりません");
    }
    if (auto r = Scan(text, Patterns::CameraFade); r.size() == 1) {
        // jne の直前で ZF を立てて分岐させない
        Hook("Camera fade", r[0] + 8, [](safetyhook::Context& c) {
            if (g_settings.keepCharacterVisible) c.rflags |= kZeroFlag;
        });
        // je の直前で ZF を立てて距離判定を飛ばす
        Hook("Camera fade distance", r[0] + 21, [](safetyhook::Context& c) {
            if (g_settings.keepCharacterVisible) c.rflags |= kZeroFlag;
        });
    } else {
        Log("Camera fade: パターンが見つかりません");
    }
}
