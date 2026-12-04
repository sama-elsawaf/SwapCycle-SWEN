#pragma once

// Connection points for modules that other team members are building. Each has
// a stand-in so the exchange module works on its own; replace the stand-in in
// main.cc when the real module exists.

#include <drogon/utils/coroutine.h>
#include <trantor/utils/Logger.h>

#include <string>

#include "ExchangeTypes.h"

namespace swapcycle::exchange {

// TODO(Nujood, notifications): implement this to alert the other readers when a
// proposal is made, accepted, activated, rejected, withdrawn, revised or expired.
class ExchangeNotifier {
public:
    virtual ~ExchangeNotifier() = default;
    // `type` is one of exchange::event. `actorId` is empty for system actions.
    virtual drogon::Task<void> exchangeChanged(Exchange exchange, std::string type, std::string actorId) = 0;
};

class PlaceholderExchangeNotifier final : public ExchangeNotifier {
public:
    drogon::Task<void> exchangeChanged(Exchange exchange, std::string type, std::string) override {
        LOG_DEBUG << "No notifications yet: exchange " << exchange.id << " " << type;
        co_return;
    }
};

// TODO(Lujain, handover): answer true once any book of the exchange has been
// handed over, so the exchange can no longer be withdrawn.
class HandoverStatus {
public:
    virtual ~HandoverStatus() = default;
    virtual drogon::Task<bool> hasTransfers(std::string exchangeId) = 0;
};

class PlaceholderHandoverStatus final : public HandoverStatus {
public:
    drogon::Task<bool> hasTransfers(std::string) override { co_return false; }
};

}  // namespace swapcycle::exchange
