// YumiaCamera: ユミアのアトリエのカメラ視野角と距離を倍率で変更し、写真モードでキャラクターが消える処理を無効にする Mod
#include <windows.h>

#include <safetyhook.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <mutex>
#include <span>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {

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
} g_settings;

// 倍率適用後の視野角の上限（ラジアン、約 172 度）
constexpr float kMaxFov = 3.0f;
constexpr float kDegToRad = 0.017453292f;
// 見下ろす限界を広げたときの上限（ラジアン、85 度）、いっぱいまで見下ろしたときにカメラの向きが反転しないようにする
constexpr float kMaxPitch = 85.0f * kDegToRad;

fs::path g_iniPath;
std::ofstream g_log;
std::mutex g_logMutex;
std::vector<SafetyHookMid>* g_hooks = new std::vector<SafetyHookMid>();  // 終了時に解除しないよう意図的に解放しない

template <class... Args>
void Log(std::format_string<Args...> fmt, Args&&... args) {
    std::scoped_lock lock(g_logMutex);
    g_log << std::format(fmt, std::forward<Args>(args)...) << std::endl;
}

/// INI の値を読み込み、範囲内に丸めて返す（未設定または数値でなければ既定値）
float ReadFloat(const wchar_t* section, const wchar_t* key, float minValue, float maxValue, float defaultValue = 1.0f) {
    wchar_t buf[64]{};
    GetPrivateProfileStringW(section, key, L"", buf, static_cast<DWORD>(std::size(buf)), g_iniPath.c_str());
    wchar_t* end = nullptr;
    float value = std::wcstof(buf, &end);
    return end != buf ? std::clamp(value, minValue, maxValue) : defaultValue;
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
    g_settings.fieldDisableLookUpRaise = GetPrivateProfileIntW(L"Field", L"DisableLookUpRaise", 0, g_iniPath.c_str()) != 0;
    g_settings.fieldStickDeadZone = ReadFloat(L"Field", L"StickDeadZoneMultiplier", 0.0f, 1.0f);
    g_settings.battleFov = ReadFloat(L"Battle", L"FovMultiplier", 0.2f, 3.0f);
    g_settings.battleDistance = ReadFloat(L"Battle", L"DistanceMultiplier", 0.1f, 10.0f);
    g_settings.battleSwapGuardAndSwitch = GetPrivateProfileIntW(L"Battle", L"SwapGuardAndSwitch", 0, g_iniPath.c_str()) != 0;
    g_settings.keepCharacterVisible = GetPrivateProfileIntW(L"PhotoMode", L"KeepCharacterVisible", 0, g_iniPath.c_str()) != 0;
    g_settings.mapRightStickScroll = ReadFloat(L"Map", L"RightStickScrollSpeed", 0.0f, 5.0f, 0.0f);
    Log("設定: Field FOV={} Distance={} RotationSpeed={} Acceleration={} AccelerationTime={} InertiaTime={} TargetHeight={} "
        "LookDownLimitExtension={} DisableLookUpRaise={} StickDeadZone={} / Battle FOV={} Distance={} SwapGuardAndSwitch={} / PhotoMode KeepCharacterVisible={} "
        "/ Map RightStickScrollSpeed={}",
        g_settings.fieldFov.load(), g_settings.fieldDistance.load(), g_settings.fieldRotationSpeed.load(),
        g_settings.fieldRotationAcceleration.load(), g_settings.fieldRotationAccelerationTime.load(),
        g_settings.fieldRotationInertia.load(), g_settings.fieldTargetHeight.load(),
        g_settings.fieldLookDownLimitExtension.load(), g_settings.fieldDisableLookUpRaise.load(), g_settings.fieldStickDeadZone.load(),
        g_settings.battleFov.load(), g_settings.battleDistance.load(), g_settings.battleSwapGuardAndSwitch.load(),
        g_settings.keepCharacterVisible.load(), g_settings.mapRightStickScroll.load());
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

/// exe の .text セクションの範囲を返す
std::span<uint8_t> GetTextSection() {
    auto base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto section = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (std::memcmp(section->Name, ".text", 6) == 0) {
            return {base + section->VirtualAddress, section->Misc.VirtualSize};
        }
    }
    return {};
}

/// "48 8B ?? ..." 形式のパターンに一致するアドレスをすべて返す
std::vector<uint8_t*> Scan(std::span<uint8_t> text, std::string_view pattern) {
    std::vector<int> bytes;
    for (size_t i = 0; i < pattern.size(); i += 3) {
        bytes.push_back(pattern[i] == '?' ? -1 : std::stoi(std::string(pattern.substr(i, 2)), nullptr, 16));
    }
    std::vector<uint8_t*> results;
    for (size_t i = 0; i + bytes.size() <= text.size(); ++i) {
        size_t j = 0;
        while (j < bytes.size() && (bytes[j] < 0 || text[i + j] == bytes[j])) ++j;
        if (j == bytes.size()) results.push_back(&text[i]);
    }
    return results;
}

uint8_t* CallTarget(uint8_t* call) { return call + 5 + *reinterpret_cast<int32_t*>(call + 1); }

void Hook(const char* name, uint8_t* address, safetyhook::MidHookFn fn) {
    auto hook = safetyhook::create_mid(address, fn);
    auto base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    if (hook) {
        Log("{}: フック成功 (exe+{:X})", name, address - base);
        g_hooks->push_back(std::move(hook));
    } else {
        Log("{}: フック失敗 (exe+{:X})", name, address - base);
    }
}

// 各フック箇所のパターン
// ゲーム内のカメラは「パラメータ（視野角・距離）」から毎フレーム視点位置を計算し、
// 状況によっては実際のカメラ位置からパラメータへ値を書き戻す
// 書き戻し時に倍率で割らないと倍率が累積するため、計算時に掛けて書き戻し時に割る
struct Patterns {
    // フィールド: 視野角をカメラへ設定する直前（通常カメラと別モードの 2 箇所）
    static constexpr std::string_view FieldFov = "48 8B 98 F0 00 00 00 E8 ?? ?? ?? ?? 0F 28 C8 48 8B ?? FF D3";
    // フィールド: 記録済みのカメラ状態から視野角を書き戻す箇所
    static constexpr std::string_view FieldFovSync = "41 0F 2E C8 7A 02 74 1F 48 8B 4B 50 E8 ?? ?? ?? ?? 48 8B 4B 50 41 B9 07 00 00 00";
    // フィールド: 距離パラメータから視点位置を計算する箇所（通常カメラ）
    static constexpr std::string_view FieldDistance = "49 8B 4E 50 E8 ?? ?? ?? ?? 0F 28 F0 49 8B 46 28 48 85 C0 0F 84";
    // フィールド: 距離パラメータから視点位置を計算する箇所（別モードのカメラ、引数で距離を受け取る）
    static constexpr std::string_view FieldDistanceAlt = "48 8B 41 28 44 0F 28 CB 49 8B F0 48 8B FA 48 8B D9";
    // フィールド: 壁との衝突後の実距離を書き戻す箇所（距離設定関数の呼び出しが 2 つ）
    static constexpr std::string_view FieldDistanceCollision = "48 8B 4E 50 0F 57 C0 F3 0F 51 C2 0F 28 C8 E8 ?? ?? ?? ?? EB 22 0F 28 C2 E8 ?? ?? ?? ?? 48 8B 4E 50 0F 28 C8 E8";
    // フィールド: 記録済みのカメラ状態から距離を書き戻す箇所
    static constexpr std::string_view FieldDistanceSync = "48 8B 4B 50 41 0F 28 CA E8 ?? ?? ?? ??";
    // フィールド: 現在のカメラ位置から距離を書き戻す箇所（イベント終了時など）
    static constexpr std::string_view FieldDistanceCamera = "0F 28 C8 48 8B CD E8 ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? 48 8B CE";
    // フィールド: 入力から求めた 1 フレームの回転量（縦と横の 2 箇所）を読み込んだ直後
    static constexpr std::string_view FieldRotation = "F3 0F 10 78 ?? 41 0F 2E F8 7A 02 74 19 48 8B 4F 50 E8 ?? ?? ?? ?? 48 8B 4F 50 F3 0F 58 C7";
    // フィールド: カメラデータの上下回転の限界をラジアンに変換した直後（xmm1 が見下ろす側、xmm2 が見上げる側）
    static constexpr std::string_view FieldPitchLimit = "F3 0F 10 50 ?? F3 0F 10 48 ?? F3 0F 59 0D ?? ?? ?? ?? F3 0F 59 15 ?? ?? ?? ?? F3 0F 5D CB";
    // フィールド: 見上げる角度に応じて注視点を持ち上げる関数の冒頭（有効フラグと角度のしきい値の判定）
    static constexpr std::string_view FieldLookUpRaise = "80 7F 48 00 0F 84 ?? ?? ?? ?? F3 0F 10 47 40 F3 0F 59 05 ?? ?? ?? ?? 0F 2F F0 0F 83";
    // フィールド: キャラクターの位置から注視点までのずれを返す関数（高さを xmm0 に読み込んだ直後）
    static constexpr std::string_view FieldTargetOffset ="48 8B 41 68 48 85 C0 75 31 F3 0F 10 15 ?? ?? ?? ?? 48 8B C2 F3 0F 10 0D ?? ?? ?? ?? F3 0F 10 05 ?? ?? ?? ?? F3 0F 11 02 F3 0F 11 4A 04 F3 0F 11 52 08 C7 42 0C 00 00 00 00 C3 F3 0F 10 48 38 F3 0F 10 40 34 8B 40 30 89 02 48 8B C2";
    // フィールド: カメラ操作のスティックの縦横どちらかがしきい値を超えたかの判定（xmm0 が入力の絶対値、xmm8 がしきい値、2 箇所）
    static constexpr std::string_view FieldStickThreshold = "44 0F 2F C9 F3 0F 10 35 ?? ?? ?? ?? 0F 28 C1 76 03 0F 57 C6 F3 44 0F 10 05 ?? ?? ?? ?? 41 0F 2F C0 0F 29 7C 24 70 F3 0F 10 7C 24 20 0F 87 ?? ?? ?? ?? 44 0F 2F CF 0F 28 C7 76 03 0F 57 C6 41 0F 2F C0 0F 87";
    // フィールド: スティックの入力をデッドゾーン（xmm2）の外側から曲線で立ち上げる関数の呼び出し（射撃中の横、通常の横、縦の 3 箇所）
    static constexpr std::string_view FieldStickCurve = "80 7B 2F 00 48 8B CB 74 13 F3 41 0F 10 14 24 E8 ?? ?? ?? ?? F3 41 0F 10 55 00 EB 0F F3 0F 10 55 00 E8 ?? ?? ?? ?? F3 41 0F 10 17 0F 28 CF 48 8B CB 44 0F 28 C0 E8";
    // 戦闘: カメラの視点・注視点・視野角を読み込んだ直後
    static constexpr std::string_view Battle = "0F 10 40 20 0F 29 45 90 0F 10 48 30 0F 29 4D A0 48 8B 4C CF 50 F3 44 0F 10 49 40 F3 44 0F 10 51 44 48 8B 01";
    // 操作名のハッシュからボタン割り当てを探す関数の冒頭
    static constexpr std::string_view FindKeyAssign = "8B 52 0C 4C 8B D1 49 BB B3 01 00 00 00 01 00 00 44 0F B6 CA 48 B8 25 23 22 84 E4 9C F2 CB 4C 33 C8 8B C2 4D 0F AF CB C1 E8 08 44 0F B6 C0 8B C2 4D 33 C8 C1 E8 10 4D 8B 82 C0 00 00 00";
    // 写真モード: カメラの距離と角度から求めた非表示フラグ（sil）を書き込む箇所
    static constexpr std::string_view PhotoHide = "40 88 B3 ?? ?? ?? ?? 48 8B B4 24 ?? ?? ?? ?? 48 8B AC 24 ?? ?? ?? ?? EB ?? C6 81 ?? ?? ?? ?? 00";
    // キャラクターのフェード: カメラが近いと判定したら透明度の目標を 0 にする分岐（判定が 2 系統ある）
    static constexpr std::string_view CameraFade = "80 7C 24 20 00 0F 57 FF 0F 85 ?? ?? ?? ?? 80 BB ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 33 D2 48 8B 48 40 E8";
    // マップ: カーソル移動のために左スティックを読む箇所（入力管理を返す関数の呼び出しと、マップの操作割り当ての番号を含む）
    static constexpr std::string_view MapCursorStick = "E8 ?? ?? ?? ?? 48 8D 4D 07 33 F6 48 89 4C 24 20 4C 8D 45 BB 48 8B C8 48 89 75 07 41 B9 ?? ?? ?? ?? 48 89 75 0F 48 8D 55 B7 E8";
    // マップ: カーソルの移動量を求める箇所（xmm2 が速さ、xmm7 が経過時間、xmm0 がマップ側の係数）
    static constexpr std::string_view MapCursorSpeed = "F3 0F 59 15 ?? ?? ?? ?? 0F 28 DF 48 8B CB F3 0F 10 83 ?? ?? ?? ?? 0F 28 CA F3 0F 59 55 ?? F3 0F 59 CE F3 0F 59 D7 F3 0F 59 CF F3 0F 59 D0 F3 0F 59 C8 E8";
    // マップ: カーソルの移動処理で、スティックの入力があるか（r15b）を求めた直後
    static constexpr std::string_view MapCursorInput = "45 32 E4 C7 44 24 28 00 00 00 00 45 0F 57 FF C7 44 24 2C 00 00 00 00 33 D2 48 89 B4 24 ?? ?? ?? ?? 41 B8";
    // マップ: カーソルが画面端を越えた分（xmm10、xmm9）だけ地図をスクロールするかの判定
    static constexpr std::string_view MapScroll = "41 0F 28 C2 41 0F 54 C5 41 0F 2F C6 73 ?? 41 0F 28 C1 41 0F 54 C5 41 0F 2F C6 73 ?? F3 0F 10 44 24 ?? 41 0F 54 C5";
    // 右スティックの入力を返す関数の呼び出し（マップでは使われていないため、他の画面の処理から呼び出し先を求める）
    static constexpr std::string_view RightStick = "41 B9 ?? ?? ?? ?? 48 89 7C 24 20 4C 8D 45 77 48 8B C8 48 8D 55 67 E8";
    // 一時メモリのブロックを確保し直す関数の冒頭（rcx がアロケーター、rdx が古いブロック、r8 が大きさ）
    static constexpr std::string_view PoolReallocEntry = "4C 89 44 24 18 48 89 54 24 10 55 41 56 48 83 EC 48 4D 8B F0 48 8B E9 4C 3B 41 18 76 0A";
    // 一時メモリのブロックを解放する関数の冒頭（rdx が解放するブロック）
    static constexpr std::string_view PoolFree = "48 83 EC 28 48 85 D2 74 ?? 48 8B 41 18 48 89 5C 24 30 48 89 74 24 38 48 89 7C 24 20 48 8D 79 30 8B 34 02";
    // 一時メモリのブロックを確保し直す関数で、古いブロックの内容を新しいブロックへコピーした直後（rsi が新しいブロック、rbp がアロケーター）
    static constexpr std::string_view PoolRealloc = "48 85 C0 74 0E 4D 8B C6 48 8B D0 48 8B CE E8 ?? ?? ?? ?? 48 8B C6 48 8B 74 24 40 48 83 C4 48 41 5E 5D C3";
};

constexpr uintptr_t kZeroFlag = 0x40;

float ScaleFov(float fov, float multiplier) { return std::min(fov * multiplier, kMaxFov); }

// 回転し続けている時間、入力がなくなってからの時間、入力中の最後の回転の速さ（縦と横で別々に保持する）
struct RotationState {
    float heldSeconds = 0.0f;
    float releasedSeconds = 0.0f;
    float velocity = 0.0f;  // 1 秒あたりの回転量
    std::chrono::steady_clock::time_point last;
} g_rotation[2];

/// 0 から 1 の経過割合を、始めと終わりの変化が緩やかな曲線に変換する
float SmoothStep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/// 1 フレームの回転量に倍率を掛け、回転し続けた時間に応じて加速させる
/// 入力がなくなった後は、速さによらず一定の時間をかけて直前の速さから 0 まで減速させる
/// 加速と減速はどちらも始めと終わりが緩やかになるよう曲線で変化させる
float ScaleRotation(float delta, RotationState& state) {
    auto now = std::chrono::steady_clock::now();
    float dt = std::min(std::chrono::duration<float>(now - state.last).count(), 0.1f);
    state.last = now;
    if (dt <= 0.0f) return delta * g_settings.fieldRotationSpeed;
    if (delta == 0.0f) {
        state.heldSeconds = 0.0f;
        state.releasedSeconds += dt;
        float inertia = g_settings.fieldRotationInertia;
        float remaining = inertia > 0.0f ? 1.0f - SmoothStep(state.releasedSeconds / inertia) : 0.0f;
        return state.velocity * remaining * dt;
    }
    state.releasedSeconds = 0.0f;
    state.heldSeconds += dt;
    float ramp = SmoothStep(state.heldSeconds / g_settings.fieldRotationAccelerationTime);
    float scaled = delta * g_settings.fieldRotationSpeed * (1.0f + g_settings.fieldRotationAcceleration * ramp);
    state.velocity = scaled / dt;
    return scaled;
}

void InstallHooks(std::span<uint8_t> text) {
    for (auto p : Scan(text, Patterns::FieldFov)) {
        Hook("Field FOV", p + 12, [](safetyhook::Context& c) { c.xmm0.f32[0] = ScaleFov(c.xmm0.f32[0], g_settings.fieldFov); });
    }
    if (auto r = Scan(text, Patterns::FieldFovSync); r.size() == 1) {
        Hook("Field FOV sync", r[0] + 12, [](safetyhook::Context& c) { c.xmm1.f32[0] /= g_settings.fieldFov; });
    }
    if (auto r = Scan(text, Patterns::FieldDistance); r.size() == 1) {
        Hook("Field distance", r[0] + 9, [](safetyhook::Context& c) { c.xmm0.f32[0] *= g_settings.fieldDistance; });
    }
    if (auto r = Scan(text, Patterns::FieldDistanceAlt); r.size() == 1) {
        Hook("Field distance alt", r[0] + 4, [](safetyhook::Context& c) { c.xmm3.f32[0] *= g_settings.fieldDistance; });
    }
    if (auto r = Scan(text, Patterns::FieldRotation); r.size() == 2) {
        Hook("Field rotation", r[0] + 5, [](safetyhook::Context& c) { c.xmm7.f32[0] = ScaleRotation(c.xmm7.f32[0], g_rotation[0]); });
        Hook("Field rotation", r[1] + 5, [](safetyhook::Context& c) { c.xmm7.f32[0] = ScaleRotation(c.xmm7.f32[0], g_rotation[1]); });
    }
    if (auto r = Scan(text, Patterns::FieldTargetOffset); r.size() == 1) {
        Hook("Field target height", r[0] + 0x49, [](safetyhook::Context& c) { c.xmm0.f32[0] *= g_settings.fieldTargetHeight; });
    }
    // 見上げる側は限界の手前から注視点を持ち上げる動きに切り替わるため、見下ろす側だけを広げる
    if (auto r = Scan(text, Patterns::FieldPitchLimit); r.size() == 1) {
        Hook("Field look down limit", r[0] + 0x1A, [](safetyhook::Context& c) {
            float& limit = c.xmm1.f32[0];
            limit = std::max(limit, std::min(limit + g_settings.fieldLookDownLimitExtension * kDegToRad, kMaxPitch));
        });
    }
    if (auto r = Scan(text, Patterns::FieldLookUpRaise); r.size() == 1) {
        // 有効フラグの je の直前で ZF を立て、持ち上げる処理を飛ばす
        Hook("Field look up raise", r[0] + 4, [](safetyhook::Context& c) {
            if (g_settings.fieldDisableLookUpRaise) c.rflags |= kZeroFlag;
        });
    }
    // スティックの入力は、しきい値の判定を通った後にデッドゾーンの外側から曲線で立ち上がるため、両方を狭める
    if (auto r = Scan(text, Patterns::FieldStickThreshold); r.size() == 1) {
        // xmm8 は後でマウスの感度にも使われるため、しきい値ではなく比較する入力の側を書き換える
        auto threshold = [](safetyhook::Context& c) {
            float& value = c.xmm0.f32[0];
            value = value > c.xmm8.f32[0] * g_settings.fieldStickDeadZone ? c.xmm8.f32[0] + 1.0f : 0.0f;
        };
        Hook("Field stick threshold", r[0] + 0x1D, threshold);
        Hook("Field stick threshold", r[0] + 0x3E, threshold);
    }
    if (auto r = Scan(text, Patterns::FieldStickCurve); r.size() == 1) {
        for (int offset : {0x0F, 0x21, 0x35}) {
            Hook("Field stick dead zone", r[0] + offset, [](safetyhook::Context& c) { c.xmm2.f32[0] *= g_settings.fieldStickDeadZone; });
        }
    }

    // 距離の書き戻しは、呼び出し先が距離設定関数であることを確認してからフックする
    auto collision = Scan(text, Patterns::FieldDistanceCollision);
    if (collision.size() != 1) {
        Log("Field distance collision: パターンが見つからないため距離の書き戻し補正を行いません");
        return;
    }
    auto setter = CallTarget(collision[0] + 14);
    auto divide = [](safetyhook::Context& c) { c.xmm1.f32[0] /= g_settings.fieldDistance; };
    std::vector<std::pair<const char*, uint8_t*>> writeBacks{
        {"Field distance collision", collision[0] + 14},
        {"Field distance collision", collision[0] + 36},
    };
    if (auto r = Scan(text, Patterns::FieldDistanceSync); r.size() == 1) writeBacks.emplace_back("Field distance sync", r[0] + 8);
    if (auto r = Scan(text, Patterns::FieldDistanceCamera); r.size() == 1) writeBacks.emplace_back("Field distance camera", r[0] + 6);
    for (auto [name, p] : writeBacks) {
        if (CallTarget(p) == setter) {
            Hook(name, p, divide);
        } else {
            Log("{}: 呼び出し先が一致しないためスキップ", name);
        }
    }
}

void InstallBattleHook(std::span<uint8_t> text) {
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

void InstallBattleButtonHook(std::span<uint8_t> text) {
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

using PoolFreeFn = void (*)(void* pool, void* block);

// ブロックに収まらない大きさのときに代わりに確保したメモリと、その大きさ
struct LargeBlocks {
    std::mutex mutex;
    std::unordered_map<void*, size_t> sizes;
    uint8_t* ret = nullptr;  // 確保し直す関数から呼び出し元へ戻る ret 命令
} g_largeBlocks;

void FreePoolBlock(uintptr_t pool, void* block) {
    auto free = (*reinterpret_cast<PoolFreeFn**>(pool))[0x58 / 8];
    free(reinterpret_cast<void*>(pool), block);
}

// ゲームの一時メモリは 4 MB のブロックを固定数持ち、確保し直しても古いブロックを解放しない
// 配列を何度も広げる処理でブロックを使い切ったり、配列が 1 ブロックに収まらなくなったりすると、
// 確保に失敗したまま書き込んで落ちる
// コピーが終わった時点で古いブロックを解放し、ブロックに収まらない大きさは通常のメモリで確保する
void InstallPoolReallocFix(std::span<uint8_t> text) {
    auto entry = Scan(text, Patterns::PoolReallocEntry);
    auto copied = Scan(text, Patterns::PoolRealloc);
    auto free = Scan(text, Patterns::PoolFree);
    if (entry.size() != 1 || copied.size() != 1 || free.size() != 1) {
        Log("Pool realloc: パターンが見つかりません");
        return;
    }
    g_largeBlocks.ret = entry[0] + 0x26;
    Hook("Pool realloc large", entry[0], [](safetyhook::Context& c) {
        size_t blockSize = *reinterpret_cast<size_t*>(c.rcx + 0x18);
        size_t size = c.r8;
        if (size <= blockSize) return;
        auto block = VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (block) {
            auto oldBlock = reinterpret_cast<void*>(c.rdx);
            if (oldBlock) {
                size_t oldSize = blockSize;
                {
                    std::lock_guard lock(g_largeBlocks.mutex);
                    if (auto it = g_largeBlocks.sizes.find(oldBlock); it != g_largeBlocks.sizes.end()) oldSize = it->second;
                }
                std::memcpy(block, oldBlock, std::min(size, oldSize));
                FreePoolBlock(c.rcx, oldBlock);
            }
            std::lock_guard lock(g_largeBlocks.mutex);
            g_largeBlocks.sizes[block] = size;
        }
        c.rax = reinterpret_cast<uintptr_t>(block);
        c.rip = reinterpret_cast<uintptr_t>(g_largeBlocks.ret);
    });
    Hook("Pool realloc", copied[0] + 0x13, [](safetyhook::Context& c) {
        auto oldBlock = *reinterpret_cast<void**>(c.rsp + 0x68);
        if (oldBlock && c.rsi) FreePoolBlock(c.rbp, oldBlock);
    });
    Hook("Pool free", free[0], [](safetyhook::Context& c) {
        auto block = reinterpret_cast<void*>(c.rdx);
        if (!block) return;
        std::lock_guard lock(g_largeBlocks.mutex);
        if (g_largeBlocks.sizes.erase(block)) {
            VirtualFree(block, 0, MEM_RELEASE);
            c.rdx = 0;
        }
    });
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

    InstallHooks(text);
    InstallBattleHook(text);
    InstallBattleButtonHook(text);
    InstallPhotoHooks(text);
    InstallMapHooks(text);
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
