#pragma once

// Database access for the messaging module. Only this layer touches `messages`.

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "MessagingTypes.h"

namespace swapcycle::messaging {

class MessagingRepository {
public:
    virtual ~MessagingRepository() = default;

    // The sender must take part in the exchange: the table's foreign key
    // refuses anyone else, whatever the application code does.
    virtual drogon::Task<Message> add(std::string exchangeId, std::string senderId, std::string body) = 0;
    // Newest first. Returns (items, total).
    virtual drogon::Task<std::pair<std::vector<Message>, std::int64_t>> list(std::string exchangeId, int page,
                                                                            int pageSize) = 0;
    // How many messages this sender posted in this exchange in the last `seconds`.
    virtual drogon::Task<std::int64_t> countRecent(std::string exchangeId, std::string senderId, int seconds) = 0;
};

class PostgresMessagingRepository final : public MessagingRepository {
public:
    explicit PostgresMessagingRepository(drogon::orm::DbClientPtr db);

    drogon::Task<Message> add(std::string exchangeId, std::string senderId, std::string body) override;
    drogon::Task<std::pair<std::vector<Message>, std::int64_t>> list(std::string exchangeId, int page,
                                                                    int pageSize) override;
    drogon::Task<std::int64_t> countRecent(std::string exchangeId, std::string senderId, int seconds) override;

private:
    drogon::orm::DbClientPtr db_;
};

}  // namespace swapcycle::messaging
