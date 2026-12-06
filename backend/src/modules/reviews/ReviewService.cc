#include "ReviewService.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "common/ApiError.h"
#include "common/JsonUtils.h"
#include "common/Uuid.h"

namespace swapcycle::reviews {

namespace {

using common::ApiError;
using common::ErrorCode;
using handover::Transfer;
using handover::TransferStatus;

// The other reader of a transfer the user takes part in, or empty if they only watched it.
std::string otherReader(const Transfer& transfer, const std::string& userId) {
    if (transfer.giverId == userId) return transfer.receiverId;
    if (transfer.receiverId == userId) return transfer.giverId;
    return {};
}

std::string otherName(const Transfer& transfer, const std::string& userId) {
    return transfer.giverId == userId ? transfer.receiverName : transfer.giverName;
}

// Groups the user's transfers by the person on the other side. In a direct swap
// both transfers are with the same person, so they become one target, tied to
// a completed transfer when there is one.
std::vector<ReviewTarget> targetsFor(const std::vector<Transfer>& transfers, const std::string& userId) {
    std::vector<ReviewTarget> targets;
    for (const auto& transfer : transfers) {
        const auto person = otherReader(transfer, userId);
        if (person.empty()) continue;
        auto target = std::find_if(targets.begin(), targets.end(),
                                   [&](const ReviewTarget& t) { return t.readerId == person; });
        if (target == targets.end()) {
            targets.push_back(ReviewTarget{transfer.id, person, otherName(transfer, userId), {}, false, std::nullopt});
            target = targets.end() - 1;
        }
        target->bookTitles.push_back(transfer.bookTitle);
        if (transfer.status == TransferStatus::Completed && !target->handedOver) {
            target->transferId = transfer.id;
            target->handedOver = true;
        }
    }
    return targets;
}

}  // namespace

ReviewService::ReviewService(std::shared_ptr<ReviewRepository> repository,
                             std::shared_ptr<handover::TransferService> transfers,
                             std::shared_ptr<accounts::AccountService> accounts)
    : repository_(std::move(repository)), transfers_(std::move(transfers)), accounts_(std::move(accounts)) {}

drogon::Task<ExchangeReviews> ReviewService::forExchange(std::string userId, std::string exchangeId) {
    if (!common::isValidUuid(exchangeId)) throw ApiError(ErrorCode::NotFound, "Exchange not found.");
    // NOT_FOUND unless the user gives or receives a book in this exchange.
    const auto status = co_await transfers_->statusFor(userId, exchangeId);
    const auto mine = co_await repository_->listByReviewer(exchangeId, userId);

    ExchangeReviews result;
    result.exchangeId = exchangeId;
    result.targets = targetsFor(status.transfers, userId);
    for (auto& target : result.targets) {
        const auto found = std::find_if(mine.begin(), mine.end(),
                                        [&](const Review& review) { return review.revieweeId == target.readerId; });
        if (found != mine.end()) target.myReview = *found;
    }
    co_return result;
}

drogon::Task<Review> ReviewService::leave(std::string userId, std::string exchangeId, std::string transferId,
                                          int rating, std::string comment) {
    if (!common::isValidUuid(exchangeId)) throw ApiError(ErrorCode::NotFound, "Exchange not found.");
    if (!common::isValidUuid(transferId)) throw ApiError(ErrorCode::ValidationFailed, "Choose who to review.");
    if (rating < kMinRating || rating > kMaxRating) {
        throw ApiError(ErrorCode::ValidationFailed, "Choose a rating from 1 to 5 stars.");
    }
    comment = common::trim(comment);
    const auto length = common::utf8Length(comment);
    if (!length || *length > kMaxCommentChars) {
        throw ApiError(ErrorCode::ValidationFailed, "Keep the comment to 500 characters.");
    }

    const auto status = co_await transfers_->statusFor(userId, exchangeId);
    const auto chosen = std::find_if(status.transfers.begin(), status.transfers.end(),
                                     [&](const Transfer& transfer) { return transfer.id == transferId; });
    if (chosen == status.transfers.end()) throw ApiError(ErrorCode::NotFound, "That handover is not in this exchange.");
    const auto person = otherReader(*chosen, userId);
    if (person.empty()) {
        throw ApiError(ErrorCode::Forbidden, "You can only review a reader you swapped a book with.");
    }

    // Reviews are allowed only after a recorded transfer between the two readers.
    const auto completed = std::find_if(status.transfers.begin(), status.transfers.end(), [&](const Transfer& t) {
        return t.status == TransferStatus::Completed && otherReader(t, userId) == person;
    });
    if (completed == status.transfers.end()) {
        throw ApiError(ErrorCode::Conflict,
                       "You can review " + otherName(*chosen, userId) + " once a book has changed hands between you.");
    }

    // A named local, not a braced temporary: GCC 11 double-frees temporaries passed straight to co_await.
    NewReview review{exchangeId, completed->id, userId, person, rating, std::move(comment)};
    auto added = co_await repository_->add(std::move(review));
    if (!added) {
        throw ApiError(ErrorCode::Conflict, "You have already reviewed " + otherName(*chosen, userId) +
                                                " for this exchange.");
    }
    co_return std::move(*added);
}

drogon::Task<ReaderReviews> ReviewService::aboutReader(std::string readerId, int page, int pageSize) {
    if (!common::isValidUuid(readerId)) throw ApiError(ErrorCode::NotFound, "Reader not found.");
    co_await accounts_->getPublicProfile(readerId);  // NOT_FOUND for an unknown reader.
    const auto summary = co_await repository_->summaryAbout(readerId);
    ReaderReviews result;
    result.page = page;
    result.pageSize = pageSize;
    result.total = summary.count;
    result.averageRating = summary.average;
    result.items = co_await repository_->listAbout(readerId, page, pageSize);
    co_return result;
}

}  // namespace swapcycle::reviews
