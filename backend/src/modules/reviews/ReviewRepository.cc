#include "ReviewRepository.h"

#include <utility>

#define SC_REVIEW_ISO(column) "to_char(" column " AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')"
#define SC_REVIEW_COLUMNS(r)                                                                                    \
    r ".id::text AS id, " r ".exchange_id::text AS exchange_id, " r ".reviewer_id::text AS reviewer_id, "      \
      "u.display_name AS reviewer_name, " r ".reviewee_id::text AS reviewee_id, " r ".rating::int AS rating, " \
    r ".comment AS comment, " SC_REVIEW_ISO(r ".created_at") " AS created_at "

namespace swapcycle::reviews {

namespace {

Review toReview(const drogon::orm::Row& row) {
    Review review;
    review.id = row["id"].as<std::string>();
    review.exchangeId = row["exchange_id"].as<std::string>();
    review.reviewerId = row["reviewer_id"].as<std::string>();
    review.reviewerName = row["reviewer_name"].as<std::string>();
    review.revieweeId = row["reviewee_id"].as<std::string>();
    review.rating = row["rating"].as<int>();
    review.comment = row["comment"].as<std::string>();
    review.createdAt = row["created_at"].as<std::string>();
    return review;
}

}  // namespace

PostgresReviewRepository::PostgresReviewRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

drogon::Task<std::optional<Review>> PostgresReviewRepository::add(NewReview review) {
    // The unique key makes a second review of the same person a no-op, even when two requests race.
    const auto rows = co_await db_->execSqlCoro(
        "WITH inserted AS (INSERT INTO reviews (exchange_id, transfer_id, reviewer_id, reviewee_id, rating, comment) "
        "  VALUES ($1::uuid, $2::uuid, $3::uuid, $4::uuid, $5::int, $6) "
        "  ON CONFLICT (exchange_id, reviewer_id, reviewee_id) DO NOTHING RETURNING *) "
        "SELECT " SC_REVIEW_COLUMNS("i") "FROM inserted i JOIN users u ON u.id = i.reviewer_id",
        review.exchangeId, review.transferId, review.reviewerId, review.revieweeId, review.rating, review.comment);
    if (rows.empty()) co_return std::nullopt;
    co_return toReview(rows[0]);
}

drogon::Task<std::vector<Review>> PostgresReviewRepository::listByReviewer(std::string exchangeId,
                                                                          std::string reviewerId) {
    const auto rows = co_await db_->execSqlCoro(
        "SELECT " SC_REVIEW_COLUMNS("r") "FROM reviews r JOIN users u ON u.id = r.reviewer_id "
        "WHERE r.exchange_id = $1::uuid AND r.reviewer_id = $2::uuid ORDER BY r.created_at",
        exchangeId, reviewerId);
    std::vector<Review> reviews;
    for (const auto& row : rows) reviews.push_back(toReview(row));
    co_return reviews;
}

drogon::Task<std::vector<Review>> PostgresReviewRepository::listAbout(std::string revieweeId, int page,
                                                                     int pageSize) {
    const auto rows = co_await db_->execSqlCoro(
        "SELECT " SC_REVIEW_COLUMNS("r") "FROM reviews r JOIN users u ON u.id = r.reviewer_id "
        "WHERE r.reviewee_id = $1::uuid ORDER BY r.created_at DESC, r.id LIMIT $2::int OFFSET $3::int",
        revieweeId, pageSize, (page - 1) * pageSize);
    std::vector<Review> reviews;
    for (const auto& row : rows) reviews.push_back(toReview(row));
    co_return reviews;
}

drogon::Task<ReviewSummary> PostgresReviewRepository::summaryAbout(std::string revieweeId) {
    const auto rows = co_await db_->execSqlCoro(
        "SELECT count(*) AS total, avg(rating)::float8 AS average FROM reviews WHERE reviewee_id = $1::uuid",
        revieweeId);
    ReviewSummary summary;
    summary.count = rows[0]["total"].as<std::int64_t>();
    if (!rows[0]["average"].isNull()) summary.average = rows[0]["average"].as<double>();
    co_return summary;
}

}  // namespace swapcycle::reviews
