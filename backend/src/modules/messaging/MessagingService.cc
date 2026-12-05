#include "MessagingService.h"

#include <trantor/utils/Logger.h>

#include <utility>

#include "common/ApiError.h"
#include "common/JsonUtils.h"

namespace swapcycle::messaging {

namespace {

using common::ApiError;
using common::ErrorCode;

// Exchange statuses come from several modules, so they are compared as text.
bool isChatOpen(const std::string& status) {
    return status == "PROPOSED" || status == "ACTIVE" || status == "PARTIALLY_COMPLETED" || status == "DISPUTED";
}

}  // namespace

MessagingService::MessagingService(std::shared_ptr<MessagingRepository> repository,
                                   std::shared_ptr<exchange::ExchangeService> exchanges,
                                   std::shared_ptr<notifications::NotificationService> notifications)
    : repository_(std::move(repository)), exchanges_(std::move(exchanges)), notifications_(std::move(notifications)) {}

drogon::Task<MessagePage> MessagingService::list(std::string userId, std::string exchangeId, int page, int pageSize) {
    // Same answer for "no such exchange" and "not yours".
    const bool takesPart = co_await exchanges_->isParticipant(exchangeId, userId);
    if (!takesPart) throw ApiError(ErrorCode::NotFound, "Exchange not found.");

    auto result = co_await repository_->list(exchangeId, page, pageSize);
    MessagePage out;
    out.items = std::move(result.first);
    out.total = result.second;
    out.page = page;
    out.pageSize = pageSize;
    co_return out;
}

drogon::Task<Message> MessagingService::send(std::string userId, std::string exchangeId, std::string body) {
    // The controller already checked the body; this keeps the service safe on its own.
    const auto length = common::utf8Length(body);
    if (!length || *length < 1 || *length > kMaxMessageChars) {
        throw ApiError(ErrorCode::ValidationFailed, "body must be 1 to 1000 characters.");
    }

    // NOT_FOUND unless the reader takes part; also gives us the other readers.
    const auto view = co_await exchanges_->get(userId, exchangeId);
    if (!isChatOpen(view.exchange.status)) {
        throw ApiError(ErrorCode::Conflict, "This exchange is closed, so the chat is read-only.");
    }

    const auto recent = co_await repository_->countRecent(exchangeId, userId, kRateWindowSeconds);
    if (recent >= kMaxMessagesPerWindow) {
        throw ApiError(ErrorCode::RateLimited, "You are sending messages too quickly. Please wait a moment.");
    }

    auto message = co_await repository_->add(exchangeId, userId, std::move(body));

    for (const auto& reader : view.readers) {
        if (reader.id == userId) continue;
        try {
            co_await notifications_->messageReceived(reader.id, view.exchange.id, message.senderName);
        } catch (const std::exception& error) {
            // The message is saved; a failed alert must not turn that into an error.
            LOG_ERROR << "New-message alert failed: " << error.what();
        }
    }
    co_return message;
}

}  // namespace swapcycle::messaging
