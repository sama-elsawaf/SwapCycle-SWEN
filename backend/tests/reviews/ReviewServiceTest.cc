#include <drogon/utils/coroutine.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "common/ApiError.h"
#include "modules/accounts/AccountSecurity.h"
#include "modules/accounts/AccountService.h"
#include "modules/handover/TransferService.h"
#include "modules/reviews/ReviewService.h"
#include "support/FakeHandoverRepository.h"
#include "support/FakeRepositories.h"

namespace swapcycle::reviews {
namespace {

using common::ApiError;
using common::ErrorCode;
using handover::Transfer;
using handover::TransferStatus;

template <typename T>
void expectApiError(drogon::Task<T> task, ErrorCode code) {
    try {
        drogon::sync_wait(std::move(task));
        ADD_FAILURE() << "expected an ApiError";
    } catch (const ApiError& error) {
        EXPECT_EQ(error.code(), code) << error.what();
    }
}

class FakeReviewRepository : public ReviewRepository {
public:
    std::vector<Review> reviews;
    std::map<std::string, std::string> names;  // Reader id -> display name.
    std::vector<std::string> transferIds;      // The transfer each stored review was tied to.

    drogon::Task<std::optional<Review>> add(NewReview review) override {
        for (const auto& existing : reviews) {
            if (existing.exchangeId == review.exchangeId && existing.reviewerId == review.reviewerId &&
                existing.revieweeId == review.revieweeId) {
                co_return std::nullopt;
            }
        }
        Review stored;
        stored.id = "review-" + std::to_string(reviews.size() + 1);
        stored.exchangeId = review.exchangeId;
        stored.reviewerId = review.reviewerId;
        stored.reviewerName = names[review.reviewerId];
        stored.revieweeId = review.revieweeId;
        stored.rating = review.rating;
        stored.comment = review.comment;
        stored.createdAt = "2026-12-06T10:00:0" + std::to_string(reviews.size()) + "Z";
        reviews.push_back(stored);
        transferIds.push_back(review.transferId);
        co_return stored;
    }
    drogon::Task<std::vector<Review>> listByReviewer(std::string exchangeId, std::string reviewerId) override {
        std::vector<Review> out;
        for (const auto& review : reviews) {
            if (review.exchangeId == exchangeId && review.reviewerId == reviewerId) out.push_back(review);
        }
        co_return out;
    }
    drogon::Task<std::vector<Review>> listAbout(std::string revieweeId, int page, int pageSize) override {
        std::vector<Review> about;
        for (auto it = reviews.rbegin(); it != reviews.rend(); ++it) {
            if (it->revieweeId == revieweeId) about.push_back(*it);
        }
        const auto begin = std::min(about.size(), static_cast<std::size_t>((page - 1) * pageSize));
        const auto end = std::min(about.size(), begin + static_cast<std::size_t>(pageSize));
        co_return std::vector<Review>(about.begin() + static_cast<long>(begin), about.begin() + static_cast<long>(end));
    }
    drogon::Task<ReviewSummary> summaryAbout(std::string revieweeId) override {
        ReviewSummary summary;
        double sum = 0;
        for (const auto& review : reviews) {
            if (review.revieweeId != revieweeId) continue;
            ++summary.count;
            sum += review.rating;
        }
        if (summary.count > 0) summary.average = sum / static_cast<double>(summary.count);
        co_return summary;
    }
};

constexpr const char* kThreeWay = "11111111-1111-4111-8111-111111111111";
constexpr const char* kDirect = "22222222-2222-4222-8222-222222222222";
constexpr const char* kSaraToAli = "a1000000-0000-4000-8000-000000000001";
constexpr const char* kAliToNoor = "a1000000-0000-4000-8000-000000000002";
constexpr const char* kNoorToSara = "a1000000-0000-4000-8000-000000000003";
constexpr const char* kSaraToAliDirect = "b2000000-0000-4000-8000-000000000001";
constexpr const char* kAliToSaraDirect = "b2000000-0000-4000-8000-000000000002";

class ReviewServiceTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(accounts::security::initialise());
        accounts = std::make_shared<accounts::AccountService>(
            std::make_shared<swapcycle::testing::FakeAccountRepository>(),
            accounts::AccountSettings{"test-secret-that-is-definitely-32-bytes-long"});
        sara = reader("sara@example.com", "Sara");
        ali = reader("ali@example.com", "Ali");
        noor = reader("noor@example.com", "Noor");
        eve = reader("eve@example.com", "Eve");

        handover = std::make_shared<swapcycle::testing::FakeHandoverRepository>();
        // The brief's three-way swap, and a separate direct swap between Sara and Ali.
        transfer(kThreeWay, kSaraToAli, sara, "Sara", ali, "Ali", "The Hound of the Baskervilles");
        transfer(kThreeWay, kAliToNoor, ali, "Ali", noor, "Noor", "In Patagonia");
        transfer(kThreeWay, kNoorToSara, noor, "Noor", sara, "Sara", "Long Walk to Freedom");
        transfer(kDirect, kSaraToAliDirect, sara, "Sara", ali, "Ali", "Dune");
        transfer(kDirect, kAliToSaraDirect, ali, "Ali", sara, "Sara", "Emma");

        repository = std::make_shared<FakeReviewRepository>();
        repository->names = {{sara, "Sara"}, {ali, "Ali"}, {noor, "Noor"}, {eve, "Eve"}};
        service = std::make_shared<ReviewService>(
            repository, std::make_shared<handover::TransferService>(handover), accounts);
    }

    std::string reader(const std::string& email, const std::string& name) {
        return drogon::sync_wait(accounts->registerUser(email, "password123", name)).user.id;
    }
    void transfer(const char* exchangeId, const char* id, const std::string& giver, const char* giverName,
                  const std::string& receiver, const char* receiverName, const char* title) {
        Transfer t;
        t.id = id;
        t.exchangeId = exchangeId;
        t.giverId = giver;
        t.giverName = giverName;
        t.receiverId = receiver;
        t.receiverName = receiverName;
        t.copyId = std::string("copy-") + id;
        t.bookTitle = title;
        t.dueAt = "2026-12-11T12:00:00Z";
        handover->transfers.push_back(t);
    }
    void handedOver(const char* transferId) {
        for (auto& t : handover->transfers) {
            if (t.id == transferId) {
                t.status = TransferStatus::Completed;
                t.completedAt = "2026-12-06T09:00:00Z";
            }
        }
    }
    Review leave(const std::string& user, const char* exchangeId, const char* transferId, int rating,
                 const std::string& comment = "") {
        return drogon::sync_wait(service->leave(user, exchangeId, transferId, rating, comment));
    }

    std::shared_ptr<accounts::AccountService> accounts;
    std::shared_ptr<swapcycle::testing::FakeHandoverRepository> handover;
    std::shared_ptr<FakeReviewRepository> repository;
    std::shared_ptr<ReviewService> service;
    std::string sara, ali, noor, eve;
};

TEST_F(ReviewServiceTest, OnlyParticipantsSeeWhoTheyCanReview) {
    expectApiError(service->forExchange(eve, kThreeWay), ErrorCode::NotFound);
    expectApiError(service->forExchange(sara, "not-a-uuid"), ErrorCode::NotFound);

    const auto mine = drogon::sync_wait(service->forExchange(sara, kThreeWay));
    ASSERT_EQ(mine.targets.size(), 2U);  // Ali (Sara gives to him) and Noor (she gives to Sara); never Ali -> Noor.
    EXPECT_EQ(mine.targets[0].readerName, "Ali");
    EXPECT_EQ(mine.targets[1].readerName, "Noor");
    for (const auto& target : mine.targets) {
        EXPECT_FALSE(target.handedOver);
        EXPECT_FALSE(target.myReview);
    }
}

TEST_F(ReviewServiceTest, ADirectSwapIsOnePersonToReview) {
    handedOver(kAliToSaraDirect);
    const auto mine = drogon::sync_wait(service->forExchange(sara, kDirect));
    ASSERT_EQ(mine.targets.size(), 1U);
    EXPECT_EQ(mine.targets[0].readerName, "Ali");
    EXPECT_EQ(mine.targets[0].bookTitles, (std::vector<std::string>{"Dune", "Emma"}));
    EXPECT_TRUE(mine.targets[0].handedOver);
    EXPECT_EQ(mine.targets[0].transferId, kAliToSaraDirect);  // Tied to the handover that happened.
}

TEST_F(ReviewServiceTest, NoReviewBeforeABookChangesHandsBetweenTheTwo) {
    expectApiError(service->leave(sara, kThreeWay, kSaraToAli, 5, ""), ErrorCode::Conflict);
    // Ali gave Noor a book, but nothing has passed between Sara and Ali yet.
    handedOver(kAliToNoor);
    expectApiError(service->leave(sara, kThreeWay, kSaraToAli, 5, ""), ErrorCode::Conflict);
    EXPECT_TRUE(repository->reviews.empty());
}

TEST_F(ReviewServiceTest, BothReadersOfAHandoverCanReviewEachOther) {
    handedOver(kSaraToAli);
    const auto bySara = leave(sara, kThreeWay, kSaraToAli, 5, "  Lovely copy, on time.  ");
    EXPECT_EQ(bySara.revieweeId, ali);
    EXPECT_EQ(bySara.rating, 5);
    EXPECT_EQ(bySara.comment, "Lovely copy, on time.");
    EXPECT_EQ(bySara.reviewerName, "Sara");
    const auto byAli = leave(ali, kThreeWay, kSaraToAli, 4);
    EXPECT_EQ(byAli.revieweeId, sara);
    EXPECT_EQ(repository->transferIds, (std::vector<std::string>{kSaraToAli, kSaraToAli}));

    // Noor has not handed Sara her book yet.
    expectApiError(service->leave(sara, kThreeWay, kNoorToSara, 3, ""), ErrorCode::Conflict);
}

TEST_F(ReviewServiceTest, OneReviewPerPersonPerExchange) {
    handedOver(kSaraToAliDirect);
    handedOver(kAliToSaraDirect);
    leave(sara, kDirect, kSaraToAliDirect, 5);
    expectApiError(service->leave(sara, kDirect, kSaraToAliDirect, 1, ""), ErrorCode::Conflict);
    // The other book of the same swap is still the same person.
    expectApiError(service->leave(sara, kDirect, kAliToSaraDirect, 1, ""), ErrorCode::Conflict);
    EXPECT_EQ(repository->reviews.size(), 1U);
    EXPECT_EQ(repository->reviews[0].rating, 5);  // The first review is never overwritten.

    const auto mine = drogon::sync_wait(service->forExchange(sara, kDirect));
    ASSERT_TRUE(mine.targets[0].myReview);
    EXPECT_EQ(mine.targets[0].myReview->rating, 5);
    EXPECT_FALSE(toJson(mine.targets[0])["canReview"].asBool());
}

TEST_F(ReviewServiceTest, OnlyTheReadersOfAHandoverCanUseIt) {
    handedOver(kAliToNoor);
    // Sara is in the exchange but neither gave nor received this book.
    expectApiError(service->leave(sara, kThreeWay, kAliToNoor, 5, ""), ErrorCode::Forbidden);
    // Outsiders and transfers from another exchange look like they do not exist.
    expectApiError(service->leave(eve, kThreeWay, kAliToNoor, 5, ""), ErrorCode::NotFound);
    expectApiError(service->leave(sara, kThreeWay, kSaraToAliDirect, 5, ""), ErrorCode::NotFound);
}

TEST_F(ReviewServiceTest, RatingAndCommentAreChecked) {
    handedOver(kSaraToAli);
    expectApiError(service->leave(sara, kThreeWay, kSaraToAli, 0, ""), ErrorCode::ValidationFailed);
    expectApiError(service->leave(sara, kThreeWay, kSaraToAli, 6, ""), ErrorCode::ValidationFailed);
    expectApiError(service->leave(sara, kThreeWay, kSaraToAli, 5, std::string(501, 'x')), ErrorCode::ValidationFailed);
    expectApiError(service->leave(sara, kThreeWay, "not-a-uuid", 5, ""), ErrorCode::ValidationFailed);
    // 500 characters of multi-byte text is fine: the limit counts characters, not bytes.
    std::string accented;
    for (int i = 0; i < 500; ++i) accented += "\xC3\xA9";
    EXPECT_EQ(leave(sara, kThreeWay, kSaraToAli, 5, accented).comment, accented);
}

TEST_F(ReviewServiceTest, AReadersProfileListsReviewsNewestFirstWithTheAverage) {
    const auto none = drogon::sync_wait(service->aboutReader(ali, 1, 20));
    EXPECT_EQ(none.total, 0);
    EXPECT_FALSE(none.averageRating);  // "No reviews yet", not a low score.
    EXPECT_TRUE(toJson(none)["averageRating"].isNull());

    handedOver(kSaraToAli);
    handedOver(kSaraToAliDirect);
    leave(sara, kThreeWay, kSaraToAli, 5, "Great");
    leave(sara, kDirect, kSaraToAliDirect, 4, "Good");

    const auto about = drogon::sync_wait(service->aboutReader(ali, 1, 20));
    EXPECT_EQ(about.total, 2);
    ASSERT_EQ(about.items.size(), 2U);
    EXPECT_EQ(about.items[0].comment, "Good");  // Newest first.
    EXPECT_DOUBLE_EQ(*about.averageRating, 4.5);
    const auto json = toJson(about);
    EXPECT_DOUBLE_EQ(json["averageRating"].asDouble(), 4.5);
    EXPECT_FALSE(json["items"][0].isMember("reviewerId"));  // Names only, no user or exchange ids.
    EXPECT_FALSE(json["items"][0].isMember("exchangeId"));

    const auto secondPage = drogon::sync_wait(service->aboutReader(ali, 2, 1));
    ASSERT_EQ(secondPage.items.size(), 1U);
    EXPECT_EQ(secondPage.items[0].comment, "Great");

    expectApiError(service->aboutReader("not-a-uuid", 1, 20), ErrorCode::NotFound);
    expectApiError(service->aboutReader("99999999-9999-4999-8999-999999999999", 1, 20), ErrorCode::NotFound);
}

TEST_F(ReviewServiceTest, TargetsNeverExposeReaderIds) {
    const auto json = toJson(drogon::sync_wait(service->forExchange(sara, kThreeWay)));
    for (const auto& target : json["targets"]) {
        EXPECT_FALSE(target.isMember("readerId"));
        EXPECT_TRUE(target.isMember("transferId"));
    }
}

}  // namespace
}  // namespace swapcycle::reviews
