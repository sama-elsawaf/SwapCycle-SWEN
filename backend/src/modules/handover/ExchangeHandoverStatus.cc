#include "ExchangeHandoverStatus.h"

#include <utility>
#include <vector>

#include "common/ApiError.h"

namespace swapcycle::handover {

ExchangeHandoverStatus::ExchangeHandoverStatus(std::shared_ptr<HandoverRepository> repository,
                                               std::shared_ptr<TransferService> transfers)
    : repository_(std::move(repository)), transfers_(std::move(transfers)) {}

drogon::Task<bool> ExchangeHandoverStatus::hasTransfers(std::string exchangeId) {
    for (const auto& transfer : co_await repository_->listTransfers(exchangeId)) {
        if (transfer.status == TransferStatus::Completed) co_return true;
    }
    co_return false;
}

drogon::Task<std::set<std::string>> ExchangeHandoverStatus::syncHandover(exchange::Exchange exchange) {
    auto existing = co_await repository_->listTransfers(exchange.id);
    if (existing.empty() && exchange.status == exchange::status::kActive) {
        // Each reader gives their book to the next one in the ring.
        std::vector<NewTransfer> wanted;
        const auto count = exchange.participants.size();
        for (std::size_t i = 0; i < count; ++i) {
            wanted.push_back(NewTransfer{exchange.participants[i].userId, exchange.participants[(i + 1) % count].userId,
                                         exchange.participants[i].givesCopyId});
        }
        try {
            co_await transfers_->openHandover(exchange.id, std::move(wanted));
        } catch (const common::ApiError& error) {
            if (error.code() != common::ErrorCode::Conflict) throw;  // Another request opened them first.
        }
        existing = co_await repository_->listTransfers(exchange.id);
    }
    std::set<std::string> done;
    for (const auto& transfer : existing) {
        if (transfer.status == TransferStatus::Completed) done.insert(transfer.copyId);
    }
    co_return done;
}

}  // namespace swapcycle::handover
