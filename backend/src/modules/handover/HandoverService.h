#pragma once

// Business rules for arranging a handover: choosing a public campus meeting
// point and agreeing a time with a poll. Only readers who give or receive a
// book in the exchange can see or change anything (anyone else gets the same
// "not found" as for a missing exchange).
//
// The meeting is confirmed automatically, as soon as a meeting point is chosen
// and one proposed time has a vote from every participant.

#include <drogon/utils/coroutine.h>

#include <ctime>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "HandoverRepository.h"
#include "HandoverTypes.h"

namespace swapcycle::handover {

class HandoverService {
public:
    using Clock = std::function<std::time_t()>;

    explicit HandoverService(std::shared_ptr<HandoverRepository> repository,
                             Clock clock = [] { return std::time(nullptr); });

    drogon::Task<std::vector<MeetingPoint>> meetingPoints();
    drogon::Task<Meeting> meetingFor(std::string userId, std::string exchangeId);
    drogon::Task<Meeting> chooseMeetingPoint(std::string userId, std::string exchangeId, int meetingPointId);
    // startsAt is "YYYY-MM-DDTHH:MM:SSZ", in the future and within the next 60 days.
    drogon::Task<Meeting> proposeTime(std::string userId, std::string exchangeId, std::string startsAt);
    drogon::Task<Meeting> vote(std::string userId, std::string exchangeId, std::string optionId);

private:
    drogon::Task<void> requireParticipant(const std::string& userId, const std::string& exchangeId);
    drogon::Task<Meeting> confirmIfAgreed(const std::string& exchangeId);

    std::shared_ptr<HandoverRepository> repository_;
    Clock clock_;
};

}  // namespace swapcycle::handover
