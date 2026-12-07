#pragma once

// What the disputes module needs from the exchange and handover modules, behind
// one small interface so the rules can be tested without them.
//
// ExchangeDisputeExchanges is the real one: it reads the exchange, its agreed
// condition snapshots and its handover transfers through ExchangeService and
// TransferService, and sets DISPUTED / settles the exchange through ExchangeService.

#include <drogon/utils/coroutine.h>

#include <memory>
#include <optional>
#include <string>

#include "DisputeTypes.h"
#include "modules/exchange/ExchangeService.h"
#include "modules/handover/TransferService.h"

namespace swapcycle::disputes {

class DisputeExchanges {
public:
    virtual ~DisputeExchanges() = default;
    // Nothing if there is no such exchange.
    virtual drogon::Task<std::optional<ExchangeFacts>> find(std::string exchangeId) = 0;
    // A problem was reported: the exchange becomes DISPUTED (if it was agreed).
    virtual drogon::Task<void> markDisputed(std::string exchangeId) = 0;
    // The last open dispute was closed: settle the exchange from what happened. Returns its status.
    virtual drogon::Task<std::string> settle(std::string exchangeId) = 0;
};

class ExchangeDisputeExchanges final : public DisputeExchanges {
public:
    ExchangeDisputeExchanges(std::shared_ptr<exchange::ExchangeService> exchanges,
                             std::shared_ptr<handover::TransferService> transfers);

    drogon::Task<std::optional<ExchangeFacts>> find(std::string exchangeId) override;
    drogon::Task<void> markDisputed(std::string exchangeId) override;
    drogon::Task<std::string> settle(std::string exchangeId) override;

private:
    std::shared_ptr<exchange::ExchangeService> exchanges_;
    std::shared_ptr<handover::TransferService> transfers_;
};

}  // namespace swapcycle::disputes
