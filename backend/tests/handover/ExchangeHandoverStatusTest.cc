#include <drogon/utils/coroutine.h>
#include <gtest/gtest.h>

#include <memory>

#include "modules/handover/ExchangeHandoverStatus.h"
#include "support/FakeHandoverRepository.h"

namespace {

using swapcycle::handover::ExchangeHandoverStatus;
using swapcycle::handover::TransferService;
using swapcycle::testing::FakeHandoverRepository;

constexpr const char* kExchange = "11111111-1111-4111-8111-111111111111";
constexpr const char* kAlice = "aaaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa";
constexpr const char* kBob = "bbbbbbbb-bbbb-4bbb-8bbb-bbbbbbbbbbbb";
constexpr const char* kCopyA = "c1c1c1c1-c1c1-4c1c-8c1c-c1c1c1c1c1c1";
constexpr const char* kCopyB = "c2c2c2c2-c2c2-4c2c-8c2c-c2c2c2c2c2c2";

swapcycle::exchange::Exchange activeExchange() {
    swapcycle::exchange::Exchange exchange;
    exchange.id = kExchange;
    exchange.status = "ACTIVE";
    exchange.participants = {{kAlice, 0, kCopyA, "ACCEPTED"}, {kBob, 1, kCopyB, "ACCEPTED"}};
    return exchange;
}

TEST(ExchangeHandoverStatus, OpensOneTransferPerBookAndOnlyOnce) {
    auto repository = std::make_shared<FakeHandoverRepository>();
    auto transfers = std::make_shared<TransferService>(repository);
    ExchangeHandoverStatus status(repository, transfers);

    const auto done = drogon::sync_wait(status.syncHandover(activeExchange()));
    EXPECT_TRUE(done.empty());
    drogon::sync_wait(status.syncHandover(activeExchange()));  // Repeating changes nothing.
    EXPECT_EQ(drogon::sync_wait(repository->listTransfers(kExchange)).size(), 2u);
    EXPECT_FALSE(drogon::sync_wait(status.hasTransfers(kExchange)));
}

}  // namespace
