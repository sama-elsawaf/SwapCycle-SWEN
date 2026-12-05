#pragma once

// Data types for the notifications module: alerts shown to one reader.

#include <json/json.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace swapcycle::notifications {

// Must match the CHECK on notifications.type (migration 014).
namespace type {
inline constexpr std::string_view kWantedBookListed = "WANTED_BOOK_LISTED";
inline constexpr std::string_view kNewMatch = "NEW_MATCH";
inline constexpr std::string_view kNewMessage = "NEW_MESSAGE";
inline constexpr std::string_view kProposalReceived = "PROPOSAL_RECEIVED";
inline constexpr std::string_view kProposalAccepted = "PROPOSAL_ACCEPTED";
inline constexpr std::string_view kProposalActivated = "PROPOSAL_ACTIVATED";
inline constexpr std::string_view kProposalRejected = "PROPOSAL_REJECTED";
inline constexpr std::string_view kProposalWithdrawn = "PROPOSAL_WITHDRAWN";
inline constexpr std::string_view kProposalRevised = "PROPOSAL_REVISED";
inline constexpr std::string_view kProposalExpired = "PROPOSAL_EXPIRED";
}  // namespace type

struct NewNotification {
    std::string userId;
    std::string type;
    std::string message;  // Plain text. Never contact details or handover codes.
    std::optional<std::string> exchangeId;
    std::optional<std::string> copyId;
};

struct Notification {
    std::string id;
    std::string type;
    std::string message;
    std::optional<std::string> exchangeId;
    std::optional<std::string> copyId;
    bool read = false;
    std::string createdAt;
};

struct NotificationPage {
    std::vector<Notification> items;  // Newest first.
    int page = 1;
    int pageSize = 20;
    std::int64_t total = 0;
};

Json::Value toJson(const Notification& notification);
Json::Value toJson(const NotificationPage& page);

}  // namespace swapcycle::notifications
