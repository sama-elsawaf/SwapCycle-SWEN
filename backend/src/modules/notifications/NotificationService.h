#pragma once

// Business rules for notifications.
//
// Readers use list / unreadCount / markRead / markAllRead, always as
// themselves. Other modules create alerts through the "alerts" methods below
// and never write to the table directly.
//
//   messageReceived    the messaging module, after a chat message
//   proposalChanged    the exchange module, through ExchangeNotificationBridge
//   wantedBookListed   for the wish list / catalog owner to call (not wired yet)
//   newMatch           for the matching job to call (not wired yet)

#include <drogon/utils/coroutine.h>

#include <cstdint>
#include <memory>
#include <string>

#include "NotificationRepository.h"
#include "NotificationTypes.h"

namespace swapcycle::notifications {

class NotificationService {
public:
    explicit NotificationService(std::shared_ptr<NotificationRepository> repository);

    drogon::Task<NotificationPage> list(std::string userId, bool unreadOnly, int page, int pageSize);
    drogon::Task<std::int64_t> unreadCount(std::string userId);
    // NOT_FOUND when the alert does not exist or is not the reader's.
    drogon::Task<void> markRead(std::string userId, std::string notificationId);
    drogon::Task<std::int64_t> markAllRead(std::string userId);

    // At most one unread "new message" alert per exchange, so a busy chat
    // does not fill the list.
    drogon::Task<void> messageReceived(std::string recipientId, std::string exchangeId, std::string senderName);
    // `type` is one of notifications::type::kProposal*. `message` is plain text.
    drogon::Task<void> proposalChanged(std::string recipientId, std::string exchangeId, std::string type,
                                       std::string message);
    drogon::Task<void> wantedBookListed(std::string recipientId, std::string copyId);
    drogon::Task<void> newMatch(std::string recipientId);

private:
    std::shared_ptr<NotificationRepository> repository_;
};

}  // namespace swapcycle::notifications
