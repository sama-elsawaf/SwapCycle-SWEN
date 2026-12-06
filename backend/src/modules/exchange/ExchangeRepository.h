#pragma once

// Database access for the exchange module.
//
// Every state change is one transaction that locks the exchange row first and
// then the book copies in id order. This is the one place outside the catalog
// that changes book_copies.status, because reserving a copy and recording the
// reservation must succeed or fail together.

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ExchangeTypes.h"

namespace swapcycle::exchange {

enum class CreateResult {
    kCreated,
    kCopyUnavailable,  // A copy is reserved, withdrawn, deleted or changed owner.
    kTooManyOpen,      // The proposer is at the open-proposal limit.
    kNotRevisable,     // revise() only: wrong state, or already replaced.
};

struct CreateOutcome {
    CreateResult result = CreateResult::kCopyUnavailable;
    std::string exchangeId;  // Set when result is kCreated.
};

enum class AcceptResult {
    kWaiting,    // Recorded; others still have to answer.
    kActivated,  // Everyone has accepted.
    kNotOpen,    // No longer PROPOSED, or past its expiry time.
    kAlreadyResponded,
    kUnavailable,  // The final recheck failed; the exchange was cancelled.
};

enum class CloseReason { kRejected, kWithdrawn, kExpired };

class ExchangeRepository {
public:
    virtual ~ExchangeRepository() = default;

    // Reserves every copy and stores the proposal with the proposer already accepted.
    virtual drogon::Task<CreateOutcome> create(NewExchange exchange, int maxOpenProposals) = 0;
    // Replaces `previousId` (PROPOSED or CANCELLED) with a new proposal in one step.
    virtual drogon::Task<CreateOutcome> revise(std::string previousId, NewExchange exchange,
                                               int maxOpenProposals) = 0;
    // Records an acceptance. The last one rechecks every copy and activates.
    virtual drogon::Task<AcceptResult> accept(std::string exchangeId, std::string userId) = 0;
    // Ends the exchange and releases its copies. Returns false if its state does
    // not allow `reason`. userId is empty for expiry.
    virtual drogon::Task<bool> close(std::string exchangeId, std::optional<std::string> userId,
                                     CloseReason reason) = 0;

    virtual drogon::Task<std::optional<Exchange>> find(std::string exchangeId) = 0;
    virtual drogon::Task<bool> isParticipant(std::string exchangeId, std::string userId) = 0;
    // The reader's exchanges, newest first: open ones or finished ones. Returns (items, total).
    virtual drogon::Task<std::pair<std::vector<Exchange>, std::int64_t>> listForUser(std::string userId, bool open,
                                                                                    int page, int pageSize) = 0;
    // PROPOSED exchanges whose expiry time has passed.
    virtual drogon::Task<std::vector<std::string>> findOverdue(int limit) = 0;
    // For the disputes module. ACTIVE, COMPLETED or PARTIALLY_COMPLETED -> DISPUTED.
    // False if the exchange is in any other state.
    virtual drogon::Task<bool> markDisputed(std::string exchangeId) = 0;
    // DISPUTED -> `newStatus` (COMPLETED, PARTIALLY_COMPLETED or CANCELLED), releasing
    // the copies that were never handed over. Books that changed hands keep their
    // CONSUMED reservations. False if the exchange is not DISPUTED.
    virtual drogon::Task<bool> settleDispute(std::string exchangeId, std::string newStatus) = 0;
};

class PostgresExchangeRepository final : public ExchangeRepository {
public:
    explicit PostgresExchangeRepository(drogon::orm::DbClientPtr db);

    drogon::Task<CreateOutcome> create(NewExchange exchange, int maxOpenProposals) override;
    drogon::Task<CreateOutcome> revise(std::string previousId, NewExchange exchange, int maxOpenProposals) override;
    drogon::Task<AcceptResult> accept(std::string exchangeId, std::string userId) override;
    drogon::Task<bool> close(std::string exchangeId, std::optional<std::string> userId, CloseReason reason) override;
    drogon::Task<std::optional<Exchange>> find(std::string exchangeId) override;
    drogon::Task<bool> isParticipant(std::string exchangeId, std::string userId) override;
    drogon::Task<std::pair<std::vector<Exchange>, std::int64_t>> listForUser(std::string userId, bool open, int page,
                                                                             int pageSize) override;
    drogon::Task<std::vector<std::string>> findOverdue(int limit) override;
    drogon::Task<bool> markDisputed(std::string exchangeId) override;
    drogon::Task<bool> settleDispute(std::string exchangeId, std::string newStatus) override;

private:
    drogon::Task<std::vector<Exchange>> load(std::vector<std::string> ids);

    drogon::orm::DbClientPtr db_;
};

}  // namespace swapcycle::exchange
