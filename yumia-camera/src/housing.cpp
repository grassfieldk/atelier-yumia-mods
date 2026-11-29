// ハウジングモードでのキャラクターの移動範囲と表示、設備を置ける拠点タイプ
#include "common.h"
#include "patterns.h"

namespace {

// 家具を置けるエリアのビット（拠点タイプが決まったエリアは「拠点タイプごとのビット」と「拠点ありのビット」を持つ）
// 拠点タイプごとのビットは一般、温室、倉庫、生産工場、マナ変換機の順
constexpr uint32_t kAnyBaseType = 0x1F;
constexpr uint32_t kSpecialBaseTypes = 0x1E;

// 温室、倉庫、生産工場、マナ変換機の種類の番号は 0 から 3 で、エリアに置ける数は合わせて拠点タイプが決まったエリアで 1 つ、それ以外で 0
constexpr int kLastModuleCategory = 3;

using GetObjectCategoryFn = int (*)(void* object);

struct ModuleLimitState {
    GetObjectCategoryFn getCategory = nullptr;
    uint32_t objectOffset = 0;  // 編集画面で設置する家具を持つメンバーの位置
} g_moduleLimit;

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

void InstallBaseTypeHooks(std::span<uint8_t> text) {
    // 温室などの設備は、置けるエリアとして特殊な拠点タイプのビットを 1 つだけ持つため、すべての拠点タイプのビットを足す
    // 拠点タイプを選べないエリアは拠点タイプのビットを持たないため、引き続き置けない
    auto allowAnyBaseType = [](safetyhook::Context& c) {
        if (!g_settings.housingIgnoreBaseType) return;
        auto mask = static_cast<uint32_t>(c.rax & 0xFFFF);
        if (mask != 0 && (mask & ~kSpecialBaseTypes) == 0 && (mask & (mask - 1)) == 0) c.rax |= kAnyBaseType;
    };
    // 名前、パターン、置けるエリアのビットを返す関数の呼び出しの位置
    std::tuple<const char*, std::string_view, size_t> sites[] = {
        {"Housing base type list", Patterns::HousingBaseTypeList, 9},
        {"Housing base type data", Patterns::HousingBaseTypeData, 0},
    };
    for (auto [name, pattern, call] : sites) {
        auto r = Scan(text, pattern);
        if (r.size() != 1) {
            Log("{}: パターンが見つかりません", name);
            continue;
        }
        Hook(name, r[0] + call + 5, allowAnyBaseType);
    }

    auto category = Scan(text, Patterns::HousingObjectCategory);
    auto limit = Scan(text, Patterns::HousingModuleLimit);
    if (category.size() != 1 || limit.size() != 1) {
        Log("Housing module limit: パターンが見つかりません");
        return;
    }
    g_moduleLimit.objectOffset = *reinterpret_cast<uint32_t*>(category[0] + 3);
    g_moduleLimit.getCategory = reinterpret_cast<GetObjectCategoryFn>(CallTarget(category[0] + 7));
    // 設置するのが温室などの設備なら、上限を外す（rdi は編集画面）
    Hook("Housing module limit", limit[0], [](safetyhook::Context& c) {
        if (!g_settings.housingIgnoreBaseType) return;
        auto object = *reinterpret_cast<void**>(c.rdi + g_moduleLimit.objectOffset);
        if (!object) return;
        auto type = g_moduleLimit.getCategory(object);
        if (type >= 0 && type <= kLastModuleCategory) c.rsi = INT32_MAX;
    });
}

}  // namespace

void InstallHousingHooks(std::span<uint8_t> text) {
    InstallMoveAreaHook(text);
    InstallHideHook(text);
    InstallBaseTypeHooks(text);
}
