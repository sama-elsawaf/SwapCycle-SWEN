#include <gtest/gtest.h>

#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "modules/exchange/ExchangeTypes.h"
#include "modules/notifications/ExchangeNotificationBridge.h"
#include "modules/notifications/NotificationService.h"
#include "support/FakeNotificationRepository.h"
#include "support/ChatTestSupport.h"

namespace swapcycle::notifications {
namespace {

using common::ErrorCode;
using swapcycle::testing::chat_support::expectApiError;
using swapcycle::testing::chat_support::fakeId;
using swapcycle::testing::FakeNotificationRepository;

const std::string kSara = fakeId(1);
const std::string kAli = fakeId(2);
const std::string kNoor = fakeId(3);
const std::string kExchange = fakeId(50);
const std::string kCopy = fakeId(60);

struct Fixture {
    std::shared_ptr<FakeNotificationRepository> repository = std::make_shared<FakeNotificationRepository>();
    std::shared_ptr<NotificationService> service = std::make_shared<NotificationService>(repository);
};

// ---- readers only ever see and change their own notifications -----------------

TEST(NotificationServiceTest, ListShowsOnlyTheReadersOwnNotifications) {
    Fixture f;
    drogon::sync_wait(f.service->newMatch(kSara));
    drogon::sync_wait(f.service->newMatch(kAli));
    drogon::sync_wait(f.service->newMatch(kAli));

    const auto page = drogon::sync_wait(f.service->list(kSara, false, 1, 20));
    EXPECT_EQ(page.total, 1);
    EXPECT_EQ(page.items.size(), static_cast<std::size_t>(1));
}

TEST(NotificationServiceTest, ListCanShowOnlyUnreadAndIsPaginated) {
    Fixture f;
    for (int i = 0; i < 3; ++i) drogon::sync_wait(f.service->newMatch(kSara));
    drogon::sync_wait(f.service->markRead(kSara, f.repository->rows[0].notification.id));

    const auto unread = drogon::sync_wait(f.service->list(kSara, true, 1, 20));
    EXPECT_EQ(unread.total, 2);

    const auto firstPage = drogon::sync_wait(f.service->list(kSara, false, 1, 2));
    EXPECT_EQ(firstPage.items.size(), static_cast<std::size_t>(2));
    EXPECT_EQ(firstPage.total, 3);
    EXPECT_EQ(firstPage.page, 1);
    EXPECT_EQ(firstPage.pageSize, 2);
}

TEST(NotificationServiceTest, ReaderCannotMarkSomeoneElsesNotificationAsRead) {
    Fixture f;
    drogon::sync_wait(f.service->newMatch(kSara));
    const auto saraAlert = f.repository->rows[0].notification.id;

    expectApiError(f.service->markRead(kAli, saraAlert), ErrorCode::NotFound);
    EXPECT_FALSE(f.repository->rows[0].notification.read);

    drogon::sync_wait(f.service->markRead(kSara, saraAlert));
    EXPECT_TRUE(f.repository->rows[0].notification.read);
}

TEST(NotificationServiceTest, MarkingReadTwiceIsFine) {
    Fixture f;
    drogon::sync_wait(f.service->newMatch(kSara));
    const auto id = f.repository->rows[0].notification.id;
    drogon::sync_wait(f.service->markRead(kSara, id));
    drogon::sync_wait(f.service->markRead(kSara, id));
    EXPECT_TRUE(f.repository->rows[0].notification.read);
}

TEST(NotificationServiceTest, UnknownOrMalformedIdsAreNotFound) {
    Fixture f;
    expectApiError(f.service->markRead(kSara, fakeId(999)), ErrorCode::NotFound);
    expectApiError(f.service->markRead(kSara, "not-a-uuid"), ErrorCode::NotFound);
    expectApiError(f.service->markRead(kSara, "' OR 1=1 --"), ErrorCode::NotFound);
}

TEST(NotificationServiceTest, MarkAllReadOnlyChangesTheReadersOwn) {
    Fixture f;
    drogon::sync_wait(f.service->newMatch(kSara));
    drogon::sync_wait(f.service->newMatch(kSara));
    drogon::sync_wait(f.service->newMatch(kAli));

    EXPECT_EQ(drogon::sync_wait(f.service->markAllRead(kSara)), 2);
    EXPECT_EQ(drogon::sync_wait(f.service->unreadCount(kSara)), 0);
    EXPECT_EQ(drogon::sync_wait(f.service->unreadCount(kAli)), 1);
    EXPECT_EQ(drogon::sync_wait(f.service->markAllRead(kSara)), 0);
}

TEST(NotificationServiceTest, UnreadCountIsPerReader) {
    Fixture f;
    drogon::sync_wait(f.service->newMatch(kSara));
    drogon::sync_wait(f.service->newMatch(kAli));
    drogon::sync_wait(f.service->newMatch(kAli));
    EXPECT_EQ(drogon::sync_wait(f.service->unreadCount(kSara)), 1);
    EXPECT_EQ(drogon::sync_wait(f.service->unreadCount(kAli)), 2);
    EXPECT_EQ(drogon::sync_wait(f.service->unreadCount(kNoor)), 0);
}

// ---- the alerts other modules create ------------------------------------------

TEST(NotificationServiceTest, NewMessageAlertPointsAtTheExchange) {
    Fixture f;
    drogon::sync_wait(f.service->messageReceived(kAli, kExchange, "Sara"));
    EXPECT_EQ(f.repository->rows.size(), static_cast<std::size_t>(1));
    const auto& alert = f.repository->rows[0];
    EXPECT_EQ(alert.userId, kAli);
    EXPECT_EQ(alert.notification.type, "NEW_MESSAGE");
    EXPECT_EQ(alert.notification.exchangeId.value_or(""), kExchange);
    EXPECT_FALSE(alert.notification.copyId.has_value());
    EXPECT_TRUE(alert.notification.message.find("Sara") != std::string::npos);
}

TEST(NotificationServiceTest, WantedBookAlertPointsAtTheListing) {
    Fixture f;
    drogon::sync_wait(f.service->wantedBookListed(kSara, kCopy));
    const auto& alert = f.repository->rows.at(0).notification;
    EXPECT_EQ(alert.type, "WANTED_BOOK_LISTED");
    EXPECT_EQ(alert.copyId.value_or(""), kCopy);
    EXPECT_FALSE(alert.exchangeId.has_value());
}

TEST(NotificationServiceTest, NewMatchAlertHasNoLinkedIds) {
    Fixture f;
    drogon::sync_wait(f.service->newMatch(kSara));
    const auto& alert = f.repository->rows.at(0).notification;
    EXPECT_EQ(alert.type, "NEW_MATCH");
    EXPECT_FALSE(alert.exchangeId.has_value());
    EXPECT_FALSE(alert.copyId.has_value());
}

// ---- turning exchange changes into alerts ---------------------------------------

exchange::Exchange threeWayExchange() {
    exchange::Exchange result;
    result.id = kExchange;
    for (const auto& id : {kSara, kAli, kNoor}) {
        exchange::Participant participant;
        participant.userId = id;
        result.participants.push_back(participant);
    }
    return result;
}

std::set<std::string> recipientsOf(const FakeNotificationRepository& repository) {
    std::set<std::string> recipients;
    for (const auto& row : repository.rows) recipients.insert(row.userId);
    return recipients;
}

TEST(ExchangeNotificationBridgeTest, AlertsEveryoneExceptTheReaderWhoActed) {
    Fixture f;
    ExchangeNotificationBridge bridge(f.service);
    drogon::sync_wait(
        bridge.exchangeChanged(threeWayExchange(), std::string(exchange::event::kAccepted), kSara));

    EXPECT_EQ(recipientsOf(*f.repository), (std::set<std::string>{kAli, kNoor}));
    for (const auto& row : f.repository->rows) {
        EXPECT_EQ(row.notification.type, "PROPOSAL_ACCEPTED");
        EXPECT_EQ(row.notification.exchangeId.value_or(""), kExchange);
    }
}

TEST(ExchangeNotificationBridgeTest, SystemActionsAlertEveryone) {
    Fixture f;
    ExchangeNotificationBridge bridge(f.service);
    drogon::sync_wait(bridge.exchangeChanged(threeWayExchange(), std::string(exchange::event::kExpired), ""));

    EXPECT_EQ(recipientsOf(*f.repository), (std::set<std::string>{kSara, kAli, kNoor}));
    EXPECT_EQ(f.repository->rows.at(0).notification.type, "PROPOSAL_EXPIRED");
}

TEST(ExchangeNotificationBridgeTest, EachChangeUsesItsOwnAlertType) {
    const std::vector<std::pair<std::string, std::string>> expected = {
        {std::string(exchange::event::kProposed), "PROPOSAL_RECEIVED"},
        {std::string(exchange::event::kAccepted), "PROPOSAL_ACCEPTED"},
        {std::string(exchange::event::kActivated), "PROPOSAL_ACTIVATED"},
        {std::string(exchange::event::kRejected), "PROPOSAL_REJECTED"},
        {std::string(exchange::event::kWithdrawn), "PROPOSAL_WITHDRAWN"},
        {std::string(exchange::event::kRevised), "PROPOSAL_REVISED"},
        {std::string(exchange::event::kExpired), "PROPOSAL_EXPIRED"},
    };
    for (const auto& [event, alertType] : expected) {
        Fixture f;
        ExchangeNotificationBridge bridge(f.service);
        drogon::sync_wait(bridge.exchangeChanged(threeWayExchange(), event, kSara));
        EXPECT_EQ(f.repository->rows.size(), static_cast<std::size_t>(2));
        EXPECT_EQ(f.repository->rows.at(0).notification.type, alertType);
    }
}

TEST(ExchangeNotificationBridgeTest, UnknownChangesAreIgnored) {
    Fixture f;
    ExchangeNotificationBridge bridge(f.service);
    drogon::sync_wait(bridge.exchangeChanged(threeWayExchange(), "SOMETHING_ELSE", kSara));
    EXPECT_TRUE(f.repository->rows.empty());
}

TEST(ExchangeNotificationBridgeTest, OneFailedAlertDoesNotStopTheOthers) {
    Fixture f;
    f.repository->failFor.insert(kAli);
    ExchangeNotificationBridge bridge(f.service);
    drogon::sync_wait(
        bridge.exchangeChanged(threeWayExchange(), std::string(exchange::event::kRejected), kSara));
    EXPECT_EQ(recipientsOf(*f.repository), (std::set<std::string>{kNoor}));
}

}  // namespace
}  // namespace swapcycle::notifications
