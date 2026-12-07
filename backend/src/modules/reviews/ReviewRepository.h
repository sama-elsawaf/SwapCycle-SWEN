#pragma once

// Database access for the reviews module. The only code that touches the
// reviews table (migration 015).

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ReviewTypes.h"

namespace swapcycle::reviews {

struct ReviewSummary {
    std::int64_t count = 0;
    std::optional<double> average;
};

class ReviewRepository {
public:
    virtual ~ReviewRepository() = default;
    // Nothing (nullopt) if this reader already reviewed this person for this exchange.
    virtual drogon::Task<std::optional<Review>> add(NewReview review) = 0;
    // The reviews `reviewerId` left in one exchange.
    virtual drogon::Task<std::vector<Review>> listByReviewer(std::string exchangeId, std::string reviewerId) = 0;
    // Reviews about one reader, newest first.
    virtual drogon::Task<std::vector<Review>> listAbout(std::string revieweeId, int page, int pageSize) = 0;
    virtual drogon::Task<ReviewSummary> summaryAbout(std::string revieweeId) = 0;
};

class PostgresReviewRepository final : public ReviewRepository {
public:
    explicit PostgresReviewRepository(drogon::orm::DbClientPtr db);

    drogon::Task<std::optional<Review>> add(NewReview review) override;
    drogon::Task<std::vector<Review>> listByReviewer(std::string exchangeId, std::string reviewerId) override;
    drogon::Task<std::vector<Review>> listAbout(std::string revieweeId, int page, int pageSize) override;
    drogon::Task<ReviewSummary> summaryAbout(std::string revieweeId) override;

private:
    drogon::orm::DbClientPtr db_;
};

}  // namespace swapcycle::reviews
