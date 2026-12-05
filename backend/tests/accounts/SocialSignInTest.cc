#include <gtest/gtest.h>

#include "modules/accounts/AccountSecurity.h"
#include "modules/accounts/AccountService.h"
#include "support/FakeRepositories.h"

namespace swapcycle::accounts {
namespace {

using common::ErrorCode;
using swapcycle::testing::expectApiError;

class SocialSignInTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(security::initialise());
        repository = std::make_shared<swapcycle::testing::FakeAccountRepository>();
        AccountSettings settings{"test-secret-that-is-definitely-32-bytes-long"};
        settings.mockSocialSignIn = true;
        service = std::make_shared<AccountService>(repository, settings);
    }

    std::shared_ptr<swapcycle::testing::FakeAccountRepository> repository;
    std::shared_ptr<AccountService> service;
};

TEST_F(SocialSignInTest, ItIsOffUnlessTheMockModeIsSwitchedOn) {
    AccountService off(repository, AccountSettings{"test-secret-that-is-definitely-32-bytes-long"});
    // Looks like the endpoint does not exist, and nothing is created.
    expectApiError(off.socialSignIn(SocialProvider::Google, "sara@example.com", "Sara"), ErrorCode::NotFound);
    EXPECT_TRUE(repository->users.empty());
}

TEST_F(SocialSignInTest, FirstSignInCreatesAReaderWithNoUsablePassword) {
    const auto session = drogon::sync_wait(service->socialSignIn(SocialProvider::Google, " Sara@Example.com ", " Sara "));
    EXPECT_EQ(session.user.email, "sara@example.com");
    EXPECT_EQ(session.user.displayName, "Sara");
    EXPECT_FALSE(session.token.empty());
    EXPECT_EQ(repository->users.size(), 1U);
    // Nobody knows the password, so e-mail and password cannot log in.
    expectApiError(service->login("sara@example.com", "password123"), ErrorCode::Unauthorized);
}

TEST_F(SocialSignInTest, SigningInAgainGivesTheSameReader) {
    const auto first = drogon::sync_wait(service->socialSignIn(SocialProvider::Apple, "sara@example.com", "Sara"));
    const auto second = drogon::sync_wait(service->socialSignIn(SocialProvider::Apple, "SARA@example.com", "Another Name"));
    EXPECT_EQ(first.user.id, second.user.id);
    EXPECT_EQ(repository->users.size(), 1U);
    EXPECT_EQ(second.user.displayName, "Sara");  // The first name stays.
}

TEST_F(SocialSignInTest, ItNeverTakesOverAnExistingAccount) {
    drogon::sync_wait(service->registerUser("sara@example.com", "password123", "Sara"));
    expectApiError(service->socialSignIn(SocialProvider::Google, "sara@example.com", "Not Sara"), ErrorCode::Conflict);
    EXPECT_EQ(repository->users.size(), 1U);
    EXPECT_TRUE(repository->socialIdentities.empty());
}

TEST_F(SocialSignInTest, AnotherProviderCannotReuseTheSameEmail) {
    drogon::sync_wait(service->socialSignIn(SocialProvider::Google, "sara@example.com", "Sara"));
    expectApiError(service->socialSignIn(SocialProvider::Microsoft, "sara@example.com", "Sara"), ErrorCode::Conflict);
    EXPECT_EQ(repository->users.size(), 1U);
}

TEST_F(SocialSignInTest, ItChecksTheEmailAndName) {
    expectApiError(service->socialSignIn(SocialProvider::Google, "not-an-email", "Sara"), ErrorCode::ValidationFailed);
    expectApiError(service->socialSignIn(SocialProvider::Google, "sara@example.com", "S"), ErrorCode::ValidationFailed);
    EXPECT_TRUE(repository->users.empty());
}

TEST(SocialProviderTest, NamesMapBothWays) {
    EXPECT_EQ(socialProviderFromString("google"), SocialProvider::Google);
    EXPECT_EQ(socialProviderFromString("microsoft"), SocialProvider::Microsoft);
    EXPECT_EQ(socialProviderFromString("apple"), SocialProvider::Apple);
    EXPECT_FALSE(socialProviderFromString("facebook").has_value());
    EXPECT_EQ(toString(SocialProvider::Apple), "APPLE");
}

}  // namespace
}  // namespace swapcycle::accounts
