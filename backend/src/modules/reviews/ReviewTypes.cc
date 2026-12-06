#include "ReviewTypes.h"

#include <cmath>

namespace swapcycle::reviews {

Json::Value toJson(const Review& review) {
    Json::Value json;
    json["id"] = review.id;
    json["rating"] = review.rating;
    json["comment"] = review.comment;
    json["reviewerName"] = review.reviewerName;
    json["createdAt"] = review.createdAt;
    return json;
}

Json::Value toJson(const ReviewTarget& target) {
    Json::Value json;
    json["transferId"] = target.transferId;
    json["readerName"] = target.readerName;
    json["bookTitles"] = Json::Value(Json::arrayValue);
    for (const auto& title : target.bookTitles) json["bookTitles"].append(title);
    json["canReview"] = target.handedOver && !target.myReview;
    json["handedOver"] = target.handedOver;
    json["myReview"] = target.myReview ? toJson(*target.myReview) : Json::Value(Json::nullValue);
    return json;
}

Json::Value toJson(const ExchangeReviews& reviews) {
    Json::Value json;
    json["targets"] = Json::Value(Json::arrayValue);
    for (const auto& target : reviews.targets) json["targets"].append(toJson(target));
    return json;
}

Json::Value toJson(const ReaderReviews& reviews) {
    Json::Value json;
    json["items"] = Json::Value(Json::arrayValue);
    for (const auto& review : reviews.items) json["items"].append(toJson(review));
    json["page"] = reviews.page;
    json["pageSize"] = reviews.pageSize;
    json["total"] = static_cast<Json::Int64>(reviews.total);
    // One decimal place, e.g. 4.3.
    json["averageRating"] = reviews.averageRating ? Json::Value(std::round(*reviews.averageRating * 10.0) / 10.0)
                                                  : Json::Value(Json::nullValue);
    return json;
}

}  // namespace swapcycle::reviews
