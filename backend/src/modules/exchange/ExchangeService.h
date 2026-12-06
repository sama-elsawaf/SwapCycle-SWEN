#pragma once

// Business rules for the exchange module.
//
// A proposal lists 2 or 3 copies in giving order: the owner of copyIds[0] gives
// it to the owner of copyIds[1], and so on, and the last gives to the first.
// The proposer owns exactly one of them and counts as having accepted. Copies
// are held from the moment of the proposal until it is rejected, withdrawn or
// expires. It becomes ACTIVE only when every reader has accepted.

#include <drogon/utils/coroutine.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "ExchangeHooks.h"
#include "ExchangeRepository.h"
#include "ExchangeTypes.h"
#include "modules/accounts/AccountService.h"
#include "modules/catalog/CatalogService.h"

namespace swapcycle::exchange {

class ExchangeService {
public:
    ExchangeService(std::shared_ptr<ExchangeRepository> repository, std::shared_ptr<catalog::CatalogService> catalog,
                    std::shared_ptr<accounts::AccountService> accounts, std::shared_ptr<ExchangeNotifier> notifier,
                    std::shared_ptr<HandoverStatus> handover, ExchangeLimits limits = {});

    // `explanation` is for the matching module (Amna): pass the match reason.
    // Leave it empty for a direct offer. Never take it from the request body.
    drogon::Task<ExchangeView> propose(std::string userId, std::vector<std::string> copyIds,
                                       std::optional<std::string> explanation = std::nullopt);
    // Replaces a waiting or withdrawn exchange; everyone else must consent afresh.
    drogon::Task<ExchangeView> revise(std::string userId, std::string exchangeId, std::vector<std::string> copyIds);
    drogon::Task<ExchangeView> accept(std::string userId, std::string exchangeId);
    drogon::Task<ExchangeView> reject(std::string userId, std::string exchangeId);
    // Cancels a waiting or accepted exchange before any book has changed hands.
    drogon::Task<ExchangeView> withdraw(std::string userId, std::string exchangeId);

    // NOT_FOUND unless the reader takes part.
    drogon::Task<ExchangeView> get(std::string userId, std::string exchangeId);
    drogon::Task<ExchangePage> list(std::string userId, bool open, int page, int pageSize);
    drogon::Task<bool> isParticipant(std::string exchangeId, std::string userId);

    // For the disputes module only: moderators and the overdue job are not
    // participants, so these skip the participant check. Never expose them directly.
    drogon::Task<ExchangeView> getForModeration(std::string exchangeId);
    // A problem was reported: ACTIVE, COMPLETED or PARTIALLY_COMPLETED -> DISPUTED. False otherwise.
    drogon::Task<bool> markDisputed(std::string exchangeId);
    // The last open dispute was closed: settles a DISPUTED exchange from what actually
    // happened (every book handed over -> COMPLETED, some -> PARTIALLY_COMPLETED,
    // none -> CANCELLED) and returns the new status, or the current one if it was not DISPUTED.
    drogon::Task<std::string> settleDispute(std::string exchangeId);

private:
    // Checks the rules and builds the ring of (owner, copy).
    drogon::Task<NewExchange> prepare(std::string userId, std::vector<std::string> copyIds,
                                      std::optional<std::string> explanation);
    drogon::Task<Exchange> require(std::string userId, std::string exchangeId);
    drogon::Task<std::vector<ExchangeView>> toViews(std::vector<Exchange> exchanges);
    // Returns the fresh view and tells the notifier.
    drogon::Task<ExchangeView> announce(std::string userId, std::string exchangeId, std::string type);

    std::shared_ptr<ExchangeRepository> repository_;
    std::shared_ptr<catalog::CatalogService> catalog_;
    std::shared_ptr<accounts::AccountService> accounts_;
    std::shared_ptr<ExchangeNotifier> notifier_;
    std::shared_ptr<HandoverStatus> handover_;
    ExchangeLimits limits_;
};

}  // namespace swapcycle::exchange
