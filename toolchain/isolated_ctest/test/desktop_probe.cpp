// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <cwchar>

int main() {
    wchar_t current_name[256] = {};
    wchar_t input_name[256] = {};
    const auto input = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    if (!input) {
        return 1;
    }
    const bool input_read =
        GetUserObjectInformationW(input, UOI_NAME, input_name,
                                  sizeof(input_name), nullptr) != FALSE;
    CloseDesktop(input);
    if (!input_read ||
        !GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()),
                                   UOI_NAME, current_name, sizeof(current_name),
                                   nullptr) ||
        std::wcsncmp(current_name, L"ViewFerryTests_", 15) != 0 ||
        _wcsicmp(current_name, input_name) == 0) {
        return 2;
    }
    const auto window = CreateWindowExW(
        0, L"STATIC", L"Private desktop probe", WS_POPUP, 0, 0, 10, 10, nullptr,
        nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window || !DestroyWindow(window)) {
        return 3;
    }
    std::puts("Created a hidden window on the test desktop.");
    return 0;
}
