#pragma once

// HTTP endpoints for arranging and confirming a handover.
//
//   GET   /api/meeting-points                                              campus meeting points
//   GET   /api/exchanges/{id}/meeting                                      place, times and votes
//   PATCH /api/exchanges/{id}/meeting                                      choose the meeting point
//   POST  /api/exchanges/{id}/meeting/times                                propose a time
//   POST  /api/exchanges/{id}/meeting/times/{optionId}/vote                vote for a time
//   GET   /api/exchanges/{id}/handover                                     status of every transfer
//   POST  /api/exchanges/{id}/handover/transfers/{transferId}/code         giver: get the one-time code
//   POST  /api/exchanges/{id}/handover/transfers/{transferId}/confirm      receiver: enter the code
//
// Everything under /api/exchanges/{id} goes through AuthFilter and then
// ParticipantFilter, so only the readers in that exchange can reach it.

#include <drogon/HttpController.h>

#include <memory>
#include <string>

#include "HandoverService.h"
#include "TransferService.h"

#ifndef SWAPCYCLE_UUID_RE
#define SWAPCYCLE_UUID_RE "[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}"
#endif

namespace swapcycle::handover {

class HandoverController final : public drogon::HttpController<HandoverController, false> {
public:
    HandoverController(std::shared_ptr<HandoverService> meetings, std::shared_ptr<TransferService> transfers);

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(HandoverController::meetingPoints, "/api/meeting-points", drogon::Get, "AuthFilter");
    ADD_METHOD_VIA_REGEX(HandoverController::getMeeting, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/meeting",
                         drogon::Get, "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(HandoverController::chooseMeetingPoint, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/meeting",
                         drogon::Patch, "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(HandoverController::proposeTime, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/meeting/times",
                         drogon::Post, "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(HandoverController::vote,
                         "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/meeting/times/(" SWAPCYCLE_UUID_RE ")/vote",
                         drogon::Post, "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(HandoverController::status, "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/handover", drogon::Get,
                         "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(HandoverController::issueCode,
                         "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/handover/transfers/(" SWAPCYCLE_UUID_RE ")/code",
                         drogon::Post, "AuthFilter", "ParticipantFilter");
    ADD_METHOD_VIA_REGEX(HandoverController::confirm,
                         "/api/exchanges/(" SWAPCYCLE_UUID_RE ")/handover/transfers/(" SWAPCYCLE_UUID_RE ")/confirm",
                         drogon::Post, "AuthFilter", "ParticipantFilter");
    METHOD_LIST_END

    drogon::Task<drogon::HttpResponsePtr> meetingPoints(drogon::HttpRequestPtr req);
    drogon::Task<drogon::HttpResponsePtr> getMeeting(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> chooseMeetingPoint(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> proposeTime(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> vote(drogon::HttpRequestPtr req, std::string exchangeId,
                                               std::string optionId);
    drogon::Task<drogon::HttpResponsePtr> status(drogon::HttpRequestPtr req, std::string exchangeId);
    drogon::Task<drogon::HttpResponsePtr> issueCode(drogon::HttpRequestPtr req, std::string exchangeId,
                                                    std::string transferId);
    drogon::Task<drogon::HttpResponsePtr> confirm(drogon::HttpRequestPtr req, std::string exchangeId,
                                                  std::string transferId);

private:
    std::shared_ptr<HandoverService> meetings_;
    std::shared_ptr<TransferService> transfers_;
};

}  // namespace swapcycle::handover
