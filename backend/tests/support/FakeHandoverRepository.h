#pragma once

// In-memory stand-in for the handover repository, so the handover rules can be
// tested without a database.

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "modules/handover/HandoverRepository.h"

namespace swapcycle::testing {

class FakeHandoverRepository : public handover::HandoverRepository {
public:
    struct Code {
        std::string id;
        std::string transferId;
        std::string hash;
        int failed = 0;
        bool expired = false;
        bool used = false;
    };

    std::vector<handover::MeetingPoint> points{{1, 1, "Main Library", "Library front desk", ""},
                                               {2, 2, "Student Union", "Union desk", ""}};
    std::map<std::string, handover::Meeting> meetings;  // By exchange id.
    std::vector<handover::Transfer> transfers;
    std::vector<Code> codes;
    std::string fakeNow = "2026-12-04T12:00:00Z";  // Transfers due before this are overdue.
    int nextId = 1;

    drogon::Task<std::vector<handover::MeetingPoint>> listMeetingPoints() override { co_return points; }

    drogon::Task<std::optional<handover::MeetingPoint>> findMeetingPoint(int id) override {
        for (const auto& point : points) {
            if (point.id == id) co_return point;
        }
        co_return std::nullopt;
    }

    drogon::Task<bool> isParticipant(std::string exchangeId, std::string userId) override {
        co_return std::any_of(transfers.begin(), transfers.end(), [&](const handover::Transfer& t) {
            return t.exchangeId == exchangeId && (t.giverId == userId || t.receiverId == userId);
        });
    }

    drogon::Task<handover::Meeting> getMeeting(std::string exchangeId) override {
        auto meeting = meetings[exchangeId];
        meeting.exchangeId = exchangeId;
        std::set<std::string> people;
        for (const auto& t : transfers) {
            if (t.exchangeId == exchangeId) people.insert({t.giverId, t.receiverId});
        }
        meeting.participantIds.assign(people.begin(), people.end());
        std::sort(meeting.options.begin(), meeting.options.end(),
                  [](const auto& a, const auto& b) { return a.startsAt < b.startsAt; });
        co_return meeting;
    }

    drogon::Task<void> setMeetingPoint(std::string exchangeId, int pointId) override {
        for (const auto& point : points) {
            if (point.id == pointId) meetings[exchangeId].point = point;
        }
        co_return;
    }

    drogon::Task<bool> addTimeOption(std::string exchangeId, std::string userId, std::string startsAt) override {
        auto& options = meetings[exchangeId].options;
        for (const auto& option : options) {
            if (option.startsAt == startsAt) co_return false;
        }
        options.push_back(handover::TimeOption{"option-" + std::to_string(nextId++), startsAt, userId, {}});
        co_return true;
    }

    drogon::Task<bool> addVote(std::string exchangeId, std::string optionId, std::string userId) override {
        for (auto& option : meetings[exchangeId].options) {
            if (option.id != optionId) continue;
            if (std::find(option.voterIds.begin(), option.voterIds.end(), userId) == option.voterIds.end()) {
                option.voterIds.push_back(userId);
            }
            co_return true;
        }
        co_return false;
    }

    drogon::Task<void> confirmMeeting(std::string exchangeId, std::string startsAt) override {
        auto& meeting = meetings[exchangeId];
        if (meeting.point && !meeting.confirmedAt) {
            meeting.scheduledAt = startsAt;
            meeting.confirmedAt = fakeNow;
        }
        co_return;
    }

    drogon::Task<std::vector<handover::Transfer>> createTransfers(std::string exchangeId,
                                                                  std::vector<handover::NewTransfer> list,
                                                                  int) override {
        for (const auto& item : list) {
            handover::Transfer t;
            t.id = "transfer-" + std::to_string(nextId++);
            t.exchangeId = exchangeId;
            t.giverId = item.giverId;
            t.receiverId = item.receiverId;
            t.copyId = item.copyId;
            t.giverName = "Giver";
            t.receiverName = "Receiver";
            t.bookTitle = "A book";
            t.dueAt = "2026-12-11T12:00:00Z";
            transfers.push_back(t);
        }
        co_return co_await listTransfers(exchangeId);
    }

    drogon::Task<std::vector<handover::Transfer>> listTransfers(std::string exchangeId) override {
        std::vector<handover::Transfer> out;
        for (const auto& t : transfers) {
            if (t.exchangeId == exchangeId) out.push_back(t);
        }
        co_return out;
    }

    drogon::Task<std::optional<handover::Transfer>> findTransfer(std::string transferId) override {
        for (const auto& t : transfers) {
            if (t.id == transferId) co_return t;
        }
        co_return std::nullopt;
    }

    drogon::Task<std::string> replaceCode(std::string transferId, std::string codeHash, int) override {
        for (auto& code : codes) {
            if (code.transferId == transferId && !code.used) code.used = true;  // The old live code is replaced.
        }
        codes.push_back(Code{"code-" + std::to_string(nextId++), transferId, codeHash, 0, false, false});
        co_return "2026-12-06T12:00:00Z";
    }

    drogon::Task<std::optional<handover::StoredCode>> findLiveCode(std::string transferId) override {
        for (const auto& code : codes) {
            if (code.transferId == transferId && !code.used) {
                co_return handover::StoredCode{code.id, code.hash, code.failed, code.expired};
            }
        }
        co_return std::nullopt;
    }

    drogon::Task<int> addFailedAttempt(std::string codeId) override {
        for (auto& code : codes) {
            if (code.id == codeId) co_return ++code.failed;
        }
        co_return handover::kMaxCodeAttempts;
    }

    drogon::Task<bool> completeTransfer(std::string transferId, std::string codeId) override {
        for (auto& code : codes) {
            if (code.id != codeId || code.used) continue;
            for (auto& t : transfers) {
                if (t.id != transferId || t.status == handover::TransferStatus::Completed) continue;
                code.used = true;
                t.status = handover::TransferStatus::Completed;
                t.completedAt = fakeNow;
                co_return true;
            }
        }
        co_return false;
    }

    drogon::Task<std::vector<handover::OverdueTransfer>> markOverdue() override {
        std::vector<handover::OverdueTransfer> flagged;
        for (auto& t : transfers) {
            if (t.status == handover::TransferStatus::Pending && t.dueAt < fakeNow) {
                t.status = handover::TransferStatus::Overdue;
                flagged.push_back({t.id, t.exchangeId, t.giverId, t.receiverId});
            }
        }
        co_return flagged;
    }
};

}  // namespace swapcycle::testing
