// ハウジングモードでのキャラクターの移動範囲と表示
#include "common.h"
#include "patterns.h"

namespace {

using GetPlayerCharacterFn = void* (*)();
using GetModelFn = void* (*)(void* character);
using SetModelVisibleFn = void (*)(void* model);

// 移動範囲の制限を最後に通ってから、ハウジング中とみなす時間（ミリ秒）
constexpr uint64_t kHousingTimeoutMs = 500;

// キャラクターの移動範囲の制限は、ハウジング中だけ操作中のキャラクターに対して毎フレーム行われる
std::atomic<uint64_t> g_lastHousingTick = 0;

bool IsHousing() { return GetTickCount64() - g_lastHousingTick < kHousingTimeoutMs; }

struct HideState {
    GetPlayerCharacterFn getPlayer = nullptr;
    GetModelFn getModel = nullptr;
    SetModelVisibleFn show = nullptr;
    SetModelVisibleFn hide = nullptr;
    std::atomic<void*> hiddenModel = nullptr;  // 非表示にしているモデル
} g_hide;

void InstallMoveAreaHook(std::span<uint8_t> text) {
    auto r = Scan(text, Patterns::HousingMoveClamp);
    if (r.size() != 1) {
        Log("Housing move area: パターンが見つかりません");
        return;
    }
    Hook("Housing move area", r[0] + 0x19, [](safetyhook::Context& c) {
        if (!c.rax) return;
        g_lastHousingTick = GetTickCount64();
        // エリアが見つからなかったものとして扱い、速度をエリア内に収める処理を飛ばす
        if (g_settings.housingMoveOutsideArea) c.rax = 0;
    });
}

void InstallHideHook(std::span<uint8_t> text) {
    auto player = Scan(text, Patterns::PlayerCharacter);
    auto visible = Scan(text, Patterns::PhotoCharacterVisible);
    auto mover = Scan(text, Patterns::CharacterMove);
    if (player.size() != 1 || visible.size() != 1 || mover.size() != 1) {
        Log("Housing hide character: パターンが見つかりません");
        return;
    }
    g_hide.getPlayer = reinterpret_cast<GetPlayerCharacterFn>(player[0]);
    g_hide.getModel = reinterpret_cast<GetModelFn>(CallTarget(visible[0] + 0x0C));
    g_hide.show = reinterpret_cast<SetModelVisibleFn>(CallTarget(visible[0] + 0x1E));
    g_hide.hide = reinterpret_cast<SetModelVisibleFn>(CallTarget(visible[0] + 0x25));
    // キャラクターの移動処理のたびに、ハウジング中なら操作中のキャラクターを非表示にし、ハウジングを終えたら表示に戻す
    Hook("Housing hide character", mover[0], [](safetyhook::Context&) {
        auto character = g_hide.getPlayer();
        auto model = character ? g_hide.getModel(character) : nullptr;
        if (model && g_settings.housingHideCharacter && IsHousing()) {
            g_hide.hide(model);
            g_hide.hiddenModel = model;
        } else if (auto hidden = g_hide.hiddenModel.exchange(nullptr); hidden && hidden == model) {
            g_hide.show(hidden);
        }
    });
}

}  // namespace

void InstallHousingHooks(std::span<uint8_t> text) {
    InstallMoveAreaHook(text);
    InstallHideHook(text);
}
