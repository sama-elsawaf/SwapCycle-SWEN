#include "DisputeController.h"

#include <algorithm>
#include <cctype>
#include <utility>

#include "common/ApiError.h"
#include "common/JsonUtils.h"
#include "middleware/AuthFilter.h"

namespace swapcycle::disputes {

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

Viewer readerView(const HttpRequestPtr& req) { return Viewer{currentUserId(req), false}; }
Viewer moderatorView(const HttpRequestPtr& req) { return Viewer{currentUserId(req), true}; }

// Ids in the path may be upper-case; the database returns lower-case.
std::string lowered(std::string id) {
    std::transform(id.begin(), id.end(), id.begin(), [](unsigned char c) { return std::tolower(c); });
    return id;
}

common::TextRule longText(std::size_t minChars) {
    common::TextRule rule;
    rule.minChars = minChars;
    rule.maxChars = kMaxTextChars;
    rule.allowNewlines = true;
    return rule;
}

// Evidence is served only through these routes, after the access checks, and never cached by shared caches.
HttpResponsePtr fileResponse(const EvidenceFile& file) {
    const auto type = file.contentType == "image/png" ? drogon::CT_IMAGE_PNG : drogon::CT_IMAGE_JPG;
    auto resp = drogon::HttpResponse::newFileResponse(file.path, "", type);
    resp->addHeader("Cache-Control", "private, no-store");
    resp->addHeader("X-Content-Type-Options", "nosniff");
    return resp;
}

}  // namespace

DisputeController::DisputeController(std::shared_ptr<DisputeService> service) : service_(std::move(service)) {}

// ---- readers ---------------------------------------------------------------

drogon::Task<HttpResponsePtr> DisputeController::list(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto viewer = readerView(req);
        const auto disputes = co_await service_->listForExchange(viewer.userId, lowered(std::move(exchangeId)));
        Json::Value items(Json::arrayValue);
        for (const auto& dispute : disputes) items.append(toJson(dispute, viewer));
        co_return common::dataResponse(items);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> DisputeController::report(HttpRequestPtr req, std::string exchangeId) {
    try {
        const auto viewer = readerView(req);
        const auto& json = common::requireObjectBody(req);
        auto transferId = lowered(common::requireString(json, "transferId", common::TextRule{36, 36, true, false}));
        auto problem = common::requireString(json, "kind", common::TextRule{20, 1, true, false});
        auto description = common::requireString(json, "description", longText(kMinDescriptionChars));
        const auto detail = co_await service_->report(viewer.userId, lowered(std::move(exchangeId)),
                                                      std::move(transferId), std::move(problem),
                                                      std::move(description));
        co_return common::dataResponse(toJson(detail, viewer), drogon::k201Created);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> DisputeController::get(HttpRequestPtr req, std::string exchangeId,
                                                     std::string disputeId) {
    try {
        const auto viewer = readerView(req);
        const auto detail =
            co_await service_->getForReader(viewer.userId, lowered(std::move(exchangeId)), lowered(std::move(disputeId)));
        co_return common::dataResponse(toJson(detail, viewer));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> DisputeController::addStatement(HttpRequestPtr req, std::string exchangeId,
                                                              std::string disputeId) {
    try {
        const auto viewer = readerView(req);
        const auto& json = common::requireObjectBody(req);
        auto note = common::requireString(json, "note", longText(1));
        const auto detail = co_await service_->addStatement(viewer.userId, lowered(std::move(exchangeId)),
                                                            lowered(std::move(disputeId)), std::move(note));
        co_return common::dataResponse(toJson(detail, viewer), drogon::k201Created);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> DisputeController::addEvidence(HttpRequestPtr req, std::string exchangeId,
                                                             std::string disputeId) {
    try {
        const auto viewer = readerView(req);
        drogon::MultiPartParser parser;
        if (parser.parse(req) != 0 || parser.getFiles().size() != 1 || parser.getFiles()[0].getItemName() != "file") {
            throw ApiError(ErrorCode::ValidationFailed, "Send exactly one photo in the 'file' field.");
        }
        std::string bytes(parser.getFiles()[0].fileContent());
        const auto added = co_await service_->addEvidence(viewer.userId, lowered(std::move(exchangeId)),
                                                          lowered(std::move(disputeId)), std::move(bytes));
        co_return common::dataResponse(toJson(added, viewer), drogon::k201Created);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> DisputeController::evidence(HttpRequestPtr req, std::string exchangeId,
                                                          std::string disputeId, std::string evidenceId) {
    try {
        const auto viewer = readerView(req);
        const auto file =
            co_await service_->evidenceForReader(viewer.userId, lowered(std::move(exchangeId)),
                                                 lowered(std::move(disputeId)), lowered(std::move(evidenceId)));
        co_return fileResponse(file);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

// ---- moderators ------------------------------------------------------------

drogon::Task<HttpResponsePtr> DisputeController::queue(HttpRequestPtr req) {
    try {
        const auto viewer = moderatorView(req);
        const auto paging = common::parsePagination(req);
        auto status = req->getParameter("status");
        const auto page = co_await service_->queue(std::move(status), paging.page, paging.pageSize);
        co_return common::dataResponse(toJson(page, viewer));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> DisputeController::moderatorGet(HttpRequestPtr req, std::string disputeId) {
    try {
        const auto viewer = moderatorView(req);
        const auto detail = co_await service_->getForModerator(lowered(std::move(disputeId)));
        co_return common::dataResponse(toJson(detail, viewer));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> DisputeController::startReview(HttpRequestPtr req, std::string disputeId) {
    try {
        const auto viewer = moderatorView(req);
        const auto detail = co_await service_->startReview(viewer.userId, lowered(std::move(disputeId)));
        co_return common::dataResponse(toJson(detail, viewer));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> DisputeController::resolve(HttpRequestPtr req, std::string disputeId) {
    try {
        const auto viewer = moderatorView(req);
        const auto& json = common::requireObjectBody(req);
        auto outcome = common::requireString(json, "outcome", common::TextRule{20, 1, true, false});
        auto resolution = common::requireString(json, "resolution", longText(kMinDescriptionChars));
        const auto detail = co_await service_->close(viewer.userId, lowered(std::move(disputeId)), std::move(outcome),
                                                     std::move(resolution));
        co_return common::dataResponse(toJson(detail, viewer));
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

drogon::Task<HttpResponsePtr> DisputeController::moderatorEvidence(HttpRequestPtr req, std::string disputeId,
                                                                   std::string evidenceId) {
    try {
        moderatorView(req);
        const auto file =
            co_await service_->evidenceForModerator(lowered(std::move(disputeId)), lowered(std::move(evidenceId)));
        co_return fileResponse(file);
    } catch (const std::exception& error) {
        co_return common::errorResponse(error);
    }
}

}  // namespace swapcycle::disputes
