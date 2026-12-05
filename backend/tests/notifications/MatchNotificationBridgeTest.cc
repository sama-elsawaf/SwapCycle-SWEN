#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "modules/notifications/MatchNotificationBridge.h"
#include "modules/notifications/NotificationService.h"
#include "support/ChatTestSupport.h"
#include "support/FakeNotificationRepository.h"

namespace swapcycle::notifications {
namespace {

using swapcycle::testing::chat_support::fakeId;
using swapcycle::testing::FakeNotificationRepository;

const std::string kSara = fakeId(1);
const std::string kAli = fakeId(2);

struct Fixture {
    std::shared_ptr<FakeNotificationRepository> repository = std::make_shared<FakeNotificationRepository>();
    std::shared_ptr<NotificationService> service = std::make_shared<NotificationService>(repository);
};

matching::MatchNotice noticeFor(const std::string& userId) {
    matching::MatchNotice notice;
    notice.userId = userId;
    notice.matchId = "match-1";
    notice.size = 2;
    return notice;
}

TEST(MatchNotificationBridgeTest, GivesTheReaderOneNewMatchAlert) {
    Fixture f;
    drogon::sync_wait(MatchNotificationBridge::deliver(f.service, noticeFor(kSara)));

    ASSERT_EQ(f.repository->rows.size(), static_cast<std::size_t>(1));
    EXPECT_EQ(f.repository->rows[0].userId, kSara);
    EXPECT_EQ(f.repository->rows[0].notification.type, std::string(type::kNewMatch));
    EXPECT_FALSE(f.repository->rows[0].notification.read);
}

TEST(MatchNotificationBridgeTest, OtherReadersAreNotAlerted) {
    Fixture f;
    drogon::sync_wait(MatchNotificationBridge::deliver(f.service, noticeFor(kSara)));
    EXPECT_EQ(drogon::sync_wait(f.service->unreadCount(kAli)), 0);
    EXPECT_EQ(drogon::sync_wait(f.service->unreadCount(kSara)), 1);
}

TEST(MatchNotificationBridgeTest, AFailingAlertIsSwallowedSoTheMatchingRunContinues) {
    Fixture f;
    f.repository->failFor.insert(kSara);
    EXPECT_NO_THROW(drogon::sync_wait(MatchNotificationBridge::deliver(f.service, noticeFor(kSara))));
    EXPECT_TRUE(f.repository->rows.empty());
}

}  // namespace
}  // namespace swapcycle::notifications
