#include "DisputeExchanges.h"

#include <utility>

#include "common/ApiError.h"

namespace swapcycle::disputes {

ExchangeDisputeExchanges::ExchangeDisputeExchanges(std::shared_ptr<exchange::ExchangeService> exchanges,
                                                   std::shared_ptr<handover::TransferService> transfers)
    : exchanges_(std::move(exchanges)), transfers_(std::move(transfers)) {}

drogon::Task<std::optional<ExchangeFacts>> ExchangeDisputeExchanges::find(std::string exchangeId) {
    std::optional<exchange::ExchangeView> view;
    try {
        view = co_await exchanges_->getForModeration(exchangeId);
    } catch (const common::ApiError& error) {
        if (error.code() != common::ErrorCode::NotFound) throw;
    }
    if (!view) co_return std::nullopt;

    ExchangeFacts facts;
    facts.id = view->exchange.id;
    facts.status = view->exchange.status;
    for (std::size_t i = 0; i < view->exchange.participants.size(); ++i) {
        facts.participantIds.push_back(view->exchange.participants[i].userId);
        facts.participantNames.push_back(i < view->readers.size() ? view->readers[i].displayName : "Reader");
    }
    for (const auto& book : view->exchange.books) {
        facts.snapshots.push_back(
            SnapshotFact{book.copyId, book.title, book.author, book.condition, book.conditionNotes, book.photoIds});
    }

    // TransferService answers for a participant; every reader in the ring gives a
    // book, so the first one always takes part once the transfers exist.
    if (!facts.participantIds.empty()) {
        std::optional<handover::HandoverStatus> handover;
        try {
            handover = co_await transfers_->statusFor(facts.participantIds.front(), exchangeId);
        } catch (const common::ApiError& error) {
            if (error.code() != common::ErrorCode::NotFound) throw;  // No transfers yet.
        }
        if (handover) {
            for (const auto& t : handover->transfers) {
                facts.transfers.push_back(TransferFact{t.id, t.copyId, t.giverId, t.giverName, t.receiverId,
                                                       t.receiverName, t.bookTitle, t.bookAuthor,
                                                       std::string(handover::toString(t.status)), t.dueAt,
                                                       t.completedAt});
            }
        }
    }
    co_return facts;
}

drogon::Task<void> ExchangeDisputeExchanges::markDisputed(std::string exchangeId) {
    co_await exchanges_->markDisputed(std::move(exchangeId));
}

drogon::Task<std::string> ExchangeDisputeExchanges::settle(std::string exchangeId) {
    co_return co_await exchanges_->settleDispute(std::move(exchangeId));
}

}  // namespace swapcycle::disputes
