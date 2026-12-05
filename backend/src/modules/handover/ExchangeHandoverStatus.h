#pragma once

// The handover module's answer to the exchange module's HandoverStatus hook.
// It opens the transfers when an exchange becomes ACTIVE and reports which
// books have already been handed over.

#include <memory>
#include <set>
#include <string>

#include "HandoverRepository.h"
#include "TransferService.h"
#include "modules/exchange/ExchangeHooks.h"

namespace swapcycle::handover {

class ExchangeHandoverStatus final : public exchange::HandoverStatus {
public:
    ExchangeHandoverStatus(std::shared_ptr<HandoverRepository> repository, std::shared_ptr<TransferService> transfers);

    drogon::Task<bool> hasTransfers(std::string exchangeId) override;
    drogon::Task<std::set<std::string>> syncHandover(exchange::Exchange exchange) override;

private:
    std::shared_ptr<HandoverRepository> repository_;
    std::shared_ptr<TransferService> transfers_;
};

}  // namespace swapcycle::handover
