#include "HandoverService.h"

#include <algorithm>
#include <cctype>
#include <optional>
#include <utility>

#include "common/ApiError.h"

namespace swapcycle::handover {

namespace {

using common::ApiError;
using common::ErrorCode;

constexpr int kMaxDaysAhead = 60;

[[noreturn]] void notFound() {
    // Same answer for "no such exchange" and "not your exchange".
    throw ApiError(ErrorCode::NotFound, "Exchange not found.");
}

// Strictly "YYYY-MM-DDTHH:MM:SSZ". Returns the time, or nothing if the text is
// in any other shape or is not a real date.
std::optional<std::time_t> parseUtcTime(const std::string& text) {
    if (text.size() != 20 || text[4] != '-' || text[7] != '-' || text[10] != 'T' || text[13] != ':' ||
        text[16] != ':' || text[19] != 'Z') {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < 19; ++i) {
        if (i == 4 || i == 7 || i == 10 || i == 13 || i == 16) continue;
        if (!std::isdigit(static_cast<unsigned char>(text[i]))) return std::nullopt;
    }
    std::tm parts{};
    parts.tm_year = std::stoi(text.substr(0, 4)) - 1900;
    parts.tm_mon = std::stoi(text.substr(5, 2)) - 1;
    parts.tm_mday = std::stoi(text.substr(8, 2));
    parts.tm_hour = std::stoi(text.substr(11, 2));
    parts.tm_min = std::stoi(text.substr(14, 2));
    parts.tm_sec = std::stoi(text.substr(17, 2));
    const std::time_t time = timegm(&parts);
    // timegm quietly turns 31 February into 3 March; reject anything it changed.
    std::tm back{};
    gmtime_r(&time, &back);
    if (back.tm_year != parts.tm_year || back.tm_mon != parts.tm_mon || back.tm_mday != parts.tm_mday ||
        back.tm_hour != parts.tm_hour || back.tm_min != parts.tm_min || back.tm_sec != parts.tm_sec) {
        return std::nullopt;
    }
    return time;
}

// The earliest proposed time that every participant has voted for, once a place is chosen.
std::optional<std::string> agreedTime(const Meeting& meeting) {
    if (!meeting.point || meeting.confirmedAt || meeting.participantIds.empty()) return std::nullopt;
    for (const auto& option : meeting.options) {  // Already in time order.
        const bool everyone = std::all_of(meeting.participantIds.begin(), meeting.participantIds.end(),
                                          [&](const std::string& person) {
                                              return std::find(option.voterIds.begin(), option.voterIds.end(),
                                                               person) != option.voterIds.end();
                                          });
        if (everyone) return option.startsAt;
    }
    return std::nullopt;
}

}  // namespace

HandoverService::HandoverService(std::shared_ptr<HandoverRepository> repository, Clock clock)
    : repository_(std::move(repository)), clock_(std::move(clock)) {}

drogon::Task<void> HandoverService::requireParticipant(const std::string& userId, const std::string& exchangeId) {
    if (!co_await repository_->isParticipant(exchangeId, userId)) notFound();
}

drogon::Task<Meeting> HandoverService::confirmIfAgreed(const std::string& exchangeId) {
    auto meeting = co_await repository_->getMeeting(exchangeId);
    const auto time = agreedTime(meeting);
    if (!time) co_return meeting;
    co_await repository_->confirmMeeting(exchangeId, *time);
    co_return co_await repository_->getMeeting(exchangeId);
}

drogon::Task<std::vector<MeetingPoint>> HandoverService::meetingPoints() {
    co_return co_await repository_->listMeetingPoints();
}

drogon::Task<Meeting> HandoverService::meetingFor(std::string userId, std::string exchangeId) {
    co_await requireParticipant(userId, exchangeId);
    co_return co_await repository_->getMeeting(exchangeId);
}

drogon::Task<Meeting> HandoverService::chooseMeetingPoint(std::string userId, std::string exchangeId,
                                                          int meetingPointId) {
    co_await requireParticipant(userId, exchangeId);
    const auto current = co_await repository_->getMeeting(exchangeId);
    if (current.confirmedAt) throw ApiError(ErrorCode::Conflict, "The meeting is already confirmed.");
    if (!co_await repository_->findMeetingPoint(meetingPointId)) {
        throw ApiError(ErrorCode::ValidationFailed, "Choose one of the listed meeting points.");
    }
    co_await repository_->setMeetingPoint(exchangeId, meetingPointId);
    co_return co_await confirmIfAgreed(exchangeId);
}

drogon::Task<Meeting> HandoverService::proposeTime(std::string userId, std::string exchangeId,
                                                   std::string startsAt) {
    co_await requireParticipant(userId, exchangeId);
    const auto time = parseUtcTime(startsAt);
    if (!time) throw ApiError(ErrorCode::ValidationFailed, "Enter the time as YYYY-MM-DDTHH:MM:SSZ.");
    const auto now = clock_();
    if (*time <= now) throw ApiError(ErrorCode::ValidationFailed, "Choose a time in the future.");
    if (*time > now + static_cast<std::time_t>(kMaxDaysAhead) * 24 * 60 * 60) {
        throw ApiError(ErrorCode::ValidationFailed, "Choose a time within the next 60 days.");
    }

    const auto current = co_await repository_->getMeeting(exchangeId);
    if (current.confirmedAt) throw ApiError(ErrorCode::Conflict, "The meeting is already confirmed.");
    if (static_cast<int>(current.options.size()) >= kMaxTimeOptions) {
        throw ApiError(ErrorCode::Conflict, "There are already 10 proposed times. Vote for one of them.");
    }
    if (!co_await repository_->addTimeOption(exchangeId, userId, startsAt)) {
        throw ApiError(ErrorCode::Conflict, "That time was already proposed.");
    }
    co_return co_await repository_->getMeeting(exchangeId);
}

drogon::Task<Meeting> HandoverService::vote(std::string userId, std::string exchangeId, std::string optionId) {
    co_await requireParticipant(userId, exchangeId);
    const auto current = co_await repository_->getMeeting(exchangeId);
    if (current.confirmedAt) throw ApiError(ErrorCode::Conflict, "The meeting is already confirmed.");
    if (!co_await repository_->addVote(exchangeId, optionId, userId)) {
        throw ApiError(ErrorCode::NotFound, "That time was not found.");
    }
    co_return co_await confirmIfAgreed(exchangeId);
}

}  // namespace swapcycle::handover
