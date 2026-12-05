#include "MessagingRepository.h"

#include <utility>

#define SC_MSG_ISO(column) "to_char(" column " AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')"

namespace swapcycle::messaging {

namespace {

using drogon::orm::Row;

Message toMessage(const Row& row) {
    Message message;
    message.id = row["id"].as<std::int64_t>();
    message.senderId = row["sender_id"].as<std::string>();
    message.senderName = row["sender_name"].as<std::string>();
    message.body = row["body"].as<std::string>();
    message.createdAt = row["created_at"].as<std::string>();
    return message;
}

}  // namespace

PostgresMessagingRepository::PostgresMessagingRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

drogon::Task<Message> PostgresMessagingRepository::add(std::string exchangeId, std::string senderId,
                                                      std::string body) {
    const auto rows = co_await db_->execSqlCoro(
        "WITH inserted AS (INSERT INTO messages (exchange_id, sender_id, body) "
        "  VALUES ($1::uuid, $2::uuid, $3) RETURNING id, sender_id, body, created_at) "
        "SELECT i.id AS id, i.sender_id::text AS sender_id, u.display_name AS sender_name, i.body AS body, "
        SC_MSG_ISO("i.created_at") " AS created_at "
        "FROM inserted i JOIN users u ON u.id = i.sender_id",
        exchangeId, senderId, body);
    co_return toMessage(rows[0]);
}

drogon::Task<std::pair<std::vector<Message>, std::int64_t>> PostgresMessagingRepository::list(
    std::string exchangeId, int page, int pageSize) {
    const auto counted = co_await db_->execSqlCoro(
        "SELECT count(*) AS total FROM messages WHERE exchange_id = $1::uuid", exchangeId);
    const auto rows = co_await db_->execSqlCoro(
        "SELECT m.id AS id, m.sender_id::text AS sender_id, u.display_name AS sender_name, m.body AS body, "
        SC_MSG_ISO("m.created_at") " AS created_at "
        "FROM messages m JOIN users u ON u.id = m.sender_id WHERE m.exchange_id = $1::uuid "
        "ORDER BY m.id DESC LIMIT $2::int OFFSET $3::int",
        exchangeId, pageSize, (page - 1) * pageSize);

    std::vector<Message> messages;
    for (const auto& row : rows) messages.push_back(toMessage(row));
    co_return std::make_pair(std::move(messages), counted[0]["total"].as<std::int64_t>());
}

drogon::Task<std::int64_t> PostgresMessagingRepository::countRecent(std::string exchangeId, std::string senderId,
                                                                    int seconds) {
    const auto rows = co_await db_->execSqlCoro(
        "SELECT count(*) AS total FROM messages WHERE exchange_id = $1::uuid AND sender_id = $2::uuid "
        "AND created_at > now() - ($3::int * interval '1 second')",
        exchangeId, senderId, seconds);
    co_return rows[0]["total"].as<std::int64_t>();
}

}  // namespace swapcycle::messaging
