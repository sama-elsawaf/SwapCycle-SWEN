#pragma once

// Data types for the reviews module: a rating (1 to 5) and an optional comment
// that one reader leaves about another after a swap. Table: migration 015.

#include <json/value.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace swapcycle::reviews {

inline constexpr int kMinRating = 1;
inline constexpr int kMaxRating = 5;
// Same limit as the CHECK on reviews.comment (migration 015).
inline constexpr std::size_t kMaxCommentChars = 500;

struct NewReview {
    std::string exchangeId;
    std::string transferId;  // The completed handover between the two readers.
    std::string reviewerId;
    std::string revieweeId;
    int rating = 0;
    std::string comment;
};

struct Review {
    std::string id;
    std::string exchangeId;
    std::string reviewerId;
    std::string reviewerName;
    std::string revieweeId;
    int rating = 0;
    std::string comment;
    std::string createdAt;  // ISO-8601 UTC.
};

// Someone the reader swapped with in one exchange.
struct ReviewTarget {
    std::string transferId;  // Identifies the person to the browser without sending their id.
    std::string readerId;    // Used by the service only; never sent.
    std::string readerName;
    std::vector<std::string> bookTitles;  // Books that passed between the two of them.
    bool handedOver = false;              // At least one of those books changed hands.
    std::optional<Review> myReview;       // Set once the reader has reviewed this person.
};

struct ExchangeReviews {
    std::string exchangeId;
    std::vector<ReviewTarget> targets;
};

struct ReaderReviews {
    std::vector<Review> items;  // Newest first.
    int page = 1;
    int pageSize = 20;
    std::int64_t total = 0;
    std::optional<double> averageRating;  // None while the reader has no reviews.
};

// Reviews are shown with the reviewer's display name only, never user or exchange ids.
Json::Value toJson(const Review& review);
Json::Value toJson(const ReviewTarget& target);
Json::Value toJson(const ExchangeReviews& reviews);
Json::Value toJson(const ReaderReviews& reviews);

}  // namespace swapcycle::reviews
