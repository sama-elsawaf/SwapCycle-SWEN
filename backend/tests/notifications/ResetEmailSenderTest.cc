#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <string>

#include "modules/notifications/ResetEmailSender.h"

namespace swapcycle::notifications {
namespace {

accounts::User sara() {
    accounts::User user;
    user.id = "user-1";
    user.email = "sara@example.com";
    user.displayName = "Sara";
    return user;
}

common::EnvLookup envWith(std::map<std::string, std::string> values) {
    return [values](const std::string& name) -> std::optional<std::string> {
        const auto found = values.find(name);
        if (found == values.end() || found->second.empty()) return std::nullopt;
        return found->second;
    };
}

const std::map<std::string, std::string> kFullSettings{
    {"RESET_EMAIL_API_URL", "https://api.mail.example/emails"},
    {"RESET_EMAIL_API_KEY", "secret-key"},
    {"RESET_EMAIL_FROM", "SwapCycle <no-reply@example.com>"}};

// ---- the e-mail ------------------------------------------------------------------

TEST(ResetEmailTest, IsAddressedToTheReaderAndContainsTheResetLink) {
    const auto email = buildResetEmail(sara(), "abc123", "https://swapcycle.example");
    EXPECT_EQ(email.to, "sara@example.com");
    EXPECT_EQ(email.subject, "Reset your SwapCycle password");
    EXPECT_NE(email.text.find("https://swapcycle.example/reset-password?token=abc123"), std::string::npos);
}

TEST(ResetEmailTest, TrailingSlashesOnTheSiteAddressAreIgnored) {
    const auto email = buildResetEmail(sara(), "abc123", "https://swapcycle.example//");
    EXPECT_NE(email.text.find("https://swapcycle.example/reset-password?token=abc123"), std::string::npos);
}

TEST(ResetEmailTest, UnusualTokenCharactersAreEscapedInTheLink) {
    const auto email = buildResetEmail(sara(), "a b&c=d/+", "https://swapcycle.example");
    EXPECT_NE(email.text.find("token=a%20b%26c%3Dd%2F%2B"), std::string::npos);
}

// ---- the address of the e-mail service ------------------------------------------------

TEST(ResetEmailUrlTest, SplitsAnHttpsAddress) {
    std::string origin;
    std::string path;
    ASSERT_TRUE(splitHttpsUrl("https://api.mail.example/v1/emails", origin, path));
    EXPECT_EQ(origin, "https://api.mail.example");
    EXPECT_EQ(path, "/v1/emails");
    ASSERT_TRUE(splitHttpsUrl("https://api.mail.example", origin, path));
    EXPECT_EQ(path, "/");
}

TEST(ResetEmailUrlTest, RefusesAddressesThatAreNotHttps) {
    std::string origin;
    std::string path;
    EXPECT_FALSE(splitHttpsUrl("http://api.mail.example/emails", origin, path));
    EXPECT_FALSE(splitHttpsUrl("api.mail.example/emails", origin, path));
    EXPECT_FALSE(splitHttpsUrl("https://", origin, path));
}

// ---- which sender is used ----------------------------------------------------------

TEST(MakeResetSenderTest, LogsOnlyWhenNothingIsConfigured) {
    const auto sender = makeResetSender("https://swapcycle.example", envWith({}));
    EXPECT_NE(dynamic_cast<accounts::LoggingResetSender*>(sender.get()), nullptr);
}

TEST(MakeResetSenderTest, LogsOnlyWhenAnyOneSettingIsMissing) {
    for (const auto& missing : {"RESET_EMAIL_API_URL", "RESET_EMAIL_API_KEY", "RESET_EMAIL_FROM"}) {
        auto values = kFullSettings;
        values.erase(missing);
        const auto sender = makeResetSender("https://swapcycle.example", envWith(values));
        EXPECT_NE(dynamic_cast<accounts::LoggingResetSender*>(sender.get()), nullptr) << missing;
    }
}

TEST(MakeResetSenderTest, LogsOnlyWhenThereIsNoSiteAddressForTheLink) {
    const auto sender = makeResetSender("", envWith(kFullSettings));
    EXPECT_NE(dynamic_cast<accounts::LoggingResetSender*>(sender.get()), nullptr);
}

TEST(MakeResetSenderTest, RefusesToSendTheKeyOverPlainHttp) {
    auto values = kFullSettings;
    values["RESET_EMAIL_API_URL"] = "http://api.mail.example/emails";
    const auto sender = makeResetSender("https://swapcycle.example", envWith(values));
    EXPECT_NE(dynamic_cast<accounts::LoggingResetSender*>(sender.get()), nullptr);
}

TEST(MakeResetSenderTest, UsesTheEmailSenderWhenEverythingIsSet) {
    const auto sender = makeResetSender("https://swapcycle.example", envWith(kFullSettings));
    EXPECT_NE(dynamic_cast<EmailResetSender*>(sender.get()), nullptr);
}

}  // namespace
}  // namespace swapcycle::notifications
