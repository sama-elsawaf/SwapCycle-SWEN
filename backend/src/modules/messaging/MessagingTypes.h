#pragma once

// Data types for the messaging module: the chat of one exchange.

#include <json/json.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace swapcycle::messaging {

// Same limit as the CHECK on messages.body (migration 014).
inline constexpr std::size_t kMaxMessageChars = 1000;

struct Message {
    std::int64_t id = 0;
    std::string senderId;
    std::string senderName;
    std::string body;
    std::string createdAt;
};

struct MessagePage {
    std::vector<Message> items;  // Newest first.
    int page = 1;
    int pageSize = 20;
    std::int64_t total = 0;
};

// `viewerId` is the reader asking. It only decides the "mine" flag, so the
// sender's id never has to be sent to the browser.
Json::Value toJson(const Message& message, const std::string& viewerId);
Json::Value toJson(const MessagePage& page, const std::string& viewerId);

}  // namespace swapcycle::messaging
