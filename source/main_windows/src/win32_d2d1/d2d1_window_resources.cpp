// SPDX-License-Identifier: Apache-2.0

#include <d2d1.h>
#include <windows.h>
#include <wrl/client.h>

#include <view_ferry/d2d1_window_resources.hpp>

#include "main_windows_impl.hpp"

namespace view_ferry {
    D2D1WindowResources::~D2D1WindowResources() noexcept { reset(); }

    ErrorCode D2D1WindowResources::construct_window(
        MainWindows& window) noexcept {
        if (window.impl_) {
            return ErrorCode::ALREADY_CONSTRUCTED;
        }

        Microsoft::WRL::ComPtr<ID2D1Factory> lease;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!factory_) {
                const auto result =
                    D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED,
                                      IID_PPV_ARGS(lease.GetAddressOf()));
                if (FAILED(result)) {
                    return result == E_OUTOFMEMORY
                               ? ErrorCode::OUT_OF_MEMORY
                               : ErrorCode::WINDOW_OPERATION_FAILED;
                }
                factory_ = lease.Detach();
            }
            lease = factory_;
        }
        // Never hold the cache mutex while starting or waiting for a UI thread.
        return MainWindows::Impl::construct(window, lease.Get());
    }

    void D2D1WindowResources::reset() noexcept {
        Microsoft::WRL::ComPtr<ID2D1Factory> previous;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            previous.Attach(factory_);
            factory_ = nullptr;
        }
    }
}  // namespace view_ferry
