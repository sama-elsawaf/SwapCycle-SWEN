#include "NotificationController.h"

#include <utility>

#include "common/ApiError.h"
#include "common/JsonUtils.h"
#include "middleware/AuthFilter.h"

namespace swapcycle::notifications {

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

NotificationController::NotificationController(std::shared_ptr<NotificationService> service)
    : service_(std::move(service)) {}

drogon::Task<HttpResponsePtr> NotificationController::list(HttpRequestPtr req) {
    try {
        const auto userId = currentUserId(req);
        const auto unread = req->getParameter("unread");
        if (!unread.empty() && unread != "true" && unread != "false") {
            throw ApiError(ErrorCode::ValidationFailed, "unread must be true or false.");
        }
        const auto paging = common::parsePagination(req);
        const auto page = co_await service_->list(userId, unread == "true", paging.page, paging.pageSize);
        co_return common::dataResponse(toJson(page));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> NotificationController::unreadCount(HttpRequestPtr req) {
    try {
        const auto count = co_await service_->unreadCount(currentUserId(req));
        Json::Value json(Json::objectValue);
        json["count"] = static_cast<Json::Int64>(count);
        co_return common::dataResponse(json);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> NotificationController::markAllRead(HttpRequestPtr req) {
    try {
        const auto updated = co_await service_->markAllRead(currentUserId(req));
        Json::Value json(Json::objectValue);
        json["updated"] = static_cast<Json::Int64>(updated);
        co_return common::dataResponse(json);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> NotificationController::markRead(HttpRequestPtr req, std::string notificationId) {
    try {
        co_await service_->markRead(currentUserId(req), std::move(notificationId));
        auto response = drogon::HttpResponse::newHttpResponse();
        response->setStatusCode(drogon::k204NoContent);
        co_return response;
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

}  // namespace swapcycle::notifications
