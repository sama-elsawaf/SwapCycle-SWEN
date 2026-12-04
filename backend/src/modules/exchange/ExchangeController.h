#pragma once

// HTTP endpoints for the exchange module: /api/exchanges/*. Routes with an id
// also pass ParticipantFilter, so outsiders get the same 404 as a missing one.

#include <drogon/HttpController.h>

#include <memory>
#include <string>

#include "ExchangeService.h"
#include "middleware/ParticipantFilter.h"

#ifndef SWAPCYCLE_UUID_RE
#define SWAPCYCLE_UUID_RE "[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}"
#endif

namespace swapcycle::exchange {

// Lets ParticipantFilter ask this module who takes part in an exchange.
class ServiceParticipantChecker final : public ExchangeParticipantChecker {
public:
    explicit ServiceParticipantChecker(std::shared_ptr<ExchangeService> service);
    void check(const std::string& exchangeId, const std::string& userId,
               std::function<void(ParticipantCheck)> done) const override;

private:
    std::shared_ptr<ExchangeService> service_;
};

class ExchangeController final : public drogon::HttpController<ExchangeController, false> {
public:
    explicit ExchangeController(std::shared_ptr<ExchangeService> service);

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ExchangeController::list, "/api/exchanges", drogon::Get, "AuthFilter");
    ADD_METHOD_TO(ExchangeController::propose, "/api/exchanges", drogon::Post, "AuthFilter");
    ADD_METHOD_VIA_REGEX(ExchangeController::get, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")", drogon::Get,
                         "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(ExchangeController::accept, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/accept", drogon::Post,
                         "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(ExchangeController::reject, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/reject", drogon::Post,
                         "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(ExchangeController::withdraw, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/withdraw",
                         drogon::Post, "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(ExchangeController::revise, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/revise", drogon::Post,
                         "AuthFilter", "ParticipantFilter");
    METHOD_LIST_END

    drogon::Task<drogon::HttpResponsePtr> list(drogon::HttpRequestPtr req);
    drogon::Task<drogon::HttpResponsePtr> propose(drogon::HttpRequestPtr req);
    drogon::Task<drogon::HttpResponsePtr> get(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> accept(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> reject(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> withdraw(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> revise(drogon::HttpRequestPtr req, std::string exchangeId);

private:
    std::shared_ptr<ExchangeService> service_;
};

}  // namespace swapcycle::exchange
