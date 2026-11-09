#include "common.h"

#include <cstring>
#include <string>

Settings g_settings;
std::ofstream g_log;
std::mutex g_logMutex;

namespace {
std::vector<SafetyHookMid>* g_hooks = new std::vector<SafetyHookMid>();  // 終了時に解除しないよう意図的に解放しない
}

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
