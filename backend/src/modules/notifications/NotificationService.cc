#include "NotificationService.h"

#include <utility>

#include "common/ApiError.h"
#include "common/Uuid.h"

namespace swapcycle::notifications {

NotificationService::NotificationService(std::shared_ptr<NotificationRepository> repository)
    : repository_(std::move(repository)) {}

drogon::Task<NotificationPage> NotificationService::list(std::string userId, bool unreadOnly, int page,
                                                         int pageSize) {
    auto result = co_await repository_->list(userId, unreadOnly, page, pageSize);
    NotificationPage out;
    out.items = std::move(result.first);
    out.total = result.second;
    out.page = page;
    out.pageSize = pageSize;
    co_return out;
}

drogon::Task<std::int64_t> NotificationService::unreadCount(std::string userId) {
    const auto count = co_await repository_->unreadCount(std::move(userId));
    co_return count;
}

drogon::Task<void> NotificationService::markRead(std::string userId, std::string notificationId) {
    // Same answer for "no such alert" and "not yours".
    bool updated = false;
    if (common::isValidUuid(notificationId)) {
        updated = co_await repository_->markRead(userId, notificationId);
    }
    if (!updated) throw common::ApiError(common::ErrorCode::NotFound, "Notification not found.");
}

drogon::Task<std::int64_t> NotificationService::markAllRead(std::string userId) {
    const auto updated = co_await repository_->markAllRead(std::move(userId));
    co_return updated;
}

drogon::Task<void> NotificationService::messageReceived(std::string recipientId, std::string exchangeId,
                                                        std::string senderName) {
    NewNotification alert;
    alert.userId = std::move(recipientId);
    alert.type = std::string(type::kNewMessage);
    alert.message = senderName + " sent you a message about your exchange.";
    alert.exchangeId = std::move(exchangeId);
    co_await repository_->create(std::move(alert));
}

drogon::Task<void> NotificationService::proposalChanged(std::string recipientId, std::string exchangeId,
                                                        std::string alertType, std::string message) {
    NewNotification alert;
    alert.userId = std::move(recipientId);
    alert.type = std::move(alertType);
    alert.message = std::move(message);
    alert.exchangeId = std::move(exchangeId);
    co_await repository_->create(std::move(alert));
}

drogon::Task<void> NotificationService::wantedBookListed(std::string recipientId, std::string copyId) {
    NewNotification alert;
    alert.userId = std::move(recipientId);
    alert.type = std::string(type::kWantedBookListed);
    alert.message = "A book on your wish list was just listed.";
    alert.copyId = std::move(copyId);
    co_await repository_->create(std::move(alert));
}

drogon::Task<void> NotificationService::newMatch(std::string recipientId) {
    NewNotification alert;
    alert.userId = std::move(recipientId);
    alert.type = std::string(type::kNewMatch);
    alert.message = "We found a new swap that could work for you.";
    co_await repository_->create(std::move(alert));
}

}  // namespace swapcycle::notifications
