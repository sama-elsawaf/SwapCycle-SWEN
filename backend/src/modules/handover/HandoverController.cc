#include "HandoverController.h"

#include <utility>

#include "common/ApiError.h"
#include "common/JsonUtils.h"
#include "middleware/AuthFilter.h"

namespace swapcycle::handover {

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

HandoverController::HandoverController(std::shared_ptr<HandoverService> meetings,
                                       std::shared_ptr<TransferService> transfers)
    : meetings_(std::move(meetings)), transfers_(std::move(transfers)) {}

drogon::Task<HttpResponsePtr> HandoverController::meetingPoints(HttpRequestPtr req) {
    try {
        currentUserId(req);
        const auto points = co_await meetings_->meetingPoints();
        Json::Value items(Json::arrayValue);
        for (const auto& point : points) items.append(toJson(point));
        co_return common::dataResponse(items);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> HandoverController::getMeeting(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto userId = currentUserId(req);
        const auto meeting = co_await meetings_->meetingFor(userId, std::move(exchangeId));
        co_return common::dataResponse(toJson(meeting, userId));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> HandoverController::chooseMeetingPoint(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto userId = currentUserId(req);
        const auto& body = common::requireObjectBody(req);
        const auto pointId = static_cast<int>(common::requireInt(body, "meetingPointId", 1, 1000000));
        const auto meeting = co_await meetings_->chooseMeetingPoint(userId, std::move(exchangeId), pointId);
        co_return common::dataResponse(toJson(meeting, userId));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> HandoverController::proposeTime(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto userId = currentUserId(req);
        const auto& body = common::requireObjectBody(req);
        common::TextRule rule;
        rule.minChars = 1;
        rule.maxChars = 40;
        const auto startsAt = common::requireString(body, "startsAt", rule);
        const auto meeting = co_await meetings_->proposeTime(userId, std::move(exchangeId), startsAt);
        co_return common::dataResponse(toJson(meeting, userId), drogon::k201Created);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> HandoverController::vote(HttpRequestPtr req, std::string exchangeId,
                                                       std::string optionId) {
    try {
        const auto userId = currentUserId(req);
        const auto meeting = co_await meetings_->vote(userId, std::move(exchangeId), std::move(optionId));
        co_return common::dataResponse(toJson(meeting, userId));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> HandoverController::status(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto userId = currentUserId(req);
        const auto handover = co_await transfers_->statusFor(userId, std::move(exchangeId));
        co_return common::dataResponse(toJson(handover, userId));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> HandoverController::issueCode(HttpRequestPtr req, std::string exchangeId,
                                                            std::string transferId) {
    try {
        const auto userId = currentUserId(req);
        const auto issued = co_await transfers_->issueCode(userId, std::move(exchangeId), std::move(transferId));
        auto resp = common::dataResponse(toJson(issued), drogon::k201Created);
        resp->addHeader("Cache-Control", "no-store");  // The code is shown once.
        co_return resp;
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> HandoverController::confirm(HttpRequestPtr req, std::string exchangeId,
                                                          std::string transferId) {
    try {
        const auto userId = currentUserId(req);
        const auto& body = common::requireObjectBody(req);
        common::TextRule rule;
        rule.maxChars = 20;
        const auto code = common::requireString(body, "code", rule);
        const auto handover =
            co_await transfers_->confirm(userId, std::move(exchangeId), std::move(transferId), code);
        co_return common::dataResponse(toJson(handover, userId));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

}  // namespace swapcycle::handover
