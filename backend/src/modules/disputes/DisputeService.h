#pragma once

// Business rules for the disputes module.
//
// Reporting: a reader who gave or received a book in an agreed exchange can
// report a problem with that one book (its handover transfer):
//   NOT_RECEIVED  receiver only, before the handover is confirmed
//   CONDITION     receiver only, after it (worse than the agreed snapshot)
//   WRONG_BOOK    receiver only, after it
//   OTHER         giver or receiver
// OVERDUE disputes are opened by the overdue-handover job. A book has at most
// one open dispute; later reports go into it as statements and evidence.
//
// The exchange becomes DISPUTED while a dispute is open. Books may still be
// handed over meanwhile. When a moderator closes the last open dispute, the
// exchange is settled from what actually happened: every book handed over ->
// COMPLETED, some -> PARTIALLY_COMPLETED, none -> CANCELLED. Books that were
// never handed over go back to their owners; books that changed hands never do.
//
// Every step is kept in dispute_events. Nothing is edited or deleted.

#include <drogon/utils/coroutine.h>

#include <memory>
#include <optional>
#include <string>

#include "DisputeExchanges.h"
#include "DisputeRepository.h"
#include "DisputeTypes.h"
#include "jobs/OverdueHandoverJob.h"
#include "modules/catalog/CatalogRepository.h"  // PhotoStore: files kept outside the web root.

namespace swapcycle::disputes {

struct EvidenceFile {
    std::string path;
    std::string contentType;
};

class DisputeService {
public:
    // `files` stores evidence photos by id, outside the web root.
    DisputeService(std::shared_ptr<DisputeRepository> repository, std::shared_ptr<DisputeExchanges> exchanges,
                   std::shared_ptr<catalog::PhotoStore> files);

    // ---- readers (NOT_FOUND unless they take part in the exchange) ----
    drogon::Task<DisputeDetail> report(std::string userId, std::string exchangeId, std::string transferId,
                                       std::string problem, std::string description);
    drogon::Task<std::vector<Dispute>> listForExchange(std::string userId, std::string exchangeId);
    drogon::Task<DisputeDetail> getForReader(std::string userId, std::string exchangeId, std::string disputeId);
    drogon::Task<DisputeDetail> addStatement(std::string userId, std::string exchangeId, std::string disputeId,
                                             std::string note);
    drogon::Task<Evidence> addEvidence(std::string userId, std::string exchangeId, std::string disputeId,
                                       std::string bytes);
    drogon::Task<EvidenceFile> evidenceForReader(std::string userId, std::string exchangeId, std::string disputeId,
                                                 std::string evidenceId);

    // ---- moderators (the routes are protected by RoleFilter) ----
    // `status` is OPEN, IN_REVIEW, RESOLVED, DISMISSED, or empty for every open one.
    drogon::Task<DisputePage> queue(std::string status, int page, int pageSize);
    drogon::Task<DisputeDetail> getForModerator(std::string disputeId);
    drogon::Task<DisputeDetail> startReview(std::string moderatorId, std::string disputeId);
    // `outcome` is RESOLVED or DISMISSED; `resolution` explains the decision to the readers.
    drogon::Task<DisputeDetail> close(std::string moderatorId, std::string disputeId, std::string outcome,
                                      std::string resolution);
    drogon::Task<EvidenceFile> evidenceForModerator(std::string disputeId, std::string evidenceId);

    // ---- the overdue-handover job ----
    // Opens an OVERDUE dispute for the transfer unless it already has an open one.
    drogon::Task<void> openOverdue(handover::OverdueTransfer transfer);

private:
    drogon::Task<ExchangeFacts> requireParticipant(const std::string& userId, const std::string& exchangeId);
    drogon::Task<Dispute> requireDispute(const std::string& disputeId);
    drogon::Task<DisputeDetail> detail(const std::string& disputeId);

    std::shared_ptr<DisputeRepository> repository_;
    std::shared_ptr<DisputeExchanges> exchanges_;
    std::shared_ptr<catalog::PhotoStore> files_;
};

// The overdue-handover job's way into the disputes module.
class OverdueDisputeOpener final : public jobs::DisputeOpener {
public:
    explicit OverdueDisputeOpener(std::shared_ptr<DisputeService> service);
    drogon::Task<void> overdue(handover::OverdueTransfer transfer) override;

private:
    std::shared_ptr<DisputeService> service_;
};

}  // namespace swapcycle::disputes
