#include <drogon/utils/coroutine.h>
#include <gtest/gtest.h>

#include <memory>

#include "common/ApiError.h"
#include "jobs/OverdueHandoverJob.h"
#include "modules/accounts/AccountSecurity.h"
#include "modules/handover/TransferService.h"
#include "support/FakeHandoverRepository.h"

namespace {

using swapcycle::common::ApiError;
using swapcycle::common::ErrorCode;
using swapcycle::handover::HandoverState;
using swapcycle::handover::TransferService;
using swapcycle::handover::TransferStatus;
using swapcycle::testing::FakeHandoverRepository;

constexpr const char* kExchange = "11111111-1111-4111-8111-111111111111";
constexpr const char* kAlice = "aaaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa";
constexpr const char* kBob = "bbbbbbbb-bbbb-4bbb-8bbb-bbbbbbbbbbbb";
constexpr const char* kCopy1 = "c1c1c1c1-c1c1-4c1c-8c1c-c1c1c1c1c1c1";
constexpr const char* kCopy2 = "c2c2c2c2-c2c2-4c2c-8c2c-c2c2c2c2c2c2";

template <typename T>
void expectApiError(drogon::Task<T> task, ErrorCode code) {
    try {
        drogon::sync_wait(std::move(task));
        FAIL() << "expected an ApiError";
    } catch (const ApiError& error) {
        EXPECT_EQ(error.code(), code) << error.what();
    }
}

class TransferServiceTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(swapcycle::accounts::security::initialise());
        repo = std::make_shared<FakeHandoverRepository>();
        service = std::make_shared<TransferService>(repo, [this] { return nextCode; });
        // Alice gives Bob one book, Bob gives Alice another.
        drogon::sync_wait(service->openHandover(kExchange, {{kAlice, kBob, kCopy1}, {kBob, kAlice, kCopy2}}));
        aliceGives = repo->transfers.at(0).id;
        bobGives = repo->transfers.at(1).id;
    }

    std::shared_ptr<FakeHandoverRepository> repo;
    std::shared_ptr<TransferService> service;
    std::string nextCode = "123456";
    std::string aliceGives;
    std::string bobGives;
};

TEST_F(TransferServiceTest, OpeningAHandoverChecksItsInput) {
    using swapcycle::handover::NewTransfer;
    const std::string other = "22222222-2222-4222-8222-222222222222";
    expectApiError(service->openHandover("not-a-uuid", {{kAlice, kBob, kCopy1}}), ErrorCode::ValidationFailed);
    expectApiError(service->openHandover(other, {}), ErrorCode::ValidationFailed);
    expectApiError(service->openHandover(other, {{kAlice, kAlice, kCopy1}}), ErrorCode::ValidationFailed);
    expectApiError(service->openHandover(other, {{kAlice, kBob, kCopy1}, {kBob, kAlice, kCopy1}}),
                   ErrorCode::ValidationFailed);
    expectApiError(service->openHandover(other, {{kAlice, kBob, kCopy1}}, 0), ErrorCode::ValidationFailed);
    // The exchange already has its transfers.
    expectApiError(service->openHandover(kExchange, {{kAlice, kBob, kCopy1}}), ErrorCode::Conflict);
}

TEST_F(TransferServiceTest, OnlyParticipantsSeeTheStatus) {
    expectApiError(service->statusFor("carol", kExchange), ErrorCode::NotFound);
    const auto status = drogon::sync_wait(service->statusFor(kAlice, kExchange));
    EXPECT_EQ(status.transfers.size(), 2U);
    EXPECT_EQ(status.state, HandoverState::Pending);
}

TEST_F(TransferServiceTest, OnlyTheGiverMakesTheCodeAndItIsStoredHashed) {
    expectApiError(service->issueCode(kBob, kExchange, aliceGives), ErrorCode::Forbidden);
    expectApiError(service->issueCode("carol", kExchange, aliceGives), ErrorCode::Forbidden);

    const auto issued = drogon::sync_wait(service->issueCode(kAlice, kExchange, aliceGives));
    EXPECT_EQ(issued.code, "123456");
    ASSERT_EQ(repo->codes.size(), 1U);
    EXPECT_NE(repo->codes[0].hash, "123456");
    EXPECT_EQ(repo->codes[0].hash.size(), 64U);
    EXPECT_EQ(repo->codes[0].hash, swapcycle::handover::hashCode(aliceGives, "123456"));
    // The same code on another transfer would hash differently.
    EXPECT_NE(swapcycle::handover::hashCode(aliceGives, "123456"), swapcycle::handover::hashCode(bobGives, "123456"));
}

TEST_F(TransferServiceTest, ATransferFromAnotherExchangeIsNotFound) {
    expectApiError(service->issueCode(kAlice, "22222222-2222-4222-8222-222222222222", aliceGives), ErrorCode::NotFound);
    expectApiError(service->issueCode(kAlice, kExchange, "transfer-nope"), ErrorCode::NotFound);
}

TEST_F(TransferServiceTest, OnlyTheReceiverCanConfirmWithTheRightCode) {
    drogon::sync_wait(service->issueCode(kAlice, kExchange, aliceGives));
    expectApiError(service->confirm(kAlice, kExchange, aliceGives, "123456"), ErrorCode::Forbidden);
    expectApiError(service->confirm(kBob, kExchange, aliceGives, "12ab56"), ErrorCode::ValidationFailed);
    expectApiError(service->confirm(kBob, kExchange, aliceGives, "654321"), ErrorCode::ValidationFailed);

    const auto status = drogon::sync_wait(service->confirm(kBob, kExchange, aliceGives, "123456"));
    EXPECT_EQ(status.state, HandoverState::Partial);  // One of two books has changed hands.
    EXPECT_EQ(status.completed, 1);
    // A used code cannot be used again.
    expectApiError(service->confirm(kBob, kExchange, aliceGives, "123456"), ErrorCode::Conflict);
    expectApiError(service->issueCode(kAlice, kExchange, aliceGives), ErrorCode::Conflict);
}

TEST_F(TransferServiceTest, BothTransfersConfirmedCompletesTheExchange) {
    drogon::sync_wait(service->issueCode(kAlice, kExchange, aliceGives));
    drogon::sync_wait(service->confirm(kBob, kExchange, aliceGives, "123456"));
    nextCode = "999000";
    drogon::sync_wait(service->issueCode(kBob, kExchange, bobGives));
    const auto status = drogon::sync_wait(service->confirm(kAlice, kExchange, bobGives, "999000"));
    EXPECT_EQ(status.state, HandoverState::Complete);
}

TEST_F(TransferServiceTest, WrongGuessesAreLimitedUntilANewCodeIsMade) {
    drogon::sync_wait(service->issueCode(kAlice, kExchange, aliceGives));
    for (int i = 0; i < swapcycle::handover::kMaxCodeAttempts; ++i) {
        expectApiError(service->confirm(kBob, kExchange, aliceGives, "000000"), ErrorCode::ValidationFailed);
    }
    // Even the right code is refused now.
    expectApiError(service->confirm(kBob, kExchange, aliceGives, "123456"), ErrorCode::Conflict);

    nextCode = "777777";
    drogon::sync_wait(service->issueCode(kAlice, kExchange, aliceGives));  // A new code starts fresh.
    EXPECT_NO_THROW(drogon::sync_wait(service->confirm(kBob, kExchange, aliceGives, "777777")));
}

TEST_F(TransferServiceTest, NoCodeOrAnExpiredCodeIsRefused) {
    expectApiError(service->confirm(kBob, kExchange, aliceGives, "123456"), ErrorCode::ValidationFailed);
    drogon::sync_wait(service->issueCode(kAlice, kExchange, aliceGives));
    repo->codes[0].expired = true;
    expectApiError(service->confirm(kBob, kExchange, aliceGives, "123456"), ErrorCode::ValidationFailed);
}

TEST_F(TransferServiceTest, DefaultCodesAreSixDigits) {
    TransferService random(repo);
    const auto issued = drogon::sync_wait(random.issueCode(kAlice, kExchange, aliceGives));
    ASSERT_EQ(issued.code.size(), 6U);
    EXPECT_TRUE(std::all_of(issued.code.begin(), issued.code.end(), [](char c) { return c >= '0' && c <= '9'; }));
}

// A late transfer can still be completed with a code.
TEST_F(TransferServiceTest, OverdueJobFlagsLateTransfersOnceAndTheyCanStillBeCompleted) {
    class CountingOpener : public swapcycle::jobs::DisputeOpener {
    public:
        int opened = 0;
        drogon::Task<void> overdue(swapcycle::handover::OverdueTransfer) override {
            ++opened;
            co_return;
        }
    };
    auto opener = std::make_shared<CountingOpener>();
    swapcycle::jobs::OverdueHandoverJob job(repo, opener);

    EXPECT_EQ(drogon::sync_wait(job.runOnce()), 0);  // Not due yet.
    repo->transfers[0].dueAt = "2026-12-01T12:00:00Z";
    EXPECT_EQ(drogon::sync_wait(job.runOnce()), 1);
    EXPECT_EQ(opener->opened, 1);
    EXPECT_EQ(repo->transfers[0].status, TransferStatus::Overdue);
    EXPECT_EQ(drogon::sync_wait(job.runOnce()), 0);  // Flagged only once.
    EXPECT_EQ(opener->opened, 1);

    drogon::sync_wait(service->issueCode(kAlice, kExchange, aliceGives));
    const auto status = drogon::sync_wait(service->confirm(kBob, kExchange, aliceGives, "123456"));
    EXPECT_EQ(status.completed, 1);
}

}  // namespace
