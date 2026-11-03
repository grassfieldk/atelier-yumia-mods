// dinput8.dll として配置した場合に、本来の dinput8.dll へ呼び出しを転送する
#include <windows.h>
#include <unknwn.h>

#include <string>

using DirectInput8CreateFn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, IUnknown*);

extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE inst, DWORD version, REFIID riid, LPVOID* out, IUnknown* outer) {
    static auto original = [] {
        wchar_t dir[MAX_PATH];
        GetSystemDirectoryW(dir, MAX_PATH);
        auto module = LoadLibraryW((std::wstring(dir) + L"\\dinput8.dll").c_str());
        return module ? reinterpret_cast<DirectInput8CreateFn>(GetProcAddress(module, "DirectInput8Create")) : nullptr;
    }();
    return original ? original(inst, version, riid, out, outer) : E_FAIL;
}
