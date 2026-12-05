#pragma once

// Database access for the notifications module. Only this layer touches
// `notifications`. Every read and write is scoped to one reader's user_id, so
// a reader can never see or change someone else's alerts.

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "NotificationTypes.h"

namespace swapcycle::notifications {

class NotificationRepository {
public:
    virtual ~NotificationRepository() = default;

    // False when the alert was a duplicate that the unique indexes refused.
    virtual drogon::Task<bool> create(NewNotification notification) = 0;
    // Newest first. Returns (items, total).
    virtual drogon::Task<std::pair<std::vector<Notification>, std::int64_t>> list(std::string userId, bool unreadOnly,
                                                                                  int page, int pageSize) = 0;
    virtual drogon::Task<std::int64_t> unreadCount(std::string userId) = 0;
    // False when the alert does not exist or belongs to someone else.
    virtual drogon::Task<bool> markRead(std::string userId, std::string notificationId) = 0;
    // Returns how many alerts changed.
    virtual drogon::Task<std::int64_t> markAllRead(std::string userId) = 0;
};

class PostgresNotificationRepository final : public NotificationRepository {
public:
    explicit PostgresNotificationRepository(drogon::orm::DbClientPtr db);

    drogon::Task<bool> create(NewNotification notification) override;
    drogon::Task<std::pair<std::vector<Notification>, std::int64_t>> list(std::string userId, bool unreadOnly,
                                                                          int page, int pageSize) override;
    drogon::Task<std::int64_t> unreadCount(std::string userId) override;
    drogon::Task<bool> markRead(std::string userId, std::string notificationId) override;
    drogon::Task<std::int64_t> markAllRead(std::string userId) override;

private:
    drogon::orm::DbClientPtr db_;
};

}  // namespace swapcycle::notifications
