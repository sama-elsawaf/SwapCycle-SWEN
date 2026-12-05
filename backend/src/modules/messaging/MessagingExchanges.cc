#include "MessagingExchanges.h"

#include <utility>

#include "modules/exchange/ExchangeService.h"

namespace swapcycle::messaging {

ExchangeServiceChatExchanges::ExchangeServiceChatExchanges(std::shared_ptr<exchange::ExchangeService> exchanges)
    : exchanges_(std::move(exchanges)) {}

drogon::Task<bool> ExchangeServiceChatExchanges::isParticipant(std::string exchangeId, std::string userId) {
    const bool takesPart = co_await exchanges_->isParticipant(std::move(exchangeId), std::move(userId));
    co_return takesPart;
}

drogon::Task<ChatExchange> ExchangeServiceChatExchanges::get(std::string userId, std::string exchangeId) {
    const auto view = co_await exchanges_->get(std::move(userId), std::move(exchangeId));
    ChatExchange chat;
    chat.id = view.exchange.id;
    chat.status = view.exchange.status;
    for (const auto& reader : view.readers) chat.readers.push_back(ChatReader{reader.id, reader.displayName});
    co_return chat;
}

}  // namespace swapcycle::messaging
