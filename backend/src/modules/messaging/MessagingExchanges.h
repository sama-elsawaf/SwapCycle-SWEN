#pragma once

// What the chat needs to know about an exchange. The real implementation sits
// on top of ExchangeService (see main.cc), so the chat rules can be tested
// without the exchange module, the same way ParticipantFilter uses
// ExchangeParticipantChecker.

#include <drogon/utils/coroutine.h>

#include <memory>
#include <string>
#include <vector>

namespace swapcycle::exchange {
class ExchangeService;
}

namespace swapcycle::messaging {

struct ChatReader {
    std::string id;
    std::string displayName;
};

struct ChatExchange {
    std::string id;
    std::string status;
    std::vector<ChatReader> readers;
};

class ChatExchanges {
public:
    virtual ~ChatExchanges() = default;

    virtual drogon::Task<bool> isParticipant(std::string exchangeId, std::string userId) = 0;
    // Throws NOT_FOUND unless the reader takes part in the exchange.
    virtual drogon::Task<ChatExchange> get(std::string userId, std::string exchangeId) = 0;
};

class ExchangeServiceChatExchanges final : public ChatExchanges {
public:
    explicit ExchangeServiceChatExchanges(std::shared_ptr<exchange::ExchangeService> exchanges);

    drogon::Task<bool> isParticipant(std::string exchangeId, std::string userId) override;
    drogon::Task<ChatExchange> get(std::string userId, std::string exchangeId) override;

private:
    std::shared_ptr<exchange::ExchangeService> exchanges_;
};

}  // namespace swapcycle::messaging
