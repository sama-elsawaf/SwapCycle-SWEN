#pragma once

// HTTP endpoints for the exchange chat:
//   GET  /api/exchanges/<id>/messages   newest first, paginated
//   POST /api/exchanges/<id>/messages   { "body": "..." }
// Both pass AuthFilter and ParticipantFilter, so outsiders get the same 404 as
// a missing exchange.

#include <drogon/HttpController.h>

#include <memory>
#include <string>

#include "MessagingService.h"

#ifndef SWAPCYCLE_UUID_RE
#define SWAPCYCLE_UUID_RE "[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}"
#endif

namespace swapcycle::messaging {

class MessagingController final : public drogon::HttpController<MessagingController, false> {
public:
    explicit MessagingController(std::shared_ptr<MessagingService> service);

    METHOD_LIST_BEGIN
    ADD_METHOD_VIA_REGEX(MessagingController::list, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/messages", drogon::Get,
                         "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(MessagingController::send, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/messages", drogon::Post,
                         "AuthFilter", "ParticipantFilter");
    METHOD_LIST_END

    drogon::Task<drogon::HttpResponsePtr> list(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> send(drogon::HttpRequestPtr req, std::string exchangeId);

private:
    std::shared_ptr<MessagingService> service_;
};

}  // namespace swapcycle::messaging
