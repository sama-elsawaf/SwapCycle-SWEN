#pragma once

// Business rules for the reviews module.
//
// A reader may review another reader of the same exchange only after a book
// has changed hands between the two of them (a completed handover transfer,
// in either direction). Each reader reviews each person once per exchange,
// and a review is never edited or deleted. Who took part and which books
// changed hands comes from the handover module's TransferService.
//
// Reviews are not used by matching or ranking, and a reader with no reviews
// is shown as "no reviews yet", never as less trustworthy.

#include <drogon/utils/coroutine.h>

#include <memory>
#include <optional>
#include <string>

#include "ReviewRepository.h"
#include "ReviewTypes.h"
#include "modules/accounts/AccountService.h"
#include "modules/handover/TransferService.h"

namespace swapcycle::reviews {

class ReviewService {
public:
    ReviewService(std::shared_ptr<ReviewRepository> repository, std::shared_ptr<handover::TransferService> transfers,
                  std::shared_ptr<accounts::AccountService> accounts);

    // The people `userId` swapped with in this exchange, and the reviews they left. NOT_FOUND unless they took part.
    drogon::Task<ExchangeReviews> forExchange(std::string userId, std::string exchangeId);
    // Reviews the other reader of `transferId` (a transfer the user gave or received).
    drogon::Task<Review> leave(std::string userId, std::string exchangeId, std::string transferId, int rating,
                               std::string comment);
    // Reviews about a reader, newest first, with their average rating. NOT_FOUND for an unknown reader.
    drogon::Task<ReaderReviews> aboutReader(std::string readerId, int page, int pageSize);

private:
    std::shared_ptr<ReviewRepository> repository_;
    std::shared_ptr<handover::TransferService> transfers_;
    std::shared_ptr<accounts::AccountService> accounts_;
};

}  // namespace swapcycle::reviews
