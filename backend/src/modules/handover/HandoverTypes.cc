#include "HandoverTypes.h"

#include <algorithm>
#include <utility>

namespace swapcycle::handover {

std::string_view toString(TransferStatus status) {
    switch (status) {
        case TransferStatus::Pending: return "PENDING";
        case TransferStatus::Completed: return "COMPLETED";
        case TransferStatus::Overdue: return "OVERDUE";
    }
    return "PENDING";
}

std::optional<TransferStatus> transferStatusFromString(std::string_view value) {
    if (value == "PENDING") return TransferStatus::Pending;
    if (value == "COMPLETED") return TransferStatus::Completed;
    if (value == "OVERDUE") return TransferStatus::Overdue;
    return std::nullopt;
}

std::string_view toString(HandoverState state) {
    switch (state) {
        case HandoverState::Pending: return "PENDING";
        case HandoverState::Partial: return "PARTIAL";
        case HandoverState::Complete: return "COMPLETE";
    }
    return "PENDING";
}

HandoverStatus summarise(std::string exchangeId, std::vector<Transfer> transfers) {
    HandoverStatus status;
    status.exchangeId = std::move(exchangeId);
    status.completed = static_cast<int>(std::count_if(
        transfers.begin(), transfers.end(), [](const Transfer& t) { return t.status == TransferStatus::Completed; }));
    const auto total = static_cast<int>(transfers.size());
    if (total > 0 && status.completed == total) {
        status.state = HandoverState::Complete;
    } else if (status.completed > 0) {
        status.state = HandoverState::Partial;
    }
    status.transfers = std::move(transfers);
    return status;
}

Json::Value toJson(const MeetingPoint& point) {
    Json::Value json;
    json["id"] = point.id;
    json["name"] = point.name;
    json["description"] = point.description;
    json["area"]["id"] = point.areaId;
    json["area"]["name"] = point.areaName;
    return json;
}

Json::Value toJson(const Meeting& meeting, const std::string& viewerId) {
    Json::Value json;
    json["exchangeId"] = meeting.exchangeId;
    json["meetingPoint"] = meeting.point ? toJson(*meeting.point) : Json::Value(Json::nullValue);
    json["scheduledAt"] = meeting.scheduledAt ? Json::Value(*meeting.scheduledAt) : Json::Value(Json::nullValue);
    json["confirmed"] = meeting.confirmedAt.has_value();
    json["participantCount"] = static_cast<int>(meeting.participantIds.size());
    json["timeOptions"] = Json::Value(Json::arrayValue);
    for (const auto& option : meeting.options) {
        Json::Value item;
        item["id"] = option.id;
        item["startsAt"] = option.startsAt;
        item["votes"] = static_cast<int>(option.voterIds.size());
        item["votedByMe"] =
            std::find(option.voterIds.begin(), option.voterIds.end(), viewerId) != option.voterIds.end();
        item["proposedByMe"] = option.proposedBy == viewerId;
        json["timeOptions"].append(item);
    }
    return json;
}

Json::Value toJson(const Transfer& transfer, const std::string& viewerId) {
    Json::Value json;
    json["id"] = transfer.id;
    json["bookTitle"] = transfer.bookTitle;
    json["bookAuthor"] = transfer.bookAuthor;
    json["giverName"] = transfer.giverId == viewerId ? "You" : transfer.giverName;
    json["receiverName"] = transfer.receiverId == viewerId ? "You" : transfer.receiverName;
    json["role"] = transfer.giverId == viewerId ? "GIVER" : (transfer.receiverId == viewerId ? "RECEIVER" : "OBSERVER");
    json["status"] = std::string(toString(transfer.status));
    json["dueAt"] = transfer.dueAt;
    json["completedAt"] = transfer.completedAt ? Json::Value(*transfer.completedAt) : Json::Value(Json::nullValue);
    return json;
}

Json::Value toJson(const HandoverStatus& status, const std::string& viewerId) {
    Json::Value json;
    json["exchangeId"] = status.exchangeId;
    json["state"] = std::string(toString(status.state));
    json["completedCount"] = status.completed;
    json["totalCount"] = static_cast<int>(status.transfers.size());
    json["transfers"] = Json::Value(Json::arrayValue);
    for (const auto& transfer : status.transfers) json["transfers"].append(toJson(transfer, viewerId));
    return json;
}

Json::Value toJson(const IssuedCode& issued) {
    Json::Value json;
    json["code"] = issued.code;
    json["expiresAt"] = issued.expiresAt;
    return json;
}

}  // namespace swapcycle::handover
