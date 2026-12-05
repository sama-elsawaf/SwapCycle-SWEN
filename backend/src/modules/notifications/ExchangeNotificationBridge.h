#pragma once

// Turns exchange changes into notifications. Implements the ExchangeNotifier
// hook that the exchange module calls (see exchange/ExchangeHooks.h), so
// main.cc uses this instead of PlaceholderExchangeNotifier.

#include <drogon/utils/coroutine.h>

#include <memory>
#include <string>

#include "NotificationService.h"
#include "modules/exchange/ExchangeHooks.h"

namespace swapcycle::notifications {

class ExchangeNotificationBridge final : public exchange::ExchangeNotifier {
public:
    explicit ExchangeNotificationBridge(std::shared_ptr<NotificationService> service);

    // Alerts every participant except the one who acted. `type` is one of
    // exchange::event; actorId is empty for system actions such as expiry.
    drogon::Task<void> exchangeChanged(exchange::Exchange exchange, std::string type, std::string actorId) override;

private:
    std::shared_ptr<NotificationService> service_;
};

}  // namespace swapcycle::notifications
