#include "ExchangeNotificationBridge.h"

#include <trantor/utils/Logger.h>

#include <optional>
#include <string_view>
#include <utility>

namespace swapcycle::notifications {

namespace {

struct Alert {
    std::string_view type;
    const char* message;
};

// Plain-language text for each change. Nothing here names a person or a place.
std::optional<Alert> describe(const std::string& eventType) {
    namespace event = exchange::event;
    if (eventType == event::kProposed) {
        return Alert{type::kProposalReceived, "You have a new exchange proposal waiting for your answer."};
    }
    if (eventType == event::kAccepted) {
        return Alert{type::kProposalAccepted, "A reader accepted your exchange. It is waiting for the others."};
    }
    if (eventType == event::kActivated) {
        return Alert{type::kProposalActivated, "Everyone accepted, so your exchange is now active."};
    }
    if (eventType == event::kRejected) {
        return Alert{type::kProposalRejected,
                     "A reader rejected the exchange, so it was cancelled and your book is available again."};
    }
    if (eventType == event::kWithdrawn) {
        return Alert{type::kProposalWithdrawn,
                     "The exchange was withdrawn, so your book is available again."};
    }
    if (eventType == event::kRevised) {
        return Alert{type::kProposalRevised, "The exchange was replaced by a revised proposal that needs your answer."};
    }
    if (eventType == event::kExpired) {
        return Alert{type::kProposalExpired,
                     "The exchange expired because not everyone accepted in time. Your book is available again."};
    }
    return std::nullopt;
}

}  // namespace

ExchangeNotificationBridge::ExchangeNotificationBridge(std::shared_ptr<NotificationService> service)
    : service_(std::move(service)) {}

drogon::Task<void> ExchangeNotificationBridge::exchangeChanged(exchange::Exchange exchange, std::string type,
                                                               std::string actorId) {
    const auto alert = describe(type);
    if (!alert) co_return;

    for (const auto& participant : exchange.participants) {
        if (!actorId.empty() && participant.userId == actorId) continue;
        try {
            co_await service_->proposalChanged(participant.userId, exchange.id, std::string(alert->type),
                                               alert->message);
        } catch (const std::exception& error) {
            // An alert that fails must never undo the exchange change itself.
            LOG_ERROR << "Exchange alert failed for exchange " << exchange.id << ": " << error.what();
        }
    }
}

}  // namespace swapcycle::notifications
