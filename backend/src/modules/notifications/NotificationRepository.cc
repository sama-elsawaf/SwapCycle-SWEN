#include "NotificationRepository.h"

#include <utility>

#define SC_NOTE_ISO(column) "to_char(" column " AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')"

namespace swapcycle::notifications {

namespace {

using drogon::orm::Row;

std::optional<std::string> optionalText(const Row& row, const char* column) {
    if (row[column].isNull()) return std::nullopt;
    return row[column].as<std::string>();
}

Notification toNotification(const Row& row) {
    Notification notification;
    notification.id = row["id"].as<std::string>();
    notification.type = row["type"].as<std::string>();
    notification.message = row["message"].as<std::string>();
    notification.exchangeId = optionalText(row, "exchange_id");
    notification.copyId = optionalText(row, "copy_id");
    notification.read = row["is_read"].as<bool>();
    notification.createdAt = row["created_at"].as<std::string>();
    return notification;
}

}  // namespace

PostgresNotificationRepository::PostgresNotificationRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

drogon::Task<bool> PostgresNotificationRepository::create(NewNotification notification) {
    // The unique indexes in migration 014 turn repeats into "do nothing".
    const auto result = co_await db_->execSqlCoro(
        "INSERT INTO notifications (user_id, type, message, exchange_id, copy_id) "
        "VALUES ($1::uuid, $2, $3, $4::uuid, $5::uuid) ON CONFLICT DO NOTHING",
        notification.userId, notification.type, notification.message, notification.exchangeId, notification.copyId);
    co_return result.affectedRows() == 1;
}

drogon::Task<std::pair<std::vector<Notification>, std::int64_t>> PostgresNotificationRepository::list(
    std::string userId, bool unreadOnly, int page, int pageSize) {
    const std::string unreadText = unreadOnly ? "true" : "false";
    const std::string where = " FROM notifications WHERE user_id = $1::uuid AND ($2::boolean = false OR read_at IS NULL)";

    const auto counted = co_await db_->execSqlCoro("SELECT count(*) AS total" + where, userId, unreadText);
    const auto rows = co_await db_->execSqlCoro(
        "SELECT id::text AS id, type, message, exchange_id::text AS exchange_id, copy_id::text AS copy_id, "
        "(read_at IS NOT NULL) AS is_read, " SC_NOTE_ISO("created_at") " AS created_at" +
            where + " ORDER BY created_at DESC, id LIMIT $3::int OFFSET $4::int",
        userId, unreadText, pageSize, (page - 1) * pageSize);

    std::vector<Notification> notifications;
    for (const auto& row : rows) notifications.push_back(toNotification(row));
    co_return std::make_pair(std::move(notifications), counted[0]["total"].as<std::int64_t>());
}

drogon::Task<std::int64_t> PostgresNotificationRepository::unreadCount(std::string userId) {
    const auto rows = co_await db_->execSqlCoro(
        "SELECT count(*) AS total FROM notifications WHERE user_id = $1::uuid AND read_at IS NULL", userId);
    co_return rows[0]["total"].as<std::int64_t>();
}

drogon::Task<bool> PostgresNotificationRepository::markRead(std::string userId, std::string notificationId) {
    // COALESCE keeps the first read time, so marking twice is harmless.
    const auto result = co_await db_->execSqlCoro(
        "UPDATE notifications SET read_at = COALESCE(read_at, now()) WHERE id = $1::uuid AND user_id = $2::uuid",
        notificationId, userId);
    co_return result.affectedRows() == 1;
}

drogon::Task<std::int64_t> PostgresNotificationRepository::markAllRead(std::string userId) {
    const auto result = co_await db_->execSqlCoro(
        "UPDATE notifications SET read_at = now() WHERE user_id = $1::uuid AND read_at IS NULL", userId);
    co_return static_cast<std::int64_t>(result.affectedRows());
}

}  // namespace swapcycle::notifications
