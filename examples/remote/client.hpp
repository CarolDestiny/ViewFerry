// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_REMOTE_CLIENT_HPP_
#define VIEW_FERRY_EXAMPLES_REMOTE_CLIENT_HPP_

#include "station.hpp"

namespace remote {
    struct Client {
        Endpoint endpoint;
        std::string identity;
    };

    // One JSON result per request. A lost invocation result is resolved
    // only by its receipt, never by issuing the action a second time.
    int session(const Client& client);
    int command(const Client& client, const std::string& button);
    int observe(const Client& client, bool display, bool interactive,
                unsigned max_pages);
}  // namespace remote

#endif  // VIEW_FERRY_EXAMPLES_REMOTE_CLIENT_HPP_
