#pragma once

// Data types for the exchange module: direct swaps and three-way cycles.

#include <json/json.h>

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "modules/accounts/AccountTypes.h"

namespace swapcycle::exchange {

namespace status {
inline constexpr std::string_view kProposed = "PROPOSED";  // Waiting for responses; copies are held.
inline constexpr std::string_view kActive = "ACTIVE";      // Everyone accepted; waiting for handover.
inline constexpr std::string_view kRejected = "REJECTED";
inline constexpr std::string_view kExpired = "EXPIRED";
inline constexpr std::string_view kCancelled = "CANCELLED";  // Withdrawn or replaced by a revision.
// COMPLETED, PARTIALLY_COMPLETED and DISPUTED are set by the handover and
// dispute modules.
inline constexpr std::string_view kCompleted = "COMPLETED";
inline constexpr std::string_view kPartiallyCompleted = "PARTIALLY_COMPLETED";  // Some books changed hands, not all.
inline constexpr std::string_view kDisputed = "DISPUTED";  // A reported problem is waiting for a moderator.
}  // namespace status

namespace response {
inline constexpr std::string_view kPending = "PENDING";
inline constexpr std::string_view kAccepted = "ACCEPTED";
inline constexpr std::string_view kRejected = "REJECTED";
}  // namespace response

namespace event {
inline constexpr std::string_view kProposed = "PROPOSED";
inline constexpr std::string_view kAccepted = "ACCEPTED";
inline constexpr std::string_view kActivated = "ACTIVATED";
inline constexpr std::string_view kRejected = "REJECTED";
inline constexpr std::string_view kWithdrawn = "WITHDRAWN";
inline constexpr std::string_view kRevised = "REVISED";
inline constexpr std::string_view kExpired = "EXPIRED";
}  // namespace event

struct ExchangeLimits {
    int expiryHours = 48;        // How long a proposal may wait for everyone.
    int maxOpenProposals = 5;    // Per proposer, so one reader cannot hold everyone's books.
    std::size_t minReaders = 2;  // Direct swap.
    std::size_t maxReaders = 3;  // Three-way cycle.
};

// One link of the ring: `userId` gives `copyId` to the next link's reader.
struct RingLink {
    std::string userId;
    std::string copyId;
};

struct NewExchange {
    std::string proposerId;
    std::vector<RingLink> ring;
    std::string explanation;
    int expiryHours = 48;
};

struct Participant {
    std::string userId;
    int position = 0;
    std::string givesCopyId;
    std::string response;
};

// A copy as it was when the exchange was proposed and accepted.
struct BookSnapshot {
    std::string copyId;
    std::string title;
    std::string author;
    std::string edition;
    std::string language;
    std::string genre;
    std::string condition;
    std::string conditionNotes;
    std::vector<std::string> photoIds;
};

struct Event {
    std::string type;
    std::optional<std::string> userId;  // Empty for system actions (expiry).
    std::string at;
};

struct Exchange {
    std::string id;
    std::string proposerId;
    std::string status;
    std::string explanation;
    std::optional<std::string> previousId;
    std::optional<std::string> replacedById;
    std::string expiresAt;
    std::optional<std::string> acceptedAt;
    std::optional<std::string> closedAt;
    std::string createdAt;
    std::vector<Participant> participants;  // Ordered by position.
    std::vector<BookSnapshot> books;
    std::vector<Event> events;  // Oldest first.
};

// An exchange plus the display names of its readers.
struct ExchangeView {
    Exchange exchange;
    std::vector<accounts::OwnerSummary> readers;  // Same order as participants.
    std::set<std::string> transferredCopyIds;     // Copies already handed over.
};

struct ExchangePage {
    std::vector<ExchangeView> items;
    int page = 1;
    int pageSize = 20;
    std::int64_t total = 0;
};

Json::Value toJson(const ExchangeView& view);
Json::Value toJson(const ExchangePage& page);

// Parses { "copyIds": ["uuid", "uuid", ...] }. Throws common::ApiError for a
// wrong shape; the exchange rules are checked by ExchangeService.
std::vector<std::string> parseCopyIds(const Json::Value& body);

}  // namespace swapcycle::exchange
