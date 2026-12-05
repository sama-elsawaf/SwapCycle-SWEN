#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "modules/notifications/NotificationService.h"
#include "modules/notifications/WantedBookAlerts.h"
#include "support/ChatTestSupport.h"
#include "support/FakeNotificationRepository.h"

namespace swapcycle::notifications {
namespace {

using swapcycle::testing::chat_support::fakeId;
using swapcycle::testing::FakeNotificationRepository;
using wishlist_search::OwnedWishItem;
using wishlist_search::WishItemInput;

const std::string kOwner = fakeId(1);
const std::string kSara = fakeId(2);
const std::string kAli = fakeId(3);
const std::string kCopyId = fakeId(60);

catalog::BookCopy copyOf(const std::string& title, const std::string& author = "Frank Herbert") {
    catalog::BookCopy copy;
    copy.id = kCopyId;
    copy.ownerId = kOwner;
    copy.title = title;
    copy.author = author;
    copy.language = "en";
    copy.genre = "SCIENCE_FICTION";
    copy.condition = "GOOD";
    copy.status = "AVAILABLE";
    return copy;
}

WishItemInput titleWish(const std::string& title) {
    WishItemInput wish;
    wish.kind = "TITLE";
    wish.title = title;
    return wish;
}

WishItemInput interestWish(const std::string& genre) {
    WishItemInput wish;
    wish.kind = "INTEREST";
    wish.genre = genre;
    return wish;
}

OwnedWishItem owned(const std::string& userId, WishItemInput details) {
    OwnedWishItem wish;
    wish.userId = userId;
    wish.item.id = fakeId(900);
    wish.item.details = std::move(details);
    return wish;
}

struct Fixture {
    std::shared_ptr<FakeNotificationRepository> repository = std::make_shared<FakeNotificationRepository>();
    std::shared_ptr<NotificationService> service = std::make_shared<NotificationService>(repository);
    std::vector<OwnedWishItem> wishes;
    WantedBookAlerts alerts{[this]() -> drogon::Task<std::vector<OwnedWishItem>> { co_return wishes; }, service};
};

// ---- the match rule ------------------------------------------------------------

TEST(WantedBookAlertsRuleTest, TitleWishMatchesSameTitleIgnoringCaseAndSpaces) {
    EXPECT_TRUE(WantedBookAlerts::wishWants(titleWish("  dune "), copyOf("Dune")));
    EXPECT_FALSE(WantedBookAlerts::wishWants(titleWish("Dune Messiah"), copyOf("Dune")));
}

TEST(WantedBookAlertsRuleTest, TitleWishWithAnAuthorNeedsThatAuthor) {
    auto wish = titleWish("Dune");
    wish.author = "Someone Else";
    EXPECT_FALSE(WantedBookAlerts::wishWants(wish, copyOf("Dune")));
    wish.author = "frank herbert";
    EXPECT_TRUE(WantedBookAlerts::wishWants(wish, copyOf("Dune")));
}

TEST(WantedBookAlertsRuleTest, InterestWishNeedsTheSameGenre) {
    EXPECT_TRUE(WantedBookAlerts::wishWants(interestWish("SCIENCE_FICTION"), copyOf("Dune")));
    EXPECT_FALSE(WantedBookAlerts::wishWants(interestWish("HISTORY"), copyOf("Dune")));
    EXPECT_FALSE(WantedBookAlerts::wishWants(interestWish(""), copyOf("Dune")));
}

TEST(WantedBookAlertsRuleTest, LanguageAndMinimumConditionAreRespected) {
    auto wish = titleWish("Dune");
    wish.language = "ar";
    EXPECT_FALSE(WantedBookAlerts::wishWants(wish, copyOf("Dune")));
    wish.language = "en";
    EXPECT_TRUE(WantedBookAlerts::wishWants(wish, copyOf("Dune")));

    wish.minCondition = "LIKE_NEW";  // The copy is only GOOD.
    EXPECT_FALSE(WantedBookAlerts::wishWants(wish, copyOf("Dune")));
    wish.minCondition = "FAIR";
    EXPECT_TRUE(WantedBookAlerts::wishWants(wish, copyOf("Dune")));
}

TEST(WantedBookAlertsRuleTest, ABlankTitleOrUnknownKindNeverMatches) {
    EXPECT_FALSE(WantedBookAlerts::wishWants(titleWish("   "), copyOf("Dune")));
    WishItemInput odd;
    odd.kind = "SOMETHING";
    EXPECT_FALSE(WantedBookAlerts::wishWants(odd, copyOf("Dune")));
}

// ---- who gets alerted ----------------------------------------------------------

TEST(WantedBookAlertsTest, AlertsOnlyReadersWhoWishedForTheBook) {
    Fixture f;
    f.wishes = {owned(kSara, titleWish("Dune")), owned(kAli, titleWish("Emma"))};
    drogon::sync_wait(f.alerts.listingCreated(copyOf("Dune")));

    ASSERT_EQ(f.repository->rows.size(), static_cast<std::size_t>(1));
    EXPECT_EQ(f.repository->rows[0].userId, kSara);
    EXPECT_EQ(f.repository->rows[0].notification.type, std::string(type::kWantedBookListed));
    ASSERT_TRUE(f.repository->rows[0].notification.copyId.has_value());
    EXPECT_EQ(*f.repository->rows[0].notification.copyId, kCopyId);
}

TEST(WantedBookAlertsTest, NeverAlertsTheOwnerAboutTheirOwnBook) {
    Fixture f;
    f.wishes = {owned(kOwner, titleWish("Dune"))};
    drogon::sync_wait(f.alerts.listingCreated(copyOf("Dune")));
    EXPECT_TRUE(f.repository->rows.empty());
}

TEST(WantedBookAlertsTest, ManyMatchingWishesGiveOneAlert) {
    Fixture f;
    f.wishes = {owned(kSara, titleWish("Dune")), owned(kSara, interestWish("SCIENCE_FICTION"))};
    drogon::sync_wait(f.alerts.listingCreated(copyOf("Dune")));
    EXPECT_EQ(f.repository->rows.size(), static_cast<std::size_t>(1));
}

TEST(WantedBookAlertsTest, OneFailingAlertDoesNotStopTheOthers) {
    Fixture f;
    f.repository->failFor.insert(kSara);
    f.wishes = {owned(kSara, titleWish("Dune")), owned(kAli, titleWish("Dune"))};
    EXPECT_NO_THROW(drogon::sync_wait(f.alerts.listingCreated(copyOf("Dune"))));
    ASSERT_EQ(f.repository->rows.size(), static_cast<std::size_t>(1));
    EXPECT_EQ(f.repository->rows[0].userId, kAli);
}

}  // namespace
}  // namespace swapcycle::notifications
