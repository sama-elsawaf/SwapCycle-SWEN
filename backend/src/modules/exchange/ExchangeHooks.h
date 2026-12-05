#pragma once

// Connection points for modules that other team members are building. Each has
// a stand-in so the exchange module works on its own; replace the stand-in in
// main.cc when the real module exists.

#include <drogon/utils/coroutine.h>
#include <trantor/utils/Logger.h>

#include <set>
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

// Link to the handover module. The real one is handover::ExchangeHandoverStatus.
class HandoverStatus {
public:
    virtual ~HandoverStatus() = default;
    // True once any book of the exchange has been handed over, so it can no longer be withdrawn.
    virtual drogon::Task<bool> hasTransfers(std::string exchangeId) = 0;
    // Makes sure an ACTIVE exchange has its transfers (safe to repeat) and returns
    // the ids of the copies already handed over.
    virtual drogon::Task<std::set<std::string>> syncHandover(Exchange exchange) = 0;
};

class PlaceholderHandoverStatus final : public HandoverStatus {
public:
    drogon::Task<bool> hasTransfers(std::string) override { co_return false; }
    drogon::Task<std::set<std::string>> syncHandover(Exchange) override { co_return std::set<std::string>{}; }
};

}  // namespace swapcycle::exchange
