#include "MessagingController.h"

#include <utility>

#include "common/ApiError.h"
#include "common/JsonUtils.h"
#include "middleware/AuthFilter.h"

namespace swapcycle::messaging {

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

}  // namespace

MessagingController::MessagingController(std::shared_ptr<MessagingService> service) : service_(std::move(service)) {}

drogon::Task<HttpResponsePtr> MessagingController::list(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto userId = currentUserId(req);
        const auto paging = common::parsePagination(req);
        const auto page = co_await service_->list(userId, std::move(exchangeId), paging.page, paging.pageSize);
        co_return common::dataResponse(toJson(page, userId));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> MessagingController::send(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto userId = currentUserId(req);
        const auto& json = common::requireObjectBody(req);
        common::TextRule rule;
        rule.maxChars = kMaxMessageChars;
        rule.allowNewlines = true;
        auto body = common::requireString(json, "body", rule);
        const auto message = co_await service_->send(userId, std::move(exchangeId), std::move(body));
        co_return common::dataResponse(toJson(message, userId), drogon::k201Created);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

}  // namespace swapcycle::messaging
