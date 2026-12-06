#include <drogon/utils/coroutine.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "common/ApiError.h"
#include "modules/disputes/DisputeService.h"

namespace swapcycle::disputes {
namespace {

using common::ApiError;
using common::ErrorCode;

template <typename T>
void expectApiError(drogon::Task<T> task, ErrorCode code) {
    try {
        drogon::sync_wait(std::move(task));
        ADD_FAILURE() << "expected an ApiError";
    } catch (const ApiError& error) {
        EXPECT_EQ(error.code(), code) << error.what();
    }
}

const std::string kExchange = "11111111-1111-4111-8111-111111111111";
const std::string kSara = "aaaaaaaa-0000-4000-8000-000000000001";
const std::string kAli = "aaaaaaaa-0000-4000-8000-000000000002";
const std::string kNoor = "aaaaaaaa-0000-4000-8000-000000000003";
const std::string kModerator = "aaaaaaaa-0000-4000-8000-0000000000ff";
const std::string kToAli = "22222222-2222-4222-8222-000000000001";   // Sara gives Hound to Ali.
const std::string kToSara = "22222222-2222-4222-8222-000000000002";  // Ali gives Patagonia to Sara.

std::string png(std::size_t size = 64) {
    std::string bytes("\x89PNG\r\n\x1A\n", 8);
    bytes.resize(size, 'x');
    return bytes;
}

class FakeDisputeRepository : public DisputeRepository {
public:
    std::vector<Dispute> disputes;
    std::map<std::string, std::string> names{{kSara, "Sara"}, {kAli, "Ali"}, {kModerator, "Mo"}};
    bool failEvidence = false;

    Dispute* byId(const std::string& id) {
        for (auto& d : disputes) {
            if (d.id == id) return &d;
        }
        return nullptr;
    }
    void addEvent(Dispute& d, std::string_view type, std::optional<std::string> user, std::optional<std::string> note) {
        d.events.push_back(DisputeEvent{std::string(type), user, user ? names[*user] : "", std::move(note), "t"});
    }

    drogon::Task<std::optional<std::string>> create(NewDispute n) override {
        for (const auto& d : disputes) {
            if (d.transferId == n.transferId && isLive(d.status)) co_return std::nullopt;
        }
        Dispute d;
        d.id = "33333333-3333-4333-8333-00000000000" + std::to_string(disputes.size() + 1);
        d.exchangeId = n.exchangeId;
        d.transferId = n.transferId;
        d.copyId = n.copyId;
        d.bookTitle = n.bookTitle;
        d.reporterId = n.reporterId;
        d.reporterName = n.reporterId ? names[*n.reporterId] : "";
        d.kind = n.kind;
        d.description = n.description;
        d.status = std::string(state::kOpen);
        addEvent(d, event::kOpened, n.reporterId, std::nullopt);
        disputes.push_back(d);
        co_return d.id;
    }
    drogon::Task<std::optional<Dispute>> find(std::string id) override {
        auto* d = byId(id);
        if (!d) co_return std::nullopt;
        co_return *d;
    }
    drogon::Task<std::vector<Dispute>> listForExchange(std::string exchangeId) override {
        std::vector<Dispute> out;
        for (const auto& d : disputes) {
            if (d.exchangeId == exchangeId) out.push_back(d);
        }
        co_return out;
    }
    drogon::Task<std::pair<std::vector<Dispute>, std::int64_t>> listByStatus(std::vector<std::string> statuses, int,
                                                                            int) override {
        std::vector<Dispute> out;
        for (const auto& d : disputes) {
            if (std::find(statuses.begin(), statuses.end(), d.status) != statuses.end()) out.push_back(d);
        }
        const auto total = static_cast<std::int64_t>(out.size());
        co_return std::make_pair(std::move(out), total);
    }
    drogon::Task<bool> addStatement(std::string id, std::string user, std::string note) override {
        auto* d = byId(id);
        if (!d || !isLive(d->status)) co_return false;
        addEvent(*d, event::kStatement, user, note);
        co_return true;
    }
    drogon::Task<bool> addEvidence(Evidence e, int max) override {
        if (failEvidence) throw std::runtime_error("database down");
        auto* d = byId(e.disputeId);
        if (!d || !isLive(d->status) || static_cast<int>(d->evidence.size()) >= max) co_return false;
        e.uploaderName = names[e.uploadedBy];
        d->evidence.push_back(e);
        addEvent(*d, event::kEvidenceAdded, e.uploadedBy, std::nullopt);
        co_return true;
    }
    drogon::Task<bool> startReview(std::string id, std::string moderator) override {
        auto* d = byId(id);
        if (!d || d->status != state::kOpen) co_return false;
        d->status = std::string(state::kInReview);
        addEvent(*d, event::kInReview, moderator, std::nullopt);
        co_return true;
    }
    drogon::Task<bool> close(std::string id, std::string moderator, std::string status,
                             std::string resolution) override {
        auto* d = byId(id);
        if (!d || !isLive(d->status)) co_return false;
        d->status = status;
        d->resolution = resolution;
        d->resolvedAt = "t";
        addEvent(*d, status, moderator, resolution);
        co_return true;
    }
    drogon::Task<std::optional<Evidence>> findEvidence(std::string id) override {
        for (const auto& d : disputes) {
            for (const auto& e : d.evidence) {
                if (e.id == id) co_return e;
            }
        }
        co_return std::nullopt;
    }
    drogon::Task<std::int64_t> countOpen(std::string exchangeId) override {
        std::int64_t open = 0;
        for (const auto& d : disputes) {
            if (d.exchangeId == exchangeId && isLive(d.status)) ++open;
        }
        co_return open;
    }
};

class FakeExchanges : public DisputeExchanges {
public:
    ExchangeFacts facts;
    int markedDisputed = 0;
    int settled = 0;

    FakeExchanges() {
        facts.id = kExchange;
        facts.status = "ACTIVE";
        facts.participantIds = {kSara, kAli};
        facts.participantNames = {"Sara", "Ali"};
        facts.transfers = {
            TransferFact{kToAli, "c001", kSara, "Sara", kAli, "Ali", "Hound", "Doyle", "PENDING", "due", std::nullopt},
            TransferFact{kToSara, "c002", kAli, "Ali", kSara, "Sara", "Patagonia", "Chatwin", "PENDING", "due",
                         std::nullopt},
        };
        facts.snapshots = {SnapshotFact{"c001", "Hound", "Doyle", "GOOD", "", {}}};
    }
    void complete(const std::string& transferId) {
        for (auto& t : facts.transfers) {
            if (t.id == transferId) t.status = "COMPLETED";
        }
    }

    drogon::Task<std::optional<ExchangeFacts>> find(std::string exchangeId) override {
        if (exchangeId != facts.id) co_return std::nullopt;
        co_return facts;
    }
    drogon::Task<void> markDisputed(std::string) override {
        ++markedDisputed;
        facts.status = "DISPUTED";
        co_return;
    }
    drogon::Task<std::string> settle(std::string) override {
        ++settled;
        facts.status = "PARTIALLY_COMPLETED";
        co_return facts.status;
    }
};

class FakeFiles : public catalog::PhotoStore {
public:
    std::set<std::string> saved;
    void save(const std::string& id, const std::string&) override { saved.insert(id); }
    void remove(const std::string& id) override { saved.erase(id); }
    std::string pathFor(const std::string& id) const override { return "/uploads/evidence/" + id; }
};

class DisputeServiceTest : public ::testing::Test {
protected:
    std::shared_ptr<FakeDisputeRepository> repository = std::make_shared<FakeDisputeRepository>();
    std::shared_ptr<FakeExchanges> exchanges = std::make_shared<FakeExchanges>();
    std::shared_ptr<FakeFiles> files = std::make_shared<FakeFiles>();
    DisputeService service{repository, exchanges, files};

    DisputeDetail report(const std::string& user, const std::string& transfer, const std::string& problem) {
        return drogon::sync_wait(
            service.report(user, kExchange, transfer, problem, "  The book never arrived at the meeting.  "));
    }
};

TEST_F(DisputeServiceTest, OnlyParticipantsCanReport) {
    expectApiError(service.report(kNoor, kExchange, kToAli, "OTHER", "Something went wrong here."),
                   ErrorCode::NotFound);
    expectApiError(service.report(kSara, "not-a-uuid", kToAli, "OTHER", "Something went wrong here."),
                   ErrorCode::NotFound);
    expectApiError(service.listForExchange(kNoor, kExchange), ErrorCode::NotFound);
    EXPECT_TRUE(repository->disputes.empty());
}

TEST_F(DisputeServiceTest, NotReceivedIsForTheReceiverBeforeTheHandover) {
    expectApiError(service.report(kSara, kExchange, kToAli, "NOT_RECEIVED", "Ali says he never got it."),
                   ErrorCode::Forbidden);
    const auto detail = report(kAli, kToAli, "NOT_RECEIVED");
    EXPECT_EQ(detail.dispute.kind, "NOT_RECEIVED");
    EXPECT_EQ(detail.dispute.description, "The book never arrived at the meeting.");
    EXPECT_EQ(detail.dispute.copyId, "c001");
    EXPECT_EQ(exchanges->markedDisputed, 1);

    exchanges->complete(kToSara);
    expectApiError(service.report(kSara, kExchange, kToSara, "NOT_RECEIVED", "I never got Patagonia."),
                   ErrorCode::Conflict);
}

TEST_F(DisputeServiceTest, ConditionAndWrongBookNeedAConfirmedHandover) {
    expectApiError(service.report(kAli, kExchange, kToAli, "CONDITION", "The cover is torn in half."),
                   ErrorCode::Conflict);
    exchanges->complete(kToAli);
    expectApiError(service.report(kSara, kExchange, kToAli, "WRONG_BOOK", "I gave the right one, honest."),
                   ErrorCode::Forbidden);
    const auto detail = drogon::sync_wait(
        service.report(kAli, kExchange, kToAli, "CONDITION", "The cover is torn and pages are missing."));
    EXPECT_EQ(detail.dispute.status, "OPEN");
    ASSERT_NE(detail.exchange.snapshot("c001"), nullptr);  // The agreed condition is shown with it.
}

TEST_F(DisputeServiceTest, EitherSideCanReportOther) {
    report(kSara, kToAli, "OTHER");
    report(kAli, kToSara, "OTHER");
    EXPECT_EQ(repository->disputes.size(), 2u);
}

TEST_F(DisputeServiceTest, OneOpenReportPerBook) {
    report(kAli, kToAli, "NOT_RECEIVED");
    expectApiError(service.report(kSara, kExchange, kToAli, "OTHER", "Ali did not come to the meeting."),
                   ErrorCode::Conflict);
}

TEST_F(DisputeServiceTest, ValidatesKindDescriptionAndExchangeState) {
    expectApiError(service.report(kAli, kExchange, kToAli, "OVERDUE", "Readers cannot open these."),
                   ErrorCode::ValidationFailed);
    expectApiError(service.report(kAli, kExchange, kToAli, "LOST", "Not a kind we know about."),
                   ErrorCode::ValidationFailed);
    expectApiError(service.report(kAli, kExchange, kToAli, "OTHER", "  short   "), ErrorCode::ValidationFailed);
    expectApiError(service.report(kAli, kExchange, kToAli, "OTHER", std::string(2001, 'a')),
                   ErrorCode::ValidationFailed);
    expectApiError(service.report(kAli, kExchange, "33333333-0000-4000-8000-000000000000", "OTHER",
                                  "A transfer from another exchange."),
                   ErrorCode::NotFound);
    exchanges->facts.status = "PENDING";
    expectApiError(service.report(kAli, kExchange, kToAli, "OTHER", "Not accepted by everyone yet."),
                   ErrorCode::Conflict);
}

TEST_F(DisputeServiceTest, StatementsOnlyOnOpenReportsOfYourExchange) {
    const auto id = report(kAli, kToAli, "NOT_RECEIVED").dispute.id;
    const auto detail = drogon::sync_wait(service.addStatement(kSara, kExchange, id, "I was there at 3pm, he was not."));
    EXPECT_EQ(detail.dispute.events.back().type, "STATEMENT");
    expectApiError(service.addStatement(kNoor, kExchange, id, "Nosy."), ErrorCode::NotFound);
    expectApiError(service.addStatement(kSara, kExchange, id, "   "), ErrorCode::ValidationFailed);
    drogon::sync_wait(service.close(kModerator, id, "DISMISSED", "Both readers agree it was a mix-up."));
    expectApiError(service.addStatement(kSara, kExchange, id, "One more thing."), ErrorCode::Conflict);
}

TEST_F(DisputeServiceTest, EvidenceChecksTheRealFileTypeSizeAndCount) {
    const auto id = report(kAli, kToAli, "NOT_RECEIVED").dispute.id;
    expectApiError(service.addEvidence(kAli, kExchange, id, "GIF89a not really"), ErrorCode::UnsupportedMediaType);
    expectApiError(service.addEvidence(kAli, kExchange, id, png(kMaxEvidenceBytes + 1)), ErrorCode::PayloadTooLarge);
    expectApiError(service.addEvidence(kNoor, kExchange, id, png()), ErrorCode::NotFound);

    std::string first;
    for (int i = 0; i < kMaxEvidencePerDispute; ++i) {
        const auto added = drogon::sync_wait(service.addEvidence(kAli, kExchange, id, png()));
        EXPECT_EQ(added.contentType, "image/png");
        EXPECT_EQ(added.uploaderName, "Ali");
        if (first.empty()) first = added.id;
    }
    expectApiError(service.addEvidence(kSara, kExchange, id, png()), ErrorCode::Conflict);
    EXPECT_EQ(files->saved.size(), static_cast<std::size_t>(kMaxEvidencePerDispute));

    const auto file = drogon::sync_wait(service.evidenceForReader(kSara, kExchange, id, first));
    EXPECT_EQ(file.path, "/uploads/evidence/" + first);
    expectApiError(service.evidenceForReader(kNoor, kExchange, id, first), ErrorCode::NotFound);
    const auto other = report(kSara, kToSara, "OTHER").dispute.id;
    expectApiError(service.evidenceForModerator(other, first), ErrorCode::NotFound);
}

TEST_F(DisputeServiceTest, EvidenceFileIsRemovedWhenTheRecordFails) {
    const auto id = report(kAli, kToAli, "NOT_RECEIVED").dispute.id;
    repository->failEvidence = true;
    EXPECT_THROW(drogon::sync_wait(service.addEvidence(kAli, kExchange, id, png())), std::runtime_error);
    EXPECT_TRUE(files->saved.empty());
}

TEST_F(DisputeServiceTest, ModeratorsReviewThenCloseAndTheLastOneSettles) {
    const auto first = report(kAli, kToAli, "NOT_RECEIVED").dispute.id;
    const auto second = report(kSara, kToSara, "OTHER").dispute.id;

    const auto reviewing = drogon::sync_wait(service.startReview(kModerator, first));
    EXPECT_EQ(reviewing.dispute.status, "IN_REVIEW");
    expectApiError(service.startReview(kModerator, first), ErrorCode::Conflict);

    expectApiError(service.close(kModerator, first, "APPROVED", "Not a real outcome here."),
                   ErrorCode::ValidationFailed);
    expectApiError(service.close(kModerator, first, "RESOLVED", "ok"), ErrorCode::ValidationFailed);

    drogon::sync_wait(service.close(kModerator, first, "RESOLVED", "Ali never got the book; it stays with Sara."));
    EXPECT_EQ(exchanges->settled, 0);  // Another report is still open.
    const auto closed = drogon::sync_wait(service.close(kModerator, second, "DISMISSED", "No problem was found here."));
    EXPECT_EQ(exchanges->settled, 1);
    EXPECT_EQ(closed.exchange.status, "PARTIALLY_COMPLETED");
    expectApiError(service.close(kModerator, second, "RESOLVED", "Changing my mind later."), ErrorCode::Conflict);

    const auto queue = drogon::sync_wait(service.queue("", 1, 20));
    EXPECT_EQ(queue.total, 0);
    EXPECT_EQ(drogon::sync_wait(service.queue("RESOLVED", 1, 20)).total, 1);
    expectApiError(service.queue("BOGUS", 1, 20), ErrorCode::ValidationFailed);
}

TEST_F(DisputeServiceTest, OverdueJobOpensOneSystemReport) {
    handover::OverdueTransfer overdue{kToAli, kExchange, kSara, kAli};
    drogon::sync_wait(service.openOverdue(overdue));
    drogon::sync_wait(service.openOverdue(overdue));  // Already open: nothing new.
    ASSERT_EQ(repository->disputes.size(), 1u);
    const auto& dispute = repository->disputes[0];
    EXPECT_EQ(dispute.kind, "OVERDUE");
    EXPECT_FALSE(dispute.reporterId.has_value());
    EXPECT_NE(dispute.description.find("Hound"), std::string::npos);
    EXPECT_EQ(exchanges->markedDisputed, 1);

    handover::OverdueTransfer unknown{kToAli, "44444444-4444-4444-8444-444444444444", kSara, kAli};
    drogon::sync_wait(service.openOverdue(unknown));  // Logged and skipped.
    EXPECT_EQ(repository->disputes.size(), 1u);
}

TEST_F(DisputeServiceTest, ReaderJsonHasNoUserIdsAndHidesModerators) {
    const auto id = report(kAli, kToAli, "NOT_RECEIVED").dispute.id;
    drogon::sync_wait(service.startReview(kModerator, id));
    const auto detail = drogon::sync_wait(service.getForReader(kSara, kExchange, id));
    const auto json = toJson(detail, Viewer{kSara, false}).toStyledString();
    for (const auto& userId : {kSara, kAli, kModerator}) EXPECT_EQ(json.find(userId), std::string::npos) << userId;
    EXPECT_NE(json.find("A moderator"), std::string::npos);
    EXPECT_EQ(json.find("\"Mo\""), std::string::npos);
    EXPECT_EQ(json.find("exchangeId"), std::string::npos);

    const auto mine = toJson(detail, Viewer{kAli, false});
    EXPECT_TRUE(mine["reportedByMe"].asBool());
    EXPECT_EQ(mine["reportedBy"].asString(), "You");
}

}  // namespace
}  // namespace swapcycle::disputes
