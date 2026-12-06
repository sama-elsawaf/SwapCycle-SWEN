#pragma once

// HTTP endpoints for the disputes module.
//
// Readers in the exchange (AuthFilter + ParticipantFilter; outsiders get 404):
//   GET  /api/exchanges/<id>/disputes                         problem reports for the exchange
//   POST /api/exchanges/<id>/disputes                         { transferId, kind, description }
//   GET  /api/exchanges/<id>/disputes/<did>                   one report, its timeline and the agreed condition
//   POST /api/exchanges/<id>/disputes/<did>/statements        { note }
//   POST /api/exchanges/<id>/disputes/<did>/evidence          multipart, one JPEG/PNG in the "file" field
//   GET  /api/exchanges/<id>/disputes/<did>/evidence/<eid>    the photo
// Moderators (AuthFilter + RoleFilter; others get 403):
//   GET  /api/moderation/disputes?status=&page=&pageSize=     the queue, oldest first
//   GET  /api/moderation/disputes/<did>
//   POST /api/moderation/disputes/<did>/review                take it into review
//   POST /api/moderation/disputes/<did>/resolve               { outcome: RESOLVED|DISMISSED, resolution }
//   GET  /api/moderation/disputes/<did>/evidence/<eid>

#include <drogon/HttpController.h>

#include <memory>
#include <string>

#include "DisputeService.h"

#ifndef SWAPCYCLE_UUID_RE
#define SWAPCYCLE_UUID_RE "[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}"
#endif

#define SC_DISPUTES "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/disputes"
#define SC_MODERATION "/api/moderation/disputes"

namespace swapcycle::disputes {

class DisputeController final : public drogon::HttpController<DisputeController, false> {
public:
    explicit DisputeController(std::shared_ptr<DisputeService> service);

    METHOD_LIST_BEGIN
    ADD_METHOD_VIA_REGEX(DisputeController::list, SC_DISPUTES, drogon::Get, "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(DisputeController::report, SC_DISPUTES, drogon::Post, "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(DisputeController::get, SC_DISPUTES "/(" SWAPCYCLE_UUID_RE ")", drogon::Get, "AuthFilter",
                         "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(DisputeController::addStatement, SC_DISPUTES "/(" SWAPCYCLE_UUID_RE ")/statements",
                         drogon::Post, "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(DisputeController::addEvidence, SC_DISPUTES "/(" SWAPCYCLE_UUID_RE ")/evidence", drogon::Post,
                         "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(DisputeController::evidence,
                         SC_DISPUTES "/(" SWAPCYCLE_UUID_RE ")/evidence/(" SWAPCYCLE_UUID_RE ")", drogon::Get,
                         "AuthFilter", "ParticipantFilter");

    ADD_METHOD_VIA_REGEX(DisputeController::queue, SC_MODERATION, drogon::Get, "AuthFilter", "RoleFilter");
    ADD_METHOD_VIA_REGEX(DisputeController::moderatorGet, SC_MODERATION "/(" SWAPCYCLE_UUID_RE ")", drogon::Get,
                         "AuthFilter", "RoleFilter");
    ADD_METHOD_VIA_REGEX(DisputeController::startReview, SC_MODERATION "/(" SWAPCYCLE_UUID_RE ")/review", drogon::Post,
                         "AuthFilter", "RoleFilter");
    ADD_METHOD_VIA_REGEX(DisputeController::resolve, SC_MODERATION "/(" SWAPCYCLE_UUID_RE ")/resolve", drogon::Post,
                         "AuthFilter", "RoleFilter");
    ADD_METHOD_VIA_REGEX(DisputeController::moderatorEvidence,
                         SC_MODERATION "/(" SWAPCYCLE_UUID_RE ")/evidence/(" SWAPCYCLE_UUID_RE ")", drogon::Get,
                         "AuthFilter", "RoleFilter");
    METHOD_LIST_END

    drogon::Task<drogon::HttpResponsePtr> list(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> report(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> get(drogon::HttpRequestPtr req, std::string exchangeId,
                                              std::string disputeId);
    drogon::Task<drogon::HttpResponsePtr> addStatement(drogon::HttpRequestPtr req, std::string exchangeId,
                                                       std::string disputeId);
    drogon::Task<drogon::HttpResponsePtr> addEvidence(drogon::HttpRequestPtr req, std::string exchangeId,
                                                      std::string disputeId);
    drogon::Task<drogon::HttpResponsePtr> evidence(drogon::HttpRequestPtr req, std::string exchangeId,
                                                   std::string disputeId, std::string evidenceId);

    drogon::Task<drogon::HttpResponsePtr> queue(drogon::HttpRequestPtr req);
    drogon::Task<drogon::HttpResponsePtr> moderatorGet(drogon::HttpRequestPtr req, std::string disputeId);
    drogon::Task<drogon::HttpResponsePtr> startReview(drogon::HttpRequestPtr req, std::string disputeId);
    drogon::Task<drogon::HttpResponsePtr> resolve(drogon::HttpRequestPtr req, std::string disputeId);
    drogon::Task<drogon::HttpResponsePtr> moderatorEvidence(drogon::HttpRequestPtr req, std::string disputeId,
                                                            std::string evidenceId);

private:
    std::shared_ptr<DisputeService> service_;
};

}  // namespace swapcycle::disputes

#undef SC_DISPUTES
#undef SC_MODERATION
