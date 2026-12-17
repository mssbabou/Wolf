#include "UrlProtocol.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>

static void setString(const wchar_t* subKey, const wchar_t* name, const std::wstring& value) {
    RegSetKeyValueW(HKEY_CURRENT_USER, subKey, name, REG_SZ, value.c_str(),
                    static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
}

void registerUrlProtocol() {
    wchar_t exe[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (length == 0 || length == MAX_PATH) return;

    setString(L"Software\\Classes\\gmap", nullptr, L"URL:Ulvesteen map");
    setString(L"Software\\Classes\\gmap", L"URL Protocol", L"");
    setString(L"Software\\Classes\\gmap\\shell\\open\\command", nullptr,
              L"\"" + std::wstring(exe, length) + L"\" \"%1\"");
}
#else
void registerUrlProtocol() {}
#endif
