#include "ExchangeService.h"

#include <algorithm>
#include <set>
#include <utility>

#include "common/ApiError.h"

namespace swapcycle::exchange {

namespace {

using common::ApiError;
using common::ErrorCode;

constexpr const char* kUnavailable = "One of those books is no longer available.";
constexpr const char* kNotWaiting = "This exchange is no longer waiting for answers.";

void requireCreated(const CreateOutcome& outcome) {
    switch (outcome.result) {
        case CreateResult::kCreated:
            return;
        case CreateResult::kCopyUnavailable:
            throw ApiError(ErrorCode::Conflict, kUnavailable);
        case CreateResult::kTooManyOpen:
            throw ApiError(ErrorCode::Conflict,
                           "You have too many offers waiting for answers. Withdraw one and try again.");
        case CreateResult::kNotRevisable:
            throw ApiError(ErrorCode::Conflict, "This exchange can no longer be revised.");
    }
}

}  // namespace

ExchangeService::ExchangeService(std::shared_ptr<ExchangeRepository> repository,
                                 std::shared_ptr<catalog::CatalogService> catalog,
                                 std::shared_ptr<accounts::AccountService> accounts,
                                 std::shared_ptr<ExchangeNotifier> notifier, std::shared_ptr<HandoverStatus> handover,
                                 ExchangeLimits limits)
    : repository_(std::move(repository)),
      catalog_(std::move(catalog)),
      accounts_(std::move(accounts)),
      notifier_(std::move(notifier)),
      handover_(std::move(handover)),
      limits_(limits) {}

drogon::Task<NewExchange> ExchangeService::prepare(std::string userId, std::vector<std::string> copyIds,
                                                   std::optional<std::string> explanation) {
    if (copyIds.size() < limits_.minReaders || copyIds.size() > limits_.maxReaders) {
        throw ApiError(ErrorCode::ValidationFailed, "An exchange has 2 or 3 books.");
    }
    if (std::set<std::string>(copyIds.begin(), copyIds.end()).size() != copyIds.size()) {
        throw ApiError(ErrorCode::ValidationFailed, "The same book cannot appear twice.");
    }

    NewExchange exchange;
    exchange.proposerId = userId;
    exchange.expiryHours = limits_.expiryHours;

    std::set<std::string> owners;
    std::string offered;
    std::string wanted;
    std::string proposerName;
    for (const auto& copyId : copyIds) {
        catalog::ListingView listing;
        try {
            listing = co_await catalog_->getPublicListing(copyId);
        } catch (const ApiError& error) {
            if (error.code() != ErrorCode::NotFound) throw;
            throw ApiError(ErrorCode::Conflict, kUnavailable);
        }
        // A RESERVED copy is allowed through here: a revision may reuse it.
        // The repository makes the real availability check under a lock.
        if (!owners.insert(listing.copy.ownerId).second) {
            throw ApiError(ErrorCode::ValidationFailed, "Each book must belong to a different reader.");
        }
        if (listing.copy.ownerId == userId) {
            offered = listing.copy.title;
            proposerName = listing.owner.displayName;
        } else {
            wanted = listing.copy.title;
        }
        exchange.ring.push_back(RingLink{listing.copy.ownerId, listing.copy.id});
    }
    if (!owners.contains(userId)) {
        throw ApiError(ErrorCode::ValidationFailed, "Include one of your own books in the exchange.");
    }

    if (explanation) {
        exchange.explanation = std::move(*explanation);
    } else if (copyIds.size() == 2) {
        // Titles are at most 200 characters, so this stays within 500.
        exchange.explanation = proposerName + " offered \"" + offered + "\" in return for \"" + wanted + "\".";
    } else {
        exchange.explanation = "Three-way swap: each reader gives one book and receives another.";
    }
    co_return exchange;
}

drogon::Task<std::vector<ExchangeView>> ExchangeService::toViews(std::vector<Exchange> exchanges) {
    std::vector<std::string> userIds;
    for (const auto& exchange : exchanges) {
        for (const auto& participant : exchange.participants) userIds.push_back(participant.userId);
    }
    const auto names = co_await accounts_->getOwnerSummaries(std::move(userIds));

    std::vector<ExchangeView> views;
    views.reserve(exchanges.size());
    for (auto& exchange : exchanges) {
        ExchangeView view;
        for (const auto& participant : exchange.participants) {
            const auto found = names.find(participant.userId);
            view.readers.push_back(found != names.end()
                                       ? found->second
                                       : accounts::OwnerSummary{participant.userId, "Reader"});
        }
        // Only ACTIVE exchanges (and finished ones) have handover records.
        if (exchange.status == status::kActive || exchange.status == status::kCompleted ||
            exchange.status == status::kPartiallyCompleted || exchange.status == status::kDisputed) {
            try {
                view.transferredCopyIds = co_await handover_->syncHandover(exchange);
            } catch (const std::exception& error) {
                LOG_ERROR << "Handover lookup failed: " << error.what();
            }
        }
        view.exchange = std::move(exchange);
        views.push_back(std::move(view));
    }
    co_return views;
}

drogon::Task<Exchange> ExchangeService::require(std::string userId, std::string exchangeId) {
    auto exchange = co_await repository_->find(std::move(exchangeId));
    const bool takesPart =
        exchange && std::any_of(exchange->participants.begin(), exchange->participants.end(),
                                [&](const Participant& participant) { return participant.userId == userId; });
    if (!takesPart) throw ApiError(ErrorCode::NotFound, "Exchange not found.");
    co_return std::move(*exchange);
}

drogon::Task<ExchangeView> ExchangeService::get(std::string userId, std::string exchangeId) {
    std::vector<Exchange> one;
    one.push_back(co_await require(std::move(userId), std::move(exchangeId)));
    auto views = co_await toViews(std::move(one));
    co_return std::move(views.front());
}

drogon::Task<ExchangeView> ExchangeService::announce(std::string userId, std::string exchangeId, std::string type) {
    auto view = co_await get(userId, std::move(exchangeId));
    try {
        co_await notifier_->exchangeChanged(view.exchange, std::move(type), std::move(userId));
    } catch (const std::exception& error) {
        // The change is already saved; a failed alert must not report failure.
        LOG_ERROR << "Exchange notification failed: " << error.what();
    }
    co_return view;
}

drogon::Task<ExchangeView> ExchangeService::propose(std::string userId, std::vector<std::string> copyIds,
                                                    std::optional<std::string> explanation) {
    auto exchange = co_await prepare(userId, std::move(copyIds), std::move(explanation));
    const auto outcome = co_await repository_->create(std::move(exchange), limits_.maxOpenProposals);
    requireCreated(outcome);
    co_return co_await announce(std::move(userId), outcome.exchangeId, std::string(event::kProposed));
}

drogon::Task<ExchangeView> ExchangeService::revise(std::string userId, std::string exchangeId,
                                                   std::vector<std::string> copyIds) {
    const auto previous = co_await require(userId, std::move(exchangeId));
    auto exchange = co_await prepare(userId, std::move(copyIds), std::nullopt);
    const auto outcome = co_await repository_->revise(previous.id, std::move(exchange), limits_.maxOpenProposals);
    requireCreated(outcome);
    co_return co_await announce(std::move(userId), outcome.exchangeId, std::string(event::kRevised));
}

drogon::Task<ExchangeView> ExchangeService::accept(std::string userId, std::string exchangeId) {
    const auto exchange = co_await require(userId, std::move(exchangeId));
    const auto result = co_await repository_->accept(exchange.id, userId);
    switch (result) {
        case AcceptResult::kNotOpen:
            throw ApiError(ErrorCode::Conflict, kNotWaiting);
        case AcceptResult::kAlreadyResponded:
            throw ApiError(ErrorCode::Conflict, "You have already answered this exchange.");
        case AcceptResult::kUnavailable:
            co_await announce(userId, exchange.id, std::string(event::kWithdrawn));
            throw ApiError(ErrorCode::Conflict, "A book is no longer available, so this exchange was cancelled.");
        case AcceptResult::kWaiting:
            co_return co_await announce(std::move(userId), exchange.id, std::string(event::kAccepted));
        case AcceptResult::kActivated:
            break;
    }
    co_return co_await announce(std::move(userId), exchange.id, std::string(event::kActivated));
}

drogon::Task<ExchangeView> ExchangeService::reject(std::string userId, std::string exchangeId) {
    const auto exchange = co_await require(userId, std::move(exchangeId));
    const bool closed = co_await repository_->close(exchange.id, userId, CloseReason::kRejected);
    if (!closed) throw ApiError(ErrorCode::Conflict, "You can only decline an offer you have not answered yet.");
    co_return co_await announce(std::move(userId), exchange.id, std::string(event::kRejected));
}

drogon::Task<ExchangeView> ExchangeService::withdraw(std::string userId, std::string exchangeId) {
    const auto exchange = co_await require(userId, std::move(exchangeId));
    const bool handedOver = co_await handover_->hasTransfers(exchange.id);
    if (handedOver) {
        throw ApiError(ErrorCode::Conflict, "A book has already been handed over, so this cannot be cancelled.");
    }
    const bool closed = co_await repository_->close(exchange.id, userId, CloseReason::kWithdrawn);
    if (!closed) throw ApiError(ErrorCode::Conflict, "This exchange has already ended.");
    co_return co_await announce(std::move(userId), exchange.id, std::string(event::kWithdrawn));
}

drogon::Task<ExchangePage> ExchangeService::list(std::string userId, bool open, int page, int pageSize) {
    catalog::CatalogService::validatePaging(page, pageSize);
    auto result = co_await repository_->listForUser(std::move(userId), open, page, pageSize);
    auto views = co_await toViews(std::move(result.first));
    co_return ExchangePage{std::move(views), page, pageSize, result.second};
}

drogon::Task<bool> ExchangeService::isParticipant(std::string exchangeId, std::string userId) {
    co_return co_await repository_->isParticipant(std::move(exchangeId), std::move(userId));
}

drogon::Task<ExchangeView> ExchangeService::getForModeration(std::string exchangeId) {
    auto exchange = co_await repository_->find(std::move(exchangeId));
    if (!exchange) throw ApiError(ErrorCode::NotFound, "Exchange not found.");
    std::vector<Exchange> one;
    one.push_back(std::move(*exchange));
    auto views = co_await toViews(std::move(one));
    co_return std::move(views.front());
}

drogon::Task<bool> ExchangeService::markDisputed(std::string exchangeId) {
    co_return co_await repository_->markDisputed(std::move(exchangeId));
}

drogon::Task<std::string> ExchangeService::settleDispute(std::string exchangeId) {
    auto exchange = co_await repository_->find(exchangeId);
    if (!exchange) throw ApiError(ErrorCode::NotFound, "Exchange not found.");
    if (exchange->status != status::kDisputed) co_return exchange->status;

    // Keep what actually happened: never hand a book back that changed hands.
    const auto handedOver = (co_await handover_->syncHandover(*exchange)).size();
    std::string settled(status::kCancelled);
    if (handedOver > 0) {
        settled = handedOver >= exchange->participants.size() ? status::kCompleted : status::kPartiallyCompleted;
    }
    if (!co_await repository_->settleDispute(exchangeId, settled)) {
        const auto now = co_await repository_->find(exchangeId);  // Someone else settled it first.
        co_return now ? now->status : settled;
    }
    co_return settled;
}

}  // namespace swapcycle::exchange
