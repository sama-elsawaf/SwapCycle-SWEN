#include "ExchangeController.h"

#include <utility>

#include "common/ApiError.h"
#include "common/JsonUtils.h"
#include "middleware/AuthFilter.h"

namespace swapcycle::exchange {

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

// Deeply nested JSON makes jsoncpp throw; that is bad input, not a server fault.
std::vector<std::string> copyIdsFrom(const HttpRequestPtr& req) {
    const Json::Value* json = nullptr;
    try {
        json = req->getJsonObject().get();
    } catch (const Json::Exception&) {
        json = nullptr;
    }
    if (!json || !json->isObject()) throw ApiError(ErrorCode::ValidationFailed, "Expected a JSON object body.");
    return parseCopyIds(*json);
}

drogon::Task<void> answerCheck(std::shared_ptr<ExchangeService> service, std::string exchangeId, std::string userId,
                               std::function<void(ParticipantCheck)> done) {
    auto result = ParticipantCheck::kError;
    try {
        const bool takesPart = co_await service->isParticipant(std::move(exchangeId), std::move(userId));
        result = takesPart ? ParticipantCheck::kParticipant : ParticipantCheck::kNotParticipant;
    } catch (const std::exception& error) {
        LOG_ERROR << "Participant check failed: " << error.what();
    }
    done(result);
}

}  // namespace

ServiceParticipantChecker::ServiceParticipantChecker(std::shared_ptr<ExchangeService> service)
    : service_(std::move(service)) {}

void ServiceParticipantChecker::check(const std::string& exchangeId, const std::string& userId,
                                      std::function<void(ParticipantCheck)> done) const {
    // Arguments are copied into the coroutine, which outlives this call.
    drogon::async_run([service = service_, exchangeId, userId, done = std::move(done)]() mutable {
        return answerCheck(std::move(service), exchangeId, userId, std::move(done));
    });
}

ExchangeController::ExchangeController(std::shared_ptr<ExchangeService> service) : service_(std::move(service)) {}

drogon::Task<HttpResponsePtr> ExchangeController::list(HttpRequestPtr req) {
    try {
        const auto userId = currentUserId(req);
        const auto state = req->getParameter("state");
        if (!state.empty() && state != "open" && state != "closed") {
            throw ApiError(ErrorCode::ValidationFailed, "state must be open or closed.");
        }
        const auto paging = common::parsePagination(req);
        const auto page = co_await service_->list(userId, state != "closed", paging.page, paging.pageSize);
        co_return common::dataResponse(toJson(page));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> ExchangeController::propose(HttpRequestPtr req) {
    try {
        const auto userId = currentUserId(req);
        const auto view = co_await service_->propose(userId, copyIdsFrom(req));
        co_return common::dataResponse(toJson(view), drogon::k201Created);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> ExchangeController::get(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto view = co_await service_->get(currentUserId(req), std::move(exchangeId));
        co_return common::dataResponse(toJson(view));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> ExchangeController::accept(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto view = co_await service_->accept(currentUserId(req), std::move(exchangeId));
        co_return common::dataResponse(toJson(view));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> ExchangeController::reject(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto view = co_await service_->reject(currentUserId(req), std::move(exchangeId));
        co_return common::dataResponse(toJson(view));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> ExchangeController::withdraw(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto view = co_await service_->withdraw(currentUserId(req), std::move(exchangeId));
        co_return common::dataResponse(toJson(view));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> ExchangeController::revise(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto userId = currentUserId(req);
        const auto view = co_await service_->revise(userId, std::move(exchangeId), copyIdsFrom(req));
        co_return common::dataResponse(toJson(view), drogon::k201Created);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

}  // namespace swapcycle::exchange
