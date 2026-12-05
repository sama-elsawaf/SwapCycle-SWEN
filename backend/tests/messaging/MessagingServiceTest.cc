#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "modules/messaging/MessagingService.h"
#include "modules/notifications/NotificationService.h"
#include "support/FakeNotificationRepository.h"
#include "support/ChatTestSupport.h"

namespace swapcycle::messaging {
namespace {

using common::ErrorCode;
using swapcycle::testing::chat_support::expectApiError;
using swapcycle::testing::chat_support::fakeId;

const std::string kSara = fakeId(1);
const std::string kAli = fakeId(2);
const std::string kOutsider = fakeId(9);
const std::string kExchange = fakeId(50);

class FakeMessagingRepository : public MessagingRepository {
public:
    struct Stored {
        std::string exchangeId;
        Message message;
    };
    std::vector<Stored> stored;  // Oldest first.
    std::map<std::string, std::string> names{{kSara, "Sara"}, {kAli, "Ali"}};
    std::int64_t nextId = 1;

    drogon::Task<Message> add(std::string exchangeId, std::string senderId, std::string body) override {
        Message message;
        message.id = nextId++;
        message.senderId = senderId;
        message.senderName = names[senderId];
        message.body = std::move(body);
        message.createdAt = "2026-12-05T10:00:00Z";
        stored.push_back({exchangeId, message});
        co_return message;
    }

    drogon::Task<std::pair<std::vector<Message>, std::int64_t>> list(std::string exchangeId, int page,
                                                                    int pageSize) override {
        std::vector<Message> mine;
        for (auto it = stored.rbegin(); it != stored.rend(); ++it) {  // Newest first.
            if (it->exchangeId == exchangeId) mine.push_back(it->message);
        }
        const auto total = static_cast<std::int64_t>(mine.size());
        std::vector<Message> items;
        for (std::size_t i = static_cast<std::size_t>((page - 1) * pageSize);
             i < mine.size() && items.size() < static_cast<std::size_t>(pageSize); ++i) {
            items.push_back(mine[i]);
        }
        co_return std::make_pair(items, total);
    }

    drogon::Task<std::int64_t> countRecent(std::string exchangeId, std::string senderId, int) override {
        std::int64_t count = 0;
        for (const auto& entry : stored) {
            if (entry.exchangeId == exchangeId && entry.message.senderId == senderId) ++count;
        }
        co_return count;
    }
};

// One exchange between Sara and Ali. Anyone else is an outsider.
class FakeChatExchanges : public ChatExchanges {
public:
    std::string status = "ACTIVE";
    std::vector<ChatReader> readers{{kSara, "Sara"}, {kAli, "Ali"}};

    drogon::Task<bool> isParticipant(std::string exchangeId, std::string userId) override {
        co_return exchangeId == kExchange && takesPart(userId);
    }

    drogon::Task<ChatExchange> get(std::string userId, std::string exchangeId) override {
        if (exchangeId != kExchange || !takesPart(userId)) {
            throw common::ApiError(common::ErrorCode::NotFound, "Exchange not found.");
        }
        co_return ChatExchange{kExchange, status, readers};
    }

private:
    bool takesPart(const std::string& userId) const {
        for (const auto& reader : readers) {
            if (reader.id == userId) return true;
        }
        return false;
    }
};

struct Chat {
    std::shared_ptr<FakeMessagingRepository> messages = std::make_shared<FakeMessagingRepository>();
    std::shared_ptr<FakeChatExchanges> exchanges = std::make_shared<FakeChatExchanges>();
    std::shared_ptr<swapcycle::testing::FakeNotificationRepository> alerts =
        std::make_shared<swapcycle::testing::FakeNotificationRepository>();
    MessagingService service{messages, exchanges, std::make_shared<notifications::NotificationService>(alerts)};
};

// ---- who can read and write -------------------------------------------------------

TEST(MessagingServiceTest, ParticipantsCanSendAndReadMessages) {
    Chat chat;
    const auto sent = drogon::sync_wait(chat.service.send(kSara, kExchange, "Hello Ali"));
    EXPECT_EQ(sent.body, "Hello Ali");
    EXPECT_EQ(sent.senderName, "Sara");

    const auto page = drogon::sync_wait(chat.service.list(kAli, kExchange, 1, 20));
    EXPECT_EQ(page.total, 1);
    EXPECT_EQ(page.items.size(), static_cast<std::size_t>(1));
    EXPECT_EQ(page.items.at(0).body, "Hello Ali");
}

TEST(MessagingServiceTest, OutsidersCannotReadTheChat) {
    Chat chat;
    drogon::sync_wait(chat.service.send(kSara, kExchange, "Private"));
    expectApiError(chat.service.list(kOutsider, kExchange, 1, 20), ErrorCode::NotFound);
}

TEST(MessagingServiceTest, OutsidersCannotSendAndNothingIsSavedOrAlerted) {
    Chat chat;
    expectApiError(chat.service.send(kOutsider, kExchange, "Let me in"), ErrorCode::NotFound);
    EXPECT_TRUE(chat.messages->stored.empty());
    EXPECT_TRUE(chat.alerts->rows.empty());
}

TEST(MessagingServiceTest, AnUnknownExchangeLooksTheSameAsSomeoneElsesExchange) {
    Chat chat;
    expectApiError(chat.service.list(kSara, fakeId(77), 1, 20), ErrorCode::NotFound);
    expectApiError(chat.service.send(kSara, fakeId(77), "Hi"), ErrorCode::NotFound);
}

// ---- open and closed exchanges ----------------------------------------------------

TEST(MessagingServiceTest, ChatIsOpenWhileTheExchangeIsOpen) {
    for (const char* status : {"PROPOSED", "ACTIVE", "PARTIALLY_COMPLETED", "DISPUTED"}) {
        Chat chat;
        chat.exchanges->status = status;
        const auto sent = drogon::sync_wait(chat.service.send(kSara, kExchange, "Hi"));
        EXPECT_EQ(sent.body, "Hi");
    }
}

TEST(MessagingServiceTest, ClosedExchangesAreReadOnly) {
    for (const char* status : {"COMPLETED", "REJECTED", "EXPIRED", "CANCELLED"}) {
        Chat chat;
        drogon::sync_wait(chat.service.send(kSara, kExchange, "Before it closed"));
        chat.exchanges->status = status;

        expectApiError(chat.service.send(kAli, kExchange, "Too late"), ErrorCode::Conflict);
        EXPECT_EQ(chat.messages->stored.size(), static_cast<std::size_t>(1));

        const auto page = drogon::sync_wait(chat.service.list(kAli, kExchange, 1, 20));
        EXPECT_EQ(page.total, 1);
    }
}

// ---- message rules ----------------------------------------------------------------

TEST(MessagingServiceTest, RejectsEmptyTooLongAndInvalidText) {
    Chat chat;
    expectApiError(chat.service.send(kSara, kExchange, ""), ErrorCode::ValidationFailed);
    expectApiError(chat.service.send(kSara, kExchange, std::string(kMaxMessageChars + 1, 'a')),
                   ErrorCode::ValidationFailed);
    expectApiError(chat.service.send(kSara, kExchange, "\xff\xfe broken"), ErrorCode::ValidationFailed);
    EXPECT_TRUE(chat.messages->stored.empty());

    const auto longest = drogon::sync_wait(chat.service.send(kSara, kExchange, std::string(kMaxMessageChars, 'a')));
    EXPECT_EQ(longest.body.size(), kMaxMessageChars);
}

TEST(MessagingServiceTest, MarkupIsStoredAsPlainTextNotInterpreted) {
    Chat chat;
    const auto sent = drogon::sync_wait(chat.service.send(kSara, kExchange, "<script>alert(1)</script>"));
    EXPECT_EQ(sent.body, "<script>alert(1)</script>");  // The pages show it as text.
}

TEST(MessagingServiceTest, SendingTooFastIsRateLimitedPerSender) {
    Chat chat;
    for (int i = 0; i < kMaxMessagesPerWindow; ++i) {
        drogon::sync_wait(chat.service.send(kSara, kExchange, "spam"));
    }
    expectApiError(chat.service.send(kSara, kExchange, "one more"), ErrorCode::RateLimited);

    // The other reader is not affected.
    const auto reply = drogon::sync_wait(chat.service.send(kAli, kExchange, "I am fine"));
    EXPECT_EQ(reply.senderName, "Ali");
}

TEST(MessagingServiceTest, ListsNewestFirstAndPaginates) {
    Chat chat;
    for (const char* text : {"one", "two", "three"}) drogon::sync_wait(chat.service.send(kSara, kExchange, text));

    const auto first = drogon::sync_wait(chat.service.list(kSara, kExchange, 1, 2));
    EXPECT_EQ(first.total, 3);
    EXPECT_EQ(first.items.size(), static_cast<std::size_t>(2));
    EXPECT_EQ(first.items.at(0).body, "three");
    EXPECT_EQ(first.items.at(1).body, "two");

    const auto second = drogon::sync_wait(chat.service.list(kSara, kExchange, 2, 2));
    EXPECT_EQ(second.items.size(), static_cast<std::size_t>(1));
    EXPECT_EQ(second.items.at(0).body, "one");
}

// ---- alerts -------------------------------------------------------------------------

TEST(MessagingServiceTest, SendingAlertsTheOtherReadersOnly) {
    Chat chat;
    drogon::sync_wait(chat.service.send(kSara, kExchange, "Hello"));

    EXPECT_EQ(chat.alerts->rows.size(), static_cast<std::size_t>(1));
    const auto& alert = chat.alerts->rows.at(0);
    EXPECT_EQ(alert.userId, kAli);
    EXPECT_EQ(alert.notification.type, "NEW_MESSAGE");
    EXPECT_EQ(alert.notification.exchangeId.value_or(""), kExchange);
    // The alert text never carries the message itself.
    EXPECT_TRUE(alert.notification.message.find("Hello") == std::string::npos);
}

TEST(MessagingServiceTest, AFailedAlertDoesNotLoseTheMessage) {
    Chat chat;
    chat.alerts->failFor.insert(kAli);
    const auto sent = drogon::sync_wait(chat.service.send(kSara, kExchange, "Still delivered"));
    EXPECT_EQ(sent.body, "Still delivered");
    EXPECT_EQ(chat.messages->stored.size(), static_cast<std::size_t>(1));
}

}  // namespace
}  // namespace swapcycle::messaging
