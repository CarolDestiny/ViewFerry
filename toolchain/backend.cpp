// SPDX-License-Identifier: Apache-2.0

#include "probe.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <d2d1.h>
#include <windows.h>
#include <wrl/client.h>

#include <thread>

bool ProbeWindowsDependencies() {
    bool ready = false;
    std::jthread worker([&ready] {
        MSG message{};
        PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);

        Microsoft::WRL::ComPtr<ID2D1Factory> factory;
        ready = SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                            factory.GetAddressOf()));
    });
    worker.join();
    return ready;
}
