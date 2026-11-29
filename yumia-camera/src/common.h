// 各機能のフックで共有する設定、ログ、パターンスキャン、フックの処理
#pragma once
#include <windows.h>

#include <safetyhook.hpp>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <format>
#include <fstream>
#include <mutex>
#include <span>
#include <string_view>
#include <vector>

// INI のホットリロードで別スレッドから更新されるため atomic で保持する
struct Settings {
    std::atomic<float> fieldFov{1.0f};
    std::atomic<float> fieldDistance{1.0f};
    std::atomic<float> fieldRotationSpeed{1.0f};
    std::atomic<float> fieldRotationAcceleration{0.0f};
    std::atomic<float> fieldRotationAccelerationTime{1.0f};
    std::atomic<float> fieldRotationInertia{0.0f};
    std::atomic<float> fieldTargetHeight{1.0f};
    std::atomic<float> fieldLookDownLimitExtension{0.0f};
    std::atomic<bool> fieldDisableLookUpRaise{false};
    std::atomic<float> fieldStickDeadZone{1.0f};
    std::atomic<float> battleFov{1.0f};
    std::atomic<float> battleDistance{1.0f};
    std::atomic<bool> battleSwapGuardAndSwitch{false};
    std::atomic<bool> keepCharacterVisible{false};
    std::atomic<float> mapRightStickScroll{0.0f};
    std::atomic<bool> mapShowFishingSpots{false};
    std::atomic<bool> mapKeepFastTravelVisible{false};
    std::atomic<float> mapZoomOut{1.0f};
    std::atomic<bool> housingMoveOutsideArea{false};
    std::atomic<bool> housingHideCharacter{false};
    std::atomic<bool> housingIgnoreBaseType{false};
    std::atomic<bool> shopSkipTradeTalk{false};
    std::atomic<float> vignetteStrength{1.0f};
};
extern Settings g_settings;

extern std::ofstream g_log;
extern std::mutex g_logMutex;

template <class... Args>
void Log(std::format_string<Args...> fmt, Args&&... args) {
    std::scoped_lock lock(g_logMutex);
    g_log << std::format(fmt, std::forward<Args>(args)...) << std::endl;
}

// 倍率適用後の視野角の上限（ラジアン、約 172 度）
constexpr float kMaxFov = 3.0f;

inline float ScaleFov(float fov, float multiplier) { return std::min(fov * multiplier, kMaxFov); }

// rflags のゼロフラグ、条件分岐の直前で立てると je は分岐し jne は分岐しなくなる
constexpr uintptr_t kZeroFlag = 0x40;

/// exe の .text セクションの範囲を返す
std::span<uint8_t> GetTextSection();
/// "48 8B ?? ..." 形式のパターンに一致するアドレスをすべて返す
std::vector<uint8_t*> Scan(std::span<uint8_t> text, std::string_view pattern);
/// call 命令の呼び出し先を返す
uint8_t* CallTarget(uint8_t* call);
/// ミッドフックを作成し、結果をログに書く
void Hook(const char* name, uint8_t* address, safetyhook::MidHookFn fn);

void InstallFieldHooks(std::span<uint8_t> text);
void InstallBattleHooks(std::span<uint8_t> text);
void InstallPhotoHooks(std::span<uint8_t> text);
void InstallMapHooks(std::span<uint8_t> text);
void InstallHousingHooks(std::span<uint8_t> text);
void InstallShopHooks(std::span<uint8_t> text);
void InstallGraphicsHooks(std::span<uint8_t> text);
void InstallPoolReallocFix(std::span<uint8_t> text);
