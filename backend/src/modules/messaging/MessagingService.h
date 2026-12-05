#pragma once

// Business rules for the exchange chat.
//
//  - Only readers who take part in the exchange can read or write its chat.
//  - Sending is allowed while the exchange is open (waiting, active, partly
//    done or disputed). Finished and cancelled exchanges are read-only.
//  - A sender is limited to kMaxMessagesPerWindow messages per minute.
//  - Sending a message alerts the other participants (a failed alert never
//    loses the message).

#include <drogon/utils/coroutine.h>

#include <memory>
#include <string>

#include "MessagingRepository.h"
#include "MessagingTypes.h"
#include "modules/exchange/ExchangeService.h"
#include "modules/notifications/NotificationService.h"

namespace swapcycle::messaging {

inline constexpr int kRateWindowSeconds = 60;
inline constexpr int kMaxMessagesPerWindow = 20;

class MessagingService {
public:
    MessagingService(std::shared_ptr<MessagingRepository> repository,
                     std::shared_ptr<exchange::ExchangeService> exchanges,
                     std::shared_ptr<notifications::NotificationService> notifications);

    // NOT_FOUND unless the reader takes part in the exchange. Newest first.
    drogon::Task<MessagePage> list(std::string userId, std::string exchangeId, int page, int pageSize);
    drogon::Task<Message> send(std::string userId, std::string exchangeId, std::string body);

private:
    std::shared_ptr<MessagingRepository> repository_;
    std::shared_ptr<exchange::ExchangeService> exchanges_;
    std::shared_ptr<notifications::NotificationService> notifications_;
};

}  // namespace swapcycle::messaging
