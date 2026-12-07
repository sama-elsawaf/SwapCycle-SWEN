#include "DisputeService.h"

#include <trantor/utils/Logger.h>

#include <algorithm>
#include <array>
#include <exception>
#include <utility>

#include "common/ApiError.h"
#include "common/JsonUtils.h"
#include "common/Uuid.h"
#include "modules/catalog/CatalogService.h"

namespace swapcycle::disputes {

namespace {

using common::ApiError;
using common::ErrorCode;

// Exchange statuses in which a problem can be reported: the exchange was agreed.
constexpr std::array<std::string_view, 4> kReportable{"ACTIVE", "COMPLETED", "PARTIALLY_COMPLETED", "DISPUTED"};
constexpr std::array<std::string_view, 4> kReaderKinds{kind::kNotReceived, kind::kCondition, kind::kWrongBook,
                                                      kind::kOther};
constexpr std::array<std::string_view, 4> kStatuses{state::kOpen, state::kInReview, state::kResolved,
                                                   state::kDismissed};

template <std::size_t N>
bool oneOf(const std::array<std::string_view, N>& values, std::string_view value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

// Trims `text` and checks its length in characters; throws VALIDATION_FAILED with `message`.
std::string checkedText(std::string text, std::size_t minChars, const std::string& message) {
    text = common::trim(text);
    const auto length = common::utf8Length(text);
    if (!length || *length < minChars || *length > kMaxTextChars) throw ApiError(ErrorCode::ValidationFailed, message);
    return text;
}

void requireExchangeId(const std::string& exchangeId) {
    if (!common::isValidUuid(exchangeId)) throw ApiError(ErrorCode::NotFound, "Exchange not found.");
}

void requireDisputeId(const std::string& disputeId) {
    if (!common::isValidUuid(disputeId)) throw ApiError(ErrorCode::NotFound, "Problem report not found.");
}

// Who may report which problem, given the reader's side of the handover.
void checkReporter(const TransferFact& transfer, const std::string& userId, const std::string& problem) {
    const bool receiver = transfer.receiverId == userId;
    const bool giver = transfer.giverId == userId;
    const bool handedOver = transfer.status == "COMPLETED";
    if (!receiver && !giver) {
        throw ApiError(ErrorCode::Forbidden, "You can only report a problem with a book you give or receive.");
    }
    if (problem == kind::kOther) return;
    if (!receiver) throw ApiError(ErrorCode::Forbidden, "Only the reader receiving this book can report that problem.");
    if (problem == kind::kNotReceived && handedOver) {
        throw ApiError(ErrorCode::Conflict, "This handover was confirmed, so the book was received. Report its "
                                            "condition or a wrong book instead.");
    }
    if (problem != kind::kNotReceived && !handedOver) {
        throw ApiError(ErrorCode::Conflict, "You can report the book's condition once the handover is confirmed.");
    }
}

}  // namespace

DisputeService::DisputeService(std::shared_ptr<DisputeRepository> repository,
                               std::shared_ptr<DisputeExchanges> exchanges, std::shared_ptr<catalog::PhotoStore> files)
    : repository_(std::move(repository)), exchanges_(std::move(exchanges)), files_(std::move(files)) {}

// ---- helpers -------------------------------------------------------------

drogon::Task<ExchangeFacts> DisputeService::requireParticipant(const std::string& userId,
                                                               const std::string& exchangeId) {
    requireExchangeId(exchangeId);
    auto facts = co_await exchanges_->find(exchangeId);
    // The same answer for a missing exchange and someone else's.
    if (!facts || !facts->hasParticipant(userId)) throw ApiError(ErrorCode::NotFound, "Exchange not found.");
    co_return std::move(*facts);
}

drogon::Task<Dispute> DisputeService::requireDispute(const std::string& disputeId) {
    requireDisputeId(disputeId);
    auto dispute = co_await repository_->find(disputeId);
    if (!dispute) throw ApiError(ErrorCode::NotFound, "Problem report not found.");
    co_return std::move(*dispute);
}

drogon::Task<DisputeDetail> DisputeService::detail(const std::string& disputeId) {
    DisputeDetail result;
    result.dispute = co_await requireDispute(disputeId);
    auto facts = co_await exchanges_->find(result.dispute.exchangeId);
    if (facts) result.exchange = std::move(*facts);
    co_return result;
}

// ---- readers ---------------------------------------------------------------

drogon::Task<DisputeDetail> DisputeService::report(std::string userId, std::string exchangeId, std::string transferId,
                                                   std::string problem, std::string description) {
    requireExchangeId(exchangeId);
    if (!common::isValidUuid(transferId)) throw ApiError(ErrorCode::ValidationFailed, "Choose the book with the problem.");
    if (!oneOf(kReaderKinds, problem)) throw ApiError(ErrorCode::ValidationFailed, "Choose what went wrong.");
    description = checkedText(std::move(description), kMinDescriptionChars,
                              "Describe the problem in 10 to 2000 characters.");

    const auto facts = co_await requireParticipant(userId, exchangeId);
    if (!oneOf(kReportable, facts.status)) {
        throw ApiError(ErrorCode::Conflict, "Problems can be reported once everyone has accepted the exchange.");
    }
    const auto* transfer = facts.transfer(transferId);
    if (!transfer) throw ApiError(ErrorCode::NotFound, "That book is not part of this exchange's handover.");
    checkReporter(*transfer, userId, problem);

    // A named local, not a braced temporary: GCC 11 double-frees temporaries passed straight to co_await.
    NewDispute dispute{exchangeId, transfer->id, transfer->copyId, transfer->bookTitle, userId, problem, description};
    const auto created = co_await repository_->create(std::move(dispute));
    if (!created) {
        throw ApiError(ErrorCode::Conflict, "This book already has an open problem report. Add a statement or "
                                            "evidence to it instead.");
    }
    co_await exchanges_->markDisputed(exchangeId);
    co_return co_await detail(*created);
}

drogon::Task<std::vector<Dispute>> DisputeService::listForExchange(std::string userId, std::string exchangeId) {
    co_await requireParticipant(userId, exchangeId);
    co_return co_await repository_->listForExchange(exchangeId);
}

drogon::Task<DisputeDetail> DisputeService::getForReader(std::string userId, std::string exchangeId,
                                                         std::string disputeId) {
    auto facts = co_await requireParticipant(userId, exchangeId);
    auto dispute = co_await requireDispute(disputeId);
    if (dispute.exchangeId != exchangeId) throw ApiError(ErrorCode::NotFound, "Problem report not found.");
    DisputeDetail result{std::move(dispute), std::move(facts)};
    co_return result;
}

drogon::Task<DisputeDetail> DisputeService::addStatement(std::string userId, std::string exchangeId,
                                                         std::string disputeId, std::string note) {
    note = checkedText(std::move(note), 1, "Write your statement in up to 2000 characters.");
    const auto current = co_await getForReader(userId, exchangeId, disputeId);
    if (!isLive(current.dispute.status)) throw ApiError(ErrorCode::Conflict, "This problem report is closed.");
    if (!co_await repository_->addStatement(disputeId, userId, std::move(note))) {
        throw ApiError(ErrorCode::Conflict, "This problem report is closed.");
    }
    co_return co_await detail(disputeId);
}

drogon::Task<Evidence> DisputeService::addEvidence(std::string userId, std::string exchangeId, std::string disputeId,
                                                   std::string bytes) {
    if (bytes.empty()) throw ApiError(ErrorCode::ValidationFailed, "Choose a photo to upload.");
    if (bytes.size() > kMaxEvidenceBytes) throw ApiError(ErrorCode::PayloadTooLarge, "Photos can be up to 5 MB.");
    // The real file type, from its first bytes, never the name or the declared type.
    const auto contentType = catalog::CatalogService::detectImageType(bytes);
    if (!contentType) throw ApiError(ErrorCode::UnsupportedMediaType, "Photos must be JPEG or PNG images.");

    const auto current = co_await getForReader(userId, exchangeId, disputeId);
    if (!isLive(current.dispute.status)) throw ApiError(ErrorCode::Conflict, "This problem report is closed.");
    if (current.dispute.evidence.size() >= static_cast<std::size_t>(kMaxEvidencePerDispute)) {
        throw ApiError(ErrorCode::Conflict, "A problem report can have up to 5 photos.");
    }

    // A random name; the file is stored first and removed again if the record is not.
    Evidence evidence{common::generateUuid(), disputeId, userId, "", *contentType,
                      static_cast<std::int64_t>(bytes.size()), ""};
    const auto evidenceId = evidence.id;
    files_->save(evidenceId, bytes);
    bool added = false;
    std::exception_ptr failure;
    try {
        added = co_await repository_->addEvidence(std::move(evidence), kMaxEvidencePerDispute);
    } catch (...) {
        failure = std::current_exception();
    }
    if (!added) files_->remove(evidenceId);
    if (failure) std::rethrow_exception(failure);
    if (!added) throw ApiError(ErrorCode::Conflict, "This report is closed or already has 5 photos.");

    auto stored = co_await repository_->findEvidence(evidenceId);
    if (!stored) throw ApiError(ErrorCode::Internal, "The photo could not be saved.");
    co_return std::move(*stored);
}

drogon::Task<EvidenceFile> DisputeService::evidenceForReader(std::string userId, std::string exchangeId,
                                                             std::string disputeId, std::string evidenceId) {
    co_await getForReader(userId, exchangeId, disputeId);
    co_return co_await evidenceForModerator(std::move(disputeId), std::move(evidenceId));
}

// ---- moderators ------------------------------------------------------------

drogon::Task<DisputePage> DisputeService::queue(std::string status, int page, int pageSize) {
    std::vector<std::string> statuses;
    if (status.empty()) {
        statuses = {std::string(state::kOpen), std::string(state::kInReview)};
    } else if (oneOf(kStatuses, status)) {
        statuses = {status};
    } else {
        throw ApiError(ErrorCode::ValidationFailed, "Unknown status filter.");
    }
    auto listed = co_await repository_->listByStatus(std::move(statuses), page, pageSize);
    DisputePage result;
    result.items = std::move(listed.first);
    result.page = page;
    result.pageSize = pageSize;
    result.total = listed.second;
    co_return result;
}

drogon::Task<DisputeDetail> DisputeService::getForModerator(std::string disputeId) {
    co_return co_await detail(disputeId);
}

drogon::Task<DisputeDetail> DisputeService::startReview(std::string moderatorId, std::string disputeId) {
    const auto current = co_await requireDispute(disputeId);
    if (current.status != state::kOpen) {
        throw ApiError(ErrorCode::Conflict, "Only a new problem report can be taken into review.");
    }
    if (!co_await repository_->startReview(disputeId, moderatorId)) {
        throw ApiError(ErrorCode::Conflict, "Only a new problem report can be taken into review.");
    }
    co_return co_await detail(disputeId);
}

drogon::Task<DisputeDetail> DisputeService::close(std::string moderatorId, std::string disputeId, std::string outcome,
                                                  std::string resolution) {
    if (outcome != state::kResolved && outcome != state::kDismissed) {
        throw ApiError(ErrorCode::ValidationFailed, "Choose to resolve or dismiss the report.");
    }
    resolution = checkedText(std::move(resolution), kMinDescriptionChars,
                             "Explain the decision to the readers in 10 to 2000 characters.");
    const auto current = co_await requireDispute(disputeId);
    if (!isLive(current.status)) throw ApiError(ErrorCode::Conflict, "This problem report is already closed.");
    if (!co_await repository_->close(disputeId, moderatorId, outcome, std::move(resolution))) {
        throw ApiError(ErrorCode::Conflict, "This problem report is already closed.");
    }
    // The last open report settles the exchange from what was actually handed over.
    if (co_await repository_->countOpen(current.exchangeId) == 0) {
        co_await exchanges_->settle(current.exchangeId);
    }
    co_return co_await detail(disputeId);
}

drogon::Task<EvidenceFile> DisputeService::evidenceForModerator(std::string disputeId, std::string evidenceId) {
    requireDisputeId(disputeId);
    if (!common::isValidUuid(evidenceId)) throw ApiError(ErrorCode::NotFound, "Photo not found.");
    const auto evidence = co_await repository_->findEvidence(evidenceId);
    if (!evidence || evidence->disputeId != disputeId) throw ApiError(ErrorCode::NotFound, "Photo not found.");
    EvidenceFile file{files_->pathFor(evidence->id), evidence->contentType};
    co_return file;
}

// ---- the overdue-handover job ----------------------------------------------

drogon::Task<void> DisputeService::openOverdue(handover::OverdueTransfer overdue) {
    const auto facts = co_await exchanges_->find(overdue.exchangeId);
    const auto* transfer = facts ? facts->transfer(overdue.transferId) : nullptr;
    if (!transfer) {
        LOG_WARN << "Overdue handover: transfer no longer found; no dispute opened";
        co_return;
    }
    NewDispute dispute{overdue.exchangeId,
                       transfer->id,
                       transfer->copyId,
                       transfer->bookTitle,
                       std::nullopt,
                       std::string(kind::kOverdue),
                       "The handover of \"" + transfer->bookTitle + "\" was not confirmed by its due time (" +
                           transfer->dueAt + ")."};
    const auto created = co_await repository_->create(std::move(dispute));
    if (!created) co_return;  // Already has an open report.
    co_await exchanges_->markDisputed(overdue.exchangeId);
    LOG_INFO << "Overdue handover: dispute opened";
}

OverdueDisputeOpener::OverdueDisputeOpener(std::shared_ptr<DisputeService> service) : service_(std::move(service)) {}

drogon::Task<void> OverdueDisputeOpener::overdue(handover::OverdueTransfer transfer) {
    co_await service_->openOverdue(std::move(transfer));
}

}  // namespace swapcycle::disputes
