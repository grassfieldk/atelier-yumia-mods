// マップ画面での右スティックによる地図のスクロールと、全体マップのアイコンの表示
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

// ゲームの文字列（地点の ID やアイコンの名前など）
struct GameString {
    const char* text;
    uint32_t length;
    uint32_t hash;

    bool operator==(std::string_view s) const { return text && std::string_view(text, length) == s; }
};

constexpr std::string_view kFishingIcon = "MAP_ICON_FISHING";
constexpr std::string_view kFishingFilter = "MAP_FILTER_FISHING";

// 地域が持つ、配置物をすべて並べた一覧の位置（釣り場はこの一覧にだけ入っている）
constexpr size_t kAreaObjectsOffset = 0x130;
// アイコンの種類のデータで、ファストトラベルできるかのメンバーの位置
constexpr size_t kIconFastTravelOffset = 0x10;

using GetComponentFn = void* (*)(void* object, uint8_t type);
using FindByNameFn = uint8_t* (*)(void* table, const void* name);
using AddIconFn = void (*)(void* map, void* object, void* arg3, void* arg4);
using GetIconNameFn = const void* (*)(void* icon);

struct MapIconState {
    GetComponentFn getComponent = nullptr;
    FindByNameFn findLocation = nullptr;
    FindByNameFn findIconData = nullptr;
    AddIconFn addIcon = nullptr;
    GetIconNameFn getIconName = nullptr;
    void** locationTable = nullptr;
    void** iconTable = nullptr;
    uint8_t locationType = 0;     // 配置物の部品のうち、地点を持つものの種類
    uint8_t locationIdOffset = 0;  // 地点の部品で、地点の ID の位置
    uint8_t iconNameOffset = 0;    // 地点のデータで、アイコンの名前の位置
    uint8_t paneFlagOffset = 0;    // アイコンの種類のデータで、全体マップに出すかのメンバーの位置
    uint8_t argStackOffset = 0;    // 登録関数の 4 番目の引数を置くスタックの位置
    uint8_t farIconOffset = 0;     // 縮小時の判定で、アイコンを持つメンバーの位置
    int32_t farSkipType = 0;       // 縮小時の判定で、隠す対象から外れる種類の番号
} g_mapIcon;

/// rip 相対の参照（disp が命令の end から数えた位置）が指すアドレスを返す
template <class T>
T* RipTarget(uint8_t* disp, uint8_t* end) {
    return reinterpret_cast<T*>(end + *reinterpret_cast<int32_t*>(disp));
}

void InstallScrollHooks(std::span<uint8_t> text) {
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

/// 配置物の地点のアイコンが釣りポイントか
bool IsFishingSpot(void* object) {
    auto component = static_cast<uint8_t*>(g_mapIcon.getComponent(object, g_mapIcon.locationType));
    if (!component) return false;
    auto id = *reinterpret_cast<void**>(component + g_mapIcon.locationIdOffset);
    if (!id) return false;
    auto location = g_mapIcon.findLocation(*g_mapIcon.locationTable, id);
    return location && *reinterpret_cast<GameString*>(location + g_mapIcon.iconNameOffset) == kFishingIcon;
}

void InstallIconHooks(std::span<uint8_t> text) {
    auto pane = Scan(text, Patterns::MapIconPaneInit);
    auto lists = Scan(text, Patterns::MapIconAreaLists);
    auto location = Scan(text, Patterns::MapIconLocation);
    auto iconData = Scan(text, Patterns::MapIconData);
    auto farZoom = Scan(text, Patterns::MapIconFarZoom);
    if (pane.size() != 1 || lists.size() != 1 || location.size() != 1 || iconData.size() != 1 || farZoom.size() != 1) {
        Log("Map icons: パターンが見つかりません");
        return;
    }
    g_mapIcon.paneFlagOffset = pane[0][13];
    g_mapIcon.argStackOffset = lists[0][27];
    g_mapIcon.addIcon = reinterpret_cast<AddIconFn>(CallTarget(lists[0] + 41));
    g_mapIcon.locationType = location[0][1];
    g_mapIcon.getComponent = reinterpret_cast<GetComponentFn>(CallTarget(location[0] + 5));
    g_mapIcon.locationIdOffset = location[0][22];
    g_mapIcon.locationTable = RipTarget<void*>(location[0] + 38, location[0] + 42);
    g_mapIcon.findLocation = reinterpret_cast<FindByNameFn>(CallTarget(location[0] + 42));
    g_mapIcon.iconNameOffset = location[0][59];
    g_mapIcon.iconTable = RipTarget<void*>(iconData[0] + 6, iconData[0] + 10);
    g_mapIcon.findIconData = reinterpret_cast<FindByNameFn>(CallTarget(iconData[0] + 10));
    g_mapIcon.farIconOffset = farZoom[0][3];
    g_mapIcon.getIconName = reinterpret_cast<GetIconNameFn>(CallTarget(farZoom[0] + 4));
    // 判定は種類の番号に足す値（負）と比べる上限からなり、番号がこの範囲を越えると隠す対象から外れる
    g_mapIcon.farSkipType = -static_cast<int8_t>(farZoom[0][24]) + farZoom[0][27] + 1;

    // 釣りポイントのアイコンは全体マップに出さないデータのため、表示枠を作る前に出すものとして書き換える
    Hook("Map fishing pane", pane[0] + 9, [](safetyhook::Context& c) {
        auto data = reinterpret_cast<uint8_t*>(c.r8 + c.r12);
        if (*reinterpret_cast<GameString*>(data) == kFishingFilter) data[g_mapIcon.paneFlagOffset] = g_settings.mapShowFishingSpots;
    });
    // 釣り場は地点のアイコンを登録する一覧に入っていないため、配置物をすべて並べた一覧から探して登録する（r15 は地域、r13 は全体マップ）
    Hook("Map fishing spots", lists[0] + 4, [](safetyhook::Context& c) {
        if (!g_settings.mapShowFishingSpots) return;
        auto objects = reinterpret_cast<void***>(c.r15 + kAreaObjectsOffset);
        auto arg4 = *reinterpret_cast<void**>(c.rsp + g_mapIcon.argStackOffset);
        for (auto it = objects[0]; it && it != objects[1]; ++it) {
            if (IsFishingSpot(*it)) g_mapIcon.addIcon(reinterpret_cast<void*>(c.r13), *it, reinterpret_cast<void*>(c.r14), arg4);
        }
    });
    // ファストトラベルできる地点のアイコンは、隠す対象の範囲から外れる番号として扱う
    Hook("Map fast travel far zoom", farZoom[0] + 22, [](safetyhook::Context& c) {
        if (!g_settings.mapKeepFastTravelVisible) return;
        auto icon = *reinterpret_cast<void**>(c.rbx + g_mapIcon.farIconOffset);
        auto data = g_mapIcon.findIconData(*g_mapIcon.iconTable, g_mapIcon.getIconName(icon));
        if (data && data[kIconFastTravelOffset]) c.rax = g_mapIcon.farSkipType;
    });
}

// 拡大率の下限を求めるためのマップ画面のメンバーの位置と、地図の表示に掛ける係数
struct MapZoomState {
    int32_t mapWidthOffset = 0;
    int32_t mapHeightOffset = 0;
    int32_t halfViewWidthOffset = 0;
    int32_t halfViewHeightOffset = 0;
    const float* displayScale = nullptr;
} g_mapZoom;

void InstallZoomHook(std::span<uint8_t> text) {
    auto clamp = Scan(text, Patterns::MapZoomClamp);
    auto size = Scan(text, Patterns::MapZoomSize);
    if (clamp.size() != 1 || size.size() != 1) {
        Log("Map zoom out: パターンが見つかりません");
        return;
    }
    auto offset = [&](size_t i) { return *reinterpret_cast<int32_t*>(size[0] + i); };
    g_mapZoom.mapWidthOffset = offset(4);
    g_mapZoom.mapHeightOffset = offset(31);
    g_mapZoom.halfViewWidthOffset = offset(39);
    g_mapZoom.halfViewHeightOffset = offset(59);
    g_mapZoom.displayScale = RipTarget<const float>(size[0] + 47, size[0] + 51);
    // 下限を倍率で割って下げる、ただし地図全体が表示範囲に収まる拡大率より下げない（ゲーム本来も地図が表示範囲より小さい地域では同じ式で下限を求める）
    Hook("Map zoom out", clamp[0] + 41, [](safetyhook::Context& c) {
        float multiplier = g_settings.mapZoomOut;
        if (multiplier <= 1.0f) return;
        auto member = [&](int32_t offset) { return *reinterpret_cast<float*>(c.rbx + offset); };
        float width = member(g_mapZoom.mapWidthOffset) * *g_mapZoom.displayScale;
        float height = member(g_mapZoom.mapHeightOffset) * *g_mapZoom.displayScale;
        if (width <= 0.0f || height <= 0.0f) return;
        float fit = std::min(member(g_mapZoom.halfViewWidthOffset) * 2.0f / width, member(g_mapZoom.halfViewHeightOffset) * 2.0f / height);
        c.xmm0.f32[0] = std::min(c.xmm0.f32[0], std::max(c.xmm0.f32[0] / multiplier, fit));
    });
}

}  // namespace

void InstallMapHooks(std::span<uint8_t> text) {
    InstallScrollHooks(text);
    InstallIconHooks(text);
    InstallZoomHook(text);
}
