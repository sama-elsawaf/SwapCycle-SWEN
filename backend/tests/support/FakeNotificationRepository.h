#pragma once

// In-memory notifications, shared by the notification and messaging tests.

#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "modules/notifications/NotificationRepository.h"
#include "support/ChatTestSupport.h"

namespace swapcycle::testing {

class FakeNotificationRepository : public notifications::NotificationRepository {
public:
    struct Row {
        std::string userId;
        notifications::Notification notification;
    };

    std::vector<Row> rows;           // Oldest first.
    std::set<std::string> failFor;   // Readers whose create() throws, like a database error.
    int nextId = 1;

    drogon::Task<bool> create(notifications::NewNotification notification) override {
        if (failFor.count(notification.userId)) throw std::runtime_error("database down");
        notifications::Notification stored;
        stored.id = chat_support::fakeId(1000 + nextId++);
        stored.type = notification.type;
        stored.message = notification.message;
        stored.exchangeId = notification.exchangeId;
        stored.copyId = notification.copyId;
        stored.createdAt = "2026-12-05T10:00:00Z";
        rows.push_back({notification.userId, stored});
        co_return true;
    }

    drogon::Task<std::pair<std::vector<notifications::Notification>, std::int64_t>> list(
        std::string userId, bool unreadOnly, int page, int pageSize) override {
        std::vector<notifications::Notification> mine;
        for (auto it = rows.rbegin(); it != rows.rend(); ++it) {  // Newest first.
            if (it->userId == userId && (!unreadOnly || !it->notification.read)) mine.push_back(it->notification);
        }
        const std::int64_t total = static_cast<std::int64_t>(mine.size());
        std::vector<notifications::Notification> items;
        for (std::size_t i = static_cast<std::size_t>((page - 1) * pageSize);
             i < mine.size() && items.size() < static_cast<std::size_t>(pageSize); ++i) {
            items.push_back(mine[i]);
        }
        co_return std::make_pair(items, total);
    }

    drogon::Task<std::int64_t> unreadCount(std::string userId) override {
        std::int64_t count = 0;
        for (const auto& row : rows) {
            if (row.userId == userId && !row.notification.read) ++count;
        }
        co_return count;
    }

    drogon::Task<bool> markRead(std::string userId, std::string notificationId) override {
        for (auto& row : rows) {
            if (row.userId == userId && row.notification.id == notificationId) {
                row.notification.read = true;
                co_return true;
            }
        }
        co_return false;  // Missing, or somebody else's.
    }

    drogon::Task<std::int64_t> markAllRead(std::string userId) override {
        std::int64_t changed = 0;
        for (auto& row : rows) {
            if (row.userId == userId && !row.notification.read) {
                row.notification.read = true;
                ++changed;
            }
        }
        co_return changed;
    }
};

}  // namespace swapcycle::testing
