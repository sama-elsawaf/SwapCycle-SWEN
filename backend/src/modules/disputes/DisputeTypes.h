#pragma once

// Data types for the disputes module: a reported problem with one book in an
// exchange, its evidence photos, and the timestamped record of every step up
// to a moderator's decision. Tables: migration 016.

#include <json/value.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace swapcycle::disputes {

namespace kind {
inline constexpr std::string_view kNotReceived = "NOT_RECEIVED";  // The receiver never got the book.
inline constexpr std::string_view kCondition = "CONDITION";       // Worse than the agreed condition.
inline constexpr std::string_view kWrongBook = "WRONG_BOOK";      // A different book was handed over.
inline constexpr std::string_view kOther = "OTHER";
inline constexpr std::string_view kOverdue = "OVERDUE";  // Opened by the overdue-handover job only.
}  // namespace kind

namespace state {
inline constexpr std::string_view kOpen = "OPEN";
inline constexpr std::string_view kInReview = "IN_REVIEW";
inline constexpr std::string_view kResolved = "RESOLVED";
inline constexpr std::string_view kDismissed = "DISMISSED";
}  // namespace state

namespace event {
inline constexpr std::string_view kOpened = "OPENED";
inline constexpr std::string_view kStatement = "STATEMENT";
inline constexpr std::string_view kEvidenceAdded = "EVIDENCE_ADDED";
inline constexpr std::string_view kInReview = "IN_REVIEW";
inline constexpr std::string_view kResolved = "RESOLVED";
inline constexpr std::string_view kDismissed = "DISMISSED";
}  // namespace event

inline constexpr std::size_t kMinDescriptionChars = 10;
inline constexpr std::size_t kMaxTextChars = 2000;  // Description, statements and decisions (migration 016).
inline constexpr int kMaxEvidencePerDispute = 5;
inline constexpr std::size_t kMaxEvidenceBytes = 5 * 1024 * 1024;

bool isLive(std::string_view status);  // OPEN or IN_REVIEW.

struct Evidence {
    std::string id;
    std::string disputeId;
    std::string uploadedBy;
    std::string uploaderName;
    std::string contentType;
    std::int64_t byteSize = 0;
    std::string createdAt;
};

struct DisputeEvent {
    std::string type;
    std::optional<std::string> userId;  // Empty for the overdue job.
    std::string userName;
    std::optional<std::string> note;
    std::string createdAt;
};

struct Dispute {
    std::string id;
    std::string exchangeId;
    std::string transferId;
    std::string copyId;
    std::string bookTitle;
    std::optional<std::string> reporterId;  // Empty when the overdue job opened it.
    std::string reporterName;
    std::string kind;
    std::string description;
    std::string status;
    std::optional<std::string> resolution;
    std::optional<std::string> resolvedAt;
    std::string createdAt;
    std::string updatedAt;
    std::vector<Evidence> evidence;
    std::vector<DisputeEvent> events;  // Oldest first.
};

struct NewDispute {
    std::string exchangeId;
    std::string transferId;
    std::string copyId;
    std::string bookTitle;
    std::optional<std::string> reporterId;
    std::string kind;
    std::string description;
};

// ---- what the disputes module needs to know about an exchange ---------------

struct TransferFact {
    std::string id;
    std::string copyId;
    std::string giverId;
    std::string giverName;
    std::string receiverId;
    std::string receiverName;
    std::string bookTitle;
    std::string bookAuthor;
    std::string status;  // PENDING, COMPLETED or OVERDUE.
    std::string dueAt;
    std::optional<std::string> completedAt;
};

// The book as everyone agreed it when the exchange was accepted. Never changed.
struct SnapshotFact {
    std::string copyId;
    std::string title;
    std::string author;
    std::string condition;
    std::string conditionNotes;
    std::vector<std::string> photoIds;
};

struct ExchangeFacts {
    std::string id;
    std::string status;
    std::vector<std::string> participantIds;
    std::vector<std::string> participantNames;  // Same order.
    std::vector<TransferFact> transfers;
    std::vector<SnapshotFact> snapshots;

    bool hasParticipant(const std::string& userId) const;
    const TransferFact* transfer(const std::string& transferId) const;
    const SnapshotFact* snapshot(const std::string& copyId) const;
};

// A dispute with the exchange it belongs to, for its detail page.
struct DisputeDetail {
    Dispute dispute;
    ExchangeFacts exchange;
};

struct DisputePage {
    std::vector<Dispute> items;
    int page = 1;
    int pageSize = 20;
    std::int64_t total = 0;
};

// ---- JSON -------------------------------------------------------------------
// Readers get their own view: user ids are never sent, their own actions are
// marked "mine", and moderators appear as "A moderator". Moderators see names.

struct Viewer {
    std::string userId;
    bool moderator = false;
};

Json::Value toJson(const Dispute& dispute, const Viewer& viewer);
Json::Value toJson(const DisputeDetail& detail, const Viewer& viewer);
Json::Value toJson(const DisputePage& page, const Viewer& viewer);
Json::Value toJson(const Evidence& evidence, const Viewer& viewer);

}  // namespace swapcycle::disputes
