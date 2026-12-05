#include <drogon/utils/coroutine.h>
#include <gtest/gtest.h>

#include <ctime>
#include <memory>

#include "common/ApiError.h"
#include "modules/handover/HandoverService.h"
#include "support/FakeHandoverRepository.h"

namespace {

using swapcycle::common::ApiError;
using swapcycle::common::ErrorCode;
using swapcycle::handover::HandoverService;
using swapcycle::testing::FakeHandoverRepository;

constexpr const char* kExchange = "11111111-1111-4111-8111-111111111111";

template <typename T>
void expectApiError(drogon::Task<T> task, ErrorCode code) {
    try {
        drogon::sync_wait(std::move(task));
        FAIL() << "expected an ApiError";
    } catch (const ApiError& error) {
        EXPECT_EQ(error.code(), code) << error.what();
    }
}

class HandoverServiceTest : public ::testing::Test {
protected:
    void SetUp() override {
        repo = std::make_shared<FakeHandoverRepository>();
        // Alice gives Bob a book and Bob gives Alice one: a two-reader exchange.
        drogon::sync_wait(repo->createTransfers(kExchange, {{"alice", "bob", "copy-1"}, {"bob", "alice", "copy-2"}}, 7));
        // "Now" is 4 December 2026, 12:00 UTC.
        std::tm now{};
        now.tm_year = 126;
        now.tm_mon = 11;
        now.tm_mday = 4;
        now.tm_hour = 12;
        const auto fixed = timegm(&now);
        service = std::make_shared<HandoverService>(repo, [fixed] { return fixed; });
    }

    std::string firstOptionId() { return repo->meetings[kExchange].options.at(0).id; }

    std::shared_ptr<FakeHandoverRepository> repo;
    std::shared_ptr<HandoverService> service;
};

TEST_F(HandoverServiceTest, OnlyParticipantsCanSeeOrChangeAMeeting) {
    expectApiError(service->meetingFor("carol", kExchange), ErrorCode::NotFound);
    expectApiError(service->chooseMeetingPoint("carol", kExchange, 1), ErrorCode::NotFound);
    expectApiError(service->proposeTime("carol", kExchange, "2026-12-06T10:00:00Z"), ErrorCode::NotFound);
    expectApiError(service->vote("carol", kExchange, "option-1"), ErrorCode::NotFound);
    EXPECT_NO_THROW(drogon::sync_wait(service->meetingFor("alice", kExchange)));
}

TEST_F(HandoverServiceTest, MeetingPointMustBeOneOfTheListedOnes) {
    expectApiError(service->chooseMeetingPoint("alice", kExchange, 99), ErrorCode::ValidationFailed);
    const auto meeting = drogon::sync_wait(service->chooseMeetingPoint("alice", kExchange, 2));
    ASSERT_TRUE(meeting.point.has_value());
    EXPECT_EQ(meeting.point->name, "Union desk");
}

TEST_F(HandoverServiceTest, ProposedTimesAreChecked) {
    expectApiError(service->proposeTime("alice", kExchange, "tomorrow"), ErrorCode::ValidationFailed);
    expectApiError(service->proposeTime("alice", kExchange, "2026-02-30T10:00:00Z"), ErrorCode::ValidationFailed);
    expectApiError(service->proposeTime("alice", kExchange, "2026-12-01T10:00:00Z"), ErrorCode::ValidationFailed);  // Past.
    expectApiError(service->proposeTime("alice", kExchange, "2027-06-01T10:00:00Z"), ErrorCode::ValidationFailed);  // Too far.
    EXPECT_NO_THROW(drogon::sync_wait(service->proposeTime("alice", kExchange, "2026-12-06T10:00:00Z")));
    expectApiError(service->proposeTime("bob", kExchange, "2026-12-06T10:00:00Z"), ErrorCode::Conflict);  // Same time.
}

TEST_F(HandoverServiceTest, AtMostTenTimesCanBeProposed) {
    for (int day = 10; day < 20; ++day) {
        drogon::sync_wait(service->proposeTime("alice", kExchange, "2026-12-" + std::to_string(day) + "T10:00:00Z"));
    }
    expectApiError(service->proposeTime("alice", kExchange, "2026-12-25T10:00:00Z"), ErrorCode::Conflict);
}

TEST_F(HandoverServiceTest, MeetingConfirmsOnlyWhenEveryoneVotedAndAPlaceIsChosen) {
    drogon::sync_wait(service->proposeTime("alice", kExchange, "2026-12-06T10:00:00Z"));
    const auto option = firstOptionId();

    // One vote of two is not enough, and no place is chosen yet.
    EXPECT_FALSE(drogon::sync_wait(service->vote("alice", kExchange, option)).confirmedAt.has_value());
    EXPECT_FALSE(drogon::sync_wait(service->vote("bob", kExchange, option)).confirmedAt.has_value());

    // Choosing the place completes it.
    const auto meeting = drogon::sync_wait(service->chooseMeetingPoint("bob", kExchange, 1));
    ASSERT_TRUE(meeting.confirmedAt.has_value());
    EXPECT_EQ(meeting.scheduledAt, "2026-12-06T10:00:00Z");
}

TEST_F(HandoverServiceTest, TheEarliestTimeEveryoneAgreesOnIsChosen) {
    // Two times are agreed by both readers before any place is chosen.
    drogon::sync_wait(service->proposeTime("alice", kExchange, "2026-12-08T10:00:00Z"));
    drogon::sync_wait(service->proposeTime("alice", kExchange, "2026-12-06T10:00:00Z"));
    const auto& options = repo->meetings[kExchange].options;  // 8th first, 6th second (insertion order).
    const auto eighth = options.at(0).id;
    const auto sixth = options.at(1).id;
    for (const auto* person : {"alice", "bob"}) {
        drogon::sync_wait(service->vote(person, kExchange, eighth));
        drogon::sync_wait(service->vote(person, kExchange, sixth));
    }
    EXPECT_FALSE(drogon::sync_wait(service->meetingFor("alice", kExchange)).confirmedAt.has_value());

    // Choosing the place confirms the meeting at the earlier of the two.
    const auto meeting = drogon::sync_wait(service->chooseMeetingPoint("bob", kExchange, 1));
    EXPECT_EQ(meeting.scheduledAt, "2026-12-06T10:00:00Z");
}

TEST_F(HandoverServiceTest, ConfirmedMeetingCannotBeChanged) {
    drogon::sync_wait(service->chooseMeetingPoint("alice", kExchange, 1));
    drogon::sync_wait(service->proposeTime("alice", kExchange, "2026-12-06T10:00:00Z"));
    const auto option = firstOptionId();
    drogon::sync_wait(service->vote("alice", kExchange, option));
    drogon::sync_wait(service->vote("bob", kExchange, option));

    expectApiError(service->chooseMeetingPoint("alice", kExchange, 2), ErrorCode::Conflict);
    expectApiError(service->proposeTime("alice", kExchange, "2026-12-07T10:00:00Z"), ErrorCode::Conflict);
    expectApiError(service->vote("alice", kExchange, option), ErrorCode::Conflict);
}

TEST_F(HandoverServiceTest, VotingForAnUnknownTimeIsNotFound) {
    expectApiError(service->vote("alice", kExchange, "option-nope"), ErrorCode::NotFound);
}

}  // namespace
