#pragma once

// Data types for the handover module: where and when readers meet (a campus
// meeting point and a time poll) and the per-book transfers that are confirmed
// with a handover code. Tables: migration 012.

#include <json/value.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace swapcycle::handover {

inline constexpr int kCodeDigits = 6;
inline constexpr int kCodeHoursValid = 48;
inline constexpr int kMaxCodeAttempts = 5;
inline constexpr int kMaxTimeOptions = 10;
inline constexpr int kDefaultDueDays = 7;

// ---- meeting ----------------------------------------------------------------

struct MeetingPoint {
    int id = 0;
    int areaId = 0;
    std::string areaName;
    std::string name;
    std::string description;
};

struct TimeOption {
    std::string id;
    std::string startsAt;  // ISO-8601 UTC.
    std::string proposedBy;
    std::vector<std::string> voterIds;
};

struct Meeting {
    std::string exchangeId;
    std::optional<MeetingPoint> point;
    std::optional<std::string> scheduledAt;  // Set once the meeting is confirmed.
    std::optional<std::string> confirmedAt;
    std::vector<TimeOption> options;
    std::vector<std::string> participantIds;  // Everyone who gives or receives a book in the exchange.
};

// ---- transfers --------------------------------------------------------------

enum class TransferStatus { Pending, Completed, Overdue };

std::string_view toString(TransferStatus status);
std::optional<TransferStatus> transferStatusFromString(std::string_view value);

struct NewTransfer {
    std::string giverId;
    std::string receiverId;
    std::string copyId;
};

struct Transfer {
    std::string id;
    std::string exchangeId;
    std::string giverId;
    std::string receiverId;
    std::string copyId;
    std::string giverName;
    std::string receiverName;
    std::string bookTitle;
    std::string bookAuthor;
    TransferStatus status = TransferStatus::Pending;
    std::string dueAt;
    std::optional<std::string> completedAt;
};

// An exchange is partly complete when some of its transfers are done and some are not.
enum class HandoverState { Pending, Partial, Complete };

std::string_view toString(HandoverState state);

struct HandoverStatus {
    std::string exchangeId;
    HandoverState state = HandoverState::Pending;
    int completed = 0;
    std::vector<Transfer> transfers;
};

HandoverStatus summarise(std::string exchangeId, std::vector<Transfer> transfers);

// What the giver is shown, once. Only a hash of the code is ever stored.
struct IssuedCode {
    std::string code;
    std::string expiresAt;
};

struct StoredCode {
    std::string id;
    std::string hash;
    int failedAttempts = 0;
    bool expired = false;
};

// A transfer the overdue job has just flagged.
struct OverdueTransfer {
    std::string transferId;
    std::string exchangeId;
    std::string giverId;
    std::string receiverId;
};

// ---- JSON -------------------------------------------------------------------
// Responses are written for one reader (viewerId): they see which votes and
// transfers are theirs, and other readers' ids are never sent.

Json::Value toJson(const MeetingPoint& point);
Json::Value toJson(const Meeting& meeting, const std::string& viewerId);
Json::Value toJson(const Transfer& transfer, const std::string& viewerId);
Json::Value toJson(const HandoverStatus& status, const std::string& viewerId);
Json::Value toJson(const IssuedCode& issued);

}  // namespace swapcycle::handover
