#include "ReservationService.h"

#include <string>
#include <utility>

namespace swapcycle::exchange {

namespace {
constexpr int kBatchSize = 100;
}

ReservationService::ReservationService(std::shared_ptr<ExchangeRepository> repository,
                                       std::shared_ptr<ExchangeNotifier> notifier)
    : repository_(std::move(repository)), notifier_(std::move(notifier)) {}

drogon::Task<int> ReservationService::expireOverdue() {
    int expired = 0;
    const auto ids = co_await repository_->findOverdue(kBatchSize);
    for (const auto& id : ids) {
        // close() rechecks under a lock, so a last-second answer is not undone.
        const bool closed = co_await repository_->close(id, std::nullopt, CloseReason::kExpired);
        if (!closed) continue;
        ++expired;
        auto exchange = co_await repository_->find(id);
        if (!exchange) continue;
        try {
            co_await notifier_->exchangeChanged(std::move(*exchange), std::string(event::kExpired), std::string());
        } catch (const std::exception& error) {
            LOG_ERROR << "Expiry notification failed: " << error.what();
        }
    }
    co_return expired;
}

}  // namespace swapcycle::exchange
