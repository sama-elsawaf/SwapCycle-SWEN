#include "ReviewController.h"

#include <algorithm>
#include <cctype>
#include <utility>

#include "common/ApiError.h"
#include "common/JsonUtils.h"
#include "middleware/AuthFilter.h"

namespace swapcycle::reviews {

namespace {

using common::ApiError;
using common::ErrorCode;
using drogon::HttpRequestPtr;
using drogon::HttpResponsePtr;

// Set by AuthFilter after it verifies the session cookie.
std::string currentUserId(const HttpRequestPtr& req) {
    const auto& attributes = req->attributes();
    if (!attributes->find(kAuthUserIdKey)) throw ApiError(ErrorCode::Unauthorized, "Please log in.");
    return attributes->get<std::string>(kAuthUserIdKey);
}

// Ids in the path may be upper-case; the database returns lower-case.
std::string lowered(std::string id) {
    std::transform(id.begin(), id.end(), id.begin(), [](unsigned char c) { return std::tolower(c); });
    return id;
}

}  // namespace

ReviewController::ReviewController(std::shared_ptr<ReviewService> service) : service_(std::move(service)) {}

drogon::Task<HttpResponsePtr> ReviewController::forExchange(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto userId = currentUserId(req);
        const auto reviews = co_await service_->forExchange(userId, lowered(std::move(exchangeId)));
        co_return common::dataResponse(toJson(reviews));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> ReviewController::leave(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto userId = currentUserId(req);
        const auto& json = common::requireObjectBody(req);
        auto transferId = lowered(common::requireString(json, "transferId", common::TextRule{36, 36, true, false}));
        const auto rating = static_cast<int>(common::requireInt(json, "rating", kMinRating, kMaxRating));
        common::TextRule commentRule;
        commentRule.maxChars = kMaxCommentChars;
        commentRule.minChars = 0;
        commentRule.allowNewlines = true;
        auto comment = common::optionalString(json, "comment", commentRule).value_or("");
        const auto review = co_await service_->leave(userId, lowered(std::move(exchangeId)), std::move(transferId),
                                                     rating, std::move(comment));
        co_return common::dataResponse(toJson(review), drogon::k201Created);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> ReviewController::aboutReader(HttpRequestPtr req, std::string readerId) {
    try {
        currentUserId(req);
        const auto paging = common::parsePagination(req);
        const auto reviews = co_await service_->aboutReader(lowered(std::move(readerId)), paging.page, paging.pageSize);
        co_return common::dataResponse(toJson(reviews));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

}  // namespace swapcycle::reviews
