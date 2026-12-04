#pragma once

// Database access for the handover module. The only code that touches
// meeting_points, handover_meetings, meeting_time_options, meeting_time_votes,
// handover_transfers and handover_codes (migration 012).

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <optional>
#include <string>
#include <vector>

#include "HandoverTypes.h"

namespace swapcycle::handover {

class HandoverRepository {
public:
    virtual ~HandoverRepository() = default;

    // ---- meeting ----
    virtual drogon::Task<std::vector<MeetingPoint>> listMeetingPoints() = 0;  // Active ones only.
    virtual drogon::Task<std::optional<MeetingPoint>> findMeetingPoint(int id) = 0;
    // Takes part = gives or receives a book in the exchange.
    virtual drogon::Task<bool> isParticipant(std::string exchangeId, std::string userId) = 0;
    virtual drogon::Task<Meeting> getMeeting(std::string exchangeId) = 0;
    virtual drogon::Task<void> setMeetingPoint(std::string exchangeId, int pointId) = 0;
    // False when this exact time was already proposed.
    virtual drogon::Task<bool> addTimeOption(std::string exchangeId, std::string userId, std::string startsAt) = 0;
    // False when the option does not belong to the exchange. Voting twice is harmless.
    virtual drogon::Task<bool> addVote(std::string exchangeId, std::string optionId, std::string userId) = 0;
    // Fixes the meeting at this time. Does nothing unless a meeting point is set and it is not already confirmed.
    virtual drogon::Task<void> confirmMeeting(std::string exchangeId, std::string startsAt) = 0;

    // ---- transfers and codes ----
    virtual drogon::Task<std::vector<Transfer>> createTransfers(std::string exchangeId,
                                                                std::vector<NewTransfer> transfers,
                                                                int dueInDays) = 0;
    virtual drogon::Task<std::vector<Transfer>> listTransfers(std::string exchangeId) = 0;
    virtual drogon::Task<std::optional<Transfer>> findTransfer(std::string transferId) = 0;
    // Stores the hash as the one live code for the transfer (a new code replaces the old one).
    // Returns when it expires.
    virtual drogon::Task<std::string> replaceCode(std::string transferId, std::string codeHash, int validHours) = 0;
    virtual drogon::Task<std::optional<StoredCode>> findLiveCode(std::string transferId) = 0;
    virtual drogon::Task<int> addFailedAttempt(std::string codeId) = 0;  // Returns the new count.
    // Uses the code up and marks the transfer completed, together. False if either was already done.
    virtual drogon::Task<bool> completeTransfer(std::string transferId, std::string codeId) = 0;
    // Flags every pending transfer past its due time. Returns the ones just flagged.
    virtual drogon::Task<std::vector<OverdueTransfer>> markOverdue() = 0;
};

class PostgresHandoverRepository final : public HandoverRepository {
public:
    explicit PostgresHandoverRepository(drogon::orm::DbClientPtr db);

    drogon::Task<std::vector<MeetingPoint>> listMeetingPoints() override;
    drogon::Task<std::optional<MeetingPoint>> findMeetingPoint(int id) override;
    drogon::Task<bool> isParticipant(std::string exchangeId, std::string userId) override;
    drogon::Task<Meeting> getMeeting(std::string exchangeId) override;
    drogon::Task<void> setMeetingPoint(std::string exchangeId, int pointId) override;
    drogon::Task<bool> addTimeOption(std::string exchangeId, std::string userId, std::string startsAt) override;
    drogon::Task<bool> addVote(std::string exchangeId, std::string optionId, std::string userId) override;
    drogon::Task<void> confirmMeeting(std::string exchangeId, std::string startsAt) override;

    drogon::Task<std::vector<Transfer>> createTransfers(std::string exchangeId, std::vector<NewTransfer> transfers,
                                                        int dueInDays) override;
    drogon::Task<std::vector<Transfer>> listTransfers(std::string exchangeId) override;
    drogon::Task<std::optional<Transfer>> findTransfer(std::string transferId) override;
    drogon::Task<std::string> replaceCode(std::string transferId, std::string codeHash, int validHours) override;
    drogon::Task<std::optional<StoredCode>> findLiveCode(std::string transferId) override;
    drogon::Task<int> addFailedAttempt(std::string codeId) override;
    drogon::Task<bool> completeTransfer(std::string transferId, std::string codeId) override;
    drogon::Task<std::vector<OverdueTransfer>> markOverdue() override;

private:
    drogon::orm::DbClientPtr db_;
};

}  // namespace swapcycle::handover
