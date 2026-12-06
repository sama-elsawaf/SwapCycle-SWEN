#pragma once

// HTTP endpoints for the reviews module:
//   GET  /api/exchanges/<id>/reviews   who you can review in this exchange, and your reviews
//   POST /api/exchanges/<id>/reviews   { "transferId": "...", "rating": 1-5, "comment": "..." }
//   GET  /api/users/<id>/reviews       reviews about a reader, newest first, with the average
// The exchange routes pass AuthFilter and ParticipantFilter, so outsiders get
// the same 404 as a missing exchange.

#include <drogon/HttpController.h>

#include <memory>
#include <string>

#include "ReviewService.h"

#ifndef SWAPCYCLE_UUID_RE
#define SWAPCYCLE_UUID_RE "[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}"
#endif

namespace swapcycle::reviews {

class ReviewController final : public drogon::HttpController<ReviewController, false> {
public:
    explicit ReviewController(std::shared_ptr<ReviewService> service);

    METHOD_LIST_BEGIN
    ADD_METHOD_VIA_REGEX(ReviewController::forExchange, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/reviews", drogon::Get,
                         "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(ReviewController::leave, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/reviews", drogon::Post,
                         "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(ReviewController::aboutReader, "/api/users/(" SWAPCYCLE_UUID_RE ")/reviews", drogon::Get,
                         "AuthFilter");
    METHOD_LIST_END

    drogon::Task<drogon::HttpResponsePtr> forExchange(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> leave(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> aboutReader(drogon::HttpRequestPtr req, std::string readerId);

private:
    std::shared_ptr<ReviewService> service_;
};

}  // namespace swapcycle::reviews
