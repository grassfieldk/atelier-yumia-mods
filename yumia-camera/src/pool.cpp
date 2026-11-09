// ゲームの一時メモリは 4 MB のブロックを固定数持ち、確保し直しても古いブロックを解放しない
// 配列を何度も広げる処理でブロックを使い切ったり、配列が 1 ブロックに収まらなくなったりすると、
// 確保に失敗したまま書き込んで落ちる
// コピーが終わった時点で古いブロックを解放し、ブロックに収まらない大きさは通常のメモリで確保する
#include "common.h"
#include "patterns.h"

#include <cstring>
#include <unordered_map>

namespace {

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

}  // namespace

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
