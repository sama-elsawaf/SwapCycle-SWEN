#pragma once

// Database access for the disputes module. The only code that touches
// disputes, dispute_evidence and dispute_events (migration 016). Every change
// is one statement that also writes its dispute_events row, so the record of
// who did what can never be missing a step.

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "DisputeTypes.h"

namespace swapcycle::disputes {

class DisputeRepository {
public:
    virtual ~DisputeRepository() = default;
    // Stores the dispute and its OPENED event. Nothing if the transfer already has an open dispute.
    virtual drogon::Task<std::optional<std::string>> create(NewDispute dispute) = 0;
    // With its evidence and timeline.
    virtual drogon::Task<std::optional<Dispute>> find(std::string disputeId) = 0;
    // Every dispute of an exchange, newest first, with evidence and timeline.
    virtual drogon::Task<std::vector<Dispute>> listForExchange(std::string exchangeId) = 0;
    // The moderator queue: disputes in one of `statuses`, oldest first (no timeline).
    virtual drogon::Task<std::pair<std::vector<Dispute>, std::int64_t>> listByStatus(std::vector<std::string> statuses,
                                                                                    int page, int pageSize) = 0;
    // Each of these does nothing and returns false unless the dispute is still open.
    virtual drogon::Task<bool> addStatement(std::string disputeId, std::string userId, std::string note) = 0;
    // Also false when the dispute already has `maxEvidence` files.
    virtual drogon::Task<bool> addEvidence(Evidence evidence, int maxEvidence) = 0;
    virtual drogon::Task<bool> startReview(std::string disputeId, std::string moderatorId) = 0;
    // `status` is RESOLVED or DISMISSED.
    virtual drogon::Task<bool> close(std::string disputeId, std::string moderatorId, std::string status,
                                     std::string resolution) = 0;
    virtual drogon::Task<std::optional<Evidence>> findEvidence(std::string evidenceId) = 0;
    virtual drogon::Task<std::int64_t> countOpen(std::string exchangeId) = 0;
};

class PostgresDisputeRepository final : public DisputeRepository {
public:
    explicit PostgresDisputeRepository(drogon::orm::DbClientPtr db);

    drogon::Task<std::optional<std::string>> create(NewDispute dispute) override;
    drogon::Task<std::optional<Dispute>> find(std::string disputeId) override;
    drogon::Task<std::vector<Dispute>> listForExchange(std::string exchangeId) override;
    drogon::Task<std::pair<std::vector<Dispute>, std::int64_t>> listByStatus(std::vector<std::string> statuses,
                                                                            int page, int pageSize) override;
    drogon::Task<bool> addStatement(std::string disputeId, std::string userId, std::string note) override;
    drogon::Task<bool> addEvidence(Evidence evidence, int maxEvidence) override;
    drogon::Task<bool> startReview(std::string disputeId, std::string moderatorId) override;
    drogon::Task<bool> close(std::string disputeId, std::string moderatorId, std::string status,
                             std::string resolution) override;
    drogon::Task<std::optional<Evidence>> findEvidence(std::string evidenceId) override;
    drogon::Task<std::int64_t> countOpen(std::string exchangeId) override;

private:
    // Fills in evidence and timeline for the given disputes.
    drogon::Task<void> loadDetails(std::vector<Dispute>& disputes);

    drogon::orm::DbClientPtr db_;
};

}  // namespace swapcycle::disputes
