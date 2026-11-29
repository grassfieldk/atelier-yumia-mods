// YumiaCamera: ユミアのアトリエのカメラや操作を設定で変更し、ゲーム本体の落ちる不具合を修正する Mod
#include "common.h"
#include "patterns.h"

#include <chrono>
#include <filesystem>
#include <thread>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {

fs::path g_iniPath;

/// INI の値を読み込み、範囲内に丸めて返す（未設定または数値でなければ既定値）
float ReadFloat(const wchar_t* section, const wchar_t* key, float minValue, float maxValue, float defaultValue = 1.0f) {
    wchar_t buf[64]{};
    GetPrivateProfileStringW(section, key, L"", buf, static_cast<DWORD>(std::size(buf)), g_iniPath.c_str());
    wchar_t* end = nullptr;
    float value = std::wcstof(buf, &end);
    return end != buf ? std::clamp(value, minValue, maxValue) : defaultValue;
}

bool ReadBool(const wchar_t* section, const wchar_t* key) {
    return GetPrivateProfileIntW(section, key, 0, g_iniPath.c_str()) != 0;
}

void LoadSettings() {
    g_settings.fieldFov = ReadFloat(L"Field", L"FovMultiplier", 0.2f, 3.0f);
    g_settings.fieldDistance = ReadFloat(L"Field", L"DistanceMultiplier", 0.1f, 10.0f);
    g_settings.fieldRotationSpeed = ReadFloat(L"Field", L"RotationSpeedMultiplier", 0.1f, 10.0f);
    g_settings.fieldRotationAcceleration = ReadFloat(L"Field", L"RotationAcceleration", 0.0f, 5.0f, 0.0f);
    g_settings.fieldRotationAccelerationTime = ReadFloat(L"Field", L"RotationAccelerationTime", 0.1f, 5.0f);
    g_settings.fieldRotationInertia = ReadFloat(L"Field", L"RotationInertiaTime", 0.0f, 1.0f, 0.0f);
    g_settings.fieldTargetHeight = ReadFloat(L"Field", L"TargetHeightMultiplier", 0.0f, 2.0f);
    g_settings.fieldLookDownLimitExtension = ReadFloat(L"Field", L"LookDownLimitExtension", 0.0f, 90.0f, 0.0f);
    g_settings.fieldDisableLookUpRaise = ReadBool(L"Field", L"DisableLookUpRaise");
    g_settings.fieldStickDeadZone = ReadFloat(L"Field", L"StickDeadZoneMultiplier", 0.0f, 1.0f);
    g_settings.battleFov = ReadFloat(L"Battle", L"FovMultiplier", 0.2f, 3.0f);
    g_settings.battleDistance = ReadFloat(L"Battle", L"DistanceMultiplier", 0.1f, 10.0f);
    g_settings.battleSwapGuardAndSwitch = ReadBool(L"Battle", L"SwapGuardAndSwitch");
    g_settings.keepCharacterVisible = ReadBool(L"PhotoMode", L"KeepCharacterVisible");
    g_settings.mapRightStickScroll = ReadFloat(L"Map", L"RightStickScrollSpeed", 0.0f, 5.0f, 0.0f);
    g_settings.mapShowFishingSpots = ReadBool(L"Map", L"ShowFishingSpots");
    g_settings.mapKeepFastTravelVisible = ReadBool(L"Map", L"KeepFastTravelVisible");
    g_settings.mapZoomOut = ReadFloat(L"Map", L"ZoomOutMultiplier", 1.0f, 10.0f);
    g_settings.housingMoveOutsideArea = ReadBool(L"Housing", L"MoveOutsideArea");
    g_settings.housingHideCharacter = ReadBool(L"Housing", L"HideCharacter");
    g_settings.housingIgnoreBaseType = ReadBool(L"Housing", L"IgnoreBaseType");
    g_settings.shopSkipTradeTalk = ReadBool(L"Shop", L"SkipTradeTalk");
    g_settings.vignetteStrength = ReadFloat(L"Graphics", L"VignetteStrength", 0.0f, 2.0f);
    Log("設定: Field FOV={} Distance={} RotationSpeed={} Acceleration={} AccelerationTime={} InertiaTime={} TargetHeight={} "
        "LookDownLimitExtension={} DisableLookUpRaise={} StickDeadZone={} / Battle FOV={} Distance={} SwapGuardAndSwitch={} / PhotoMode KeepCharacterVisible={} "
        "/ Map RightStickScrollSpeed={} ShowFishingSpots={} KeepFastTravelVisible={} ZoomOutMultiplier={} / Housing MoveOutsideArea={} HideCharacter={} IgnoreBaseType={} / Shop SkipTradeTalk={} / Graphics VignetteStrength={}",
        g_settings.fieldFov.load(), g_settings.fieldDistance.load(), g_settings.fieldRotationSpeed.load(),
        g_settings.fieldRotationAcceleration.load(), g_settings.fieldRotationAccelerationTime.load(),
        g_settings.fieldRotationInertia.load(), g_settings.fieldTargetHeight.load(),
        g_settings.fieldLookDownLimitExtension.load(), g_settings.fieldDisableLookUpRaise.load(), g_settings.fieldStickDeadZone.load(),
        g_settings.battleFov.load(), g_settings.battleDistance.load(), g_settings.battleSwapGuardAndSwitch.load(),
        g_settings.keepCharacterVisible.load(), g_settings.mapRightStickScroll.load(), g_settings.mapShowFishingSpots.load(),
        g_settings.mapKeepFastTravelVisible.load(), g_settings.mapZoomOut.load(), g_settings.housingMoveOutsideArea.load(),
        g_settings.housingHideCharacter.load(), g_settings.housingIgnoreBaseType.load(), g_settings.shopSkipTradeTalk.load(), g_settings.vignetteStrength.load());
}

/// INI の更新日時を監視し、変更されたら再読み込みする
[[noreturn]] void WatchSettings() {
    std::error_code ec;
    auto last = fs::last_write_time(g_iniPath, ec);
    for (;;) {
        std::this_thread::sleep_for(500ms);
        auto now = fs::last_write_time(g_iniPath, ec);
        if (!ec && now != last) {
            last = now;
            LoadSettings();
        }
    }
}

DWORD WINAPI Init(LPVOID) {
    LoadSettings();

    // exe のコードは SteamStub により起動直後に復号されるため、パターンが見つかるまで待つ
    auto text = GetTextSection();
    const std::string_view required[] = {Patterns::FieldDistance, Patterns::Battle};
    auto deadline = std::chrono::steady_clock::now() + 60s;
    while (!std::ranges::all_of(required, [&](auto p) { return !Scan(text, p).empty(); })) {
        if (std::chrono::steady_clock::now() > deadline) {
            Log("パターンが見つかりません、対応していないゲームバージョンの可能性があります");
            break;
        }
        std::this_thread::sleep_for(200ms);
    }

    InstallFieldHooks(text);
    InstallBattleHooks(text);
    InstallPhotoHooks(text);
    InstallMapHooks(text);
    InstallHousingHooks(text);
    InstallShopHooks(text);
    InstallGraphicsHooks(text);
    InstallPoolReallocFix(text);
    Log("初期化完了");
    WatchSettings();
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(module, path, MAX_PATH);
        auto dir = fs::path(path).parent_path();
        g_iniPath = dir / L"YumiaCamera.ini";
        g_log.open(dir / L"YumiaCamera.log", std::ios::trunc);
        if (auto thread = CreateThread(nullptr, 0, Init, nullptr, 0, nullptr)) CloseHandle(thread);
    }
    return TRUE;
}
