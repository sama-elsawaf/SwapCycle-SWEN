#include "DisputeTypes.h"

#include <algorithm>

namespace swapcycle::disputes {

namespace {

Json::Value optionalText(const std::optional<std::string>& value) {
    return value ? Json::Value(*value) : Json::Value(Json::nullValue);
}

bool mine(const std::optional<std::string>& userId, const Viewer& viewer) {
    return !viewer.moderator && userId && *userId == viewer.userId;
}

// Who did something, as this viewer may see it.
std::string actorName(const std::optional<std::string>& userId, const std::string& name, std::string_view type,
                      const Viewer& viewer) {
    if (!userId) return "SwapCycle";
    if (mine(userId, viewer)) return "You";
    const bool moderatorStep = type == event::kInReview || type == event::kResolved || type == event::kDismissed;
    if (moderatorStep && !viewer.moderator) return "A moderator";
    return name;
}

Json::Value transferJson(const TransferFact& transfer, const Viewer& viewer) {
    Json::Value json;
    json["id"] = transfer.id;
    json["bookTitle"] = transfer.bookTitle;
    json["bookAuthor"] = transfer.bookAuthor;
    json["giverName"] = !viewer.moderator && transfer.giverId == viewer.userId ? "You" : transfer.giverName;
    json["receiverName"] = !viewer.moderator && transfer.receiverId == viewer.userId ? "You" : transfer.receiverName;
    json["status"] = transfer.status;
    json["dueAt"] = transfer.dueAt;
    json["completedAt"] = optionalText(transfer.completedAt);
    return json;
}

Json::Value snapshotJson(const SnapshotFact& snapshot) {
    Json::Value json;
    json["title"] = snapshot.title;
    json["author"] = snapshot.author;
    json["condition"] = snapshot.condition;
    json["conditionNotes"] = snapshot.conditionNotes;
    json["photoIds"] = Json::Value(Json::arrayValue);
    for (const auto& id : snapshot.photoIds) json["photoIds"].append(id);
    return json;
}

}  // namespace

bool isLive(std::string_view status) {
    return status == state::kOpen || status == state::kInReview;
}

bool ExchangeFacts::hasParticipant(const std::string& userId) const {
    return std::find(participantIds.begin(), participantIds.end(), userId) != participantIds.end();
}

const TransferFact* ExchangeFacts::transfer(const std::string& transferId) const {
    for (const auto& t : transfers) {
        if (t.id == transferId) return &t;
    }
    return nullptr;
}

const SnapshotFact* ExchangeFacts::snapshot(const std::string& copyId) const {
    for (const auto& s : snapshots) {
        if (s.copyId == copyId) return &s;
    }
    return nullptr;
}

Json::Value toJson(const Evidence& evidence, const Viewer& viewer) {
    Json::Value json;
    json["id"] = evidence.id;
    json["uploadedBy"] = mine(evidence.uploadedBy, viewer) ? "You" : evidence.uploaderName;
    json["mine"] = mine(evidence.uploadedBy, viewer);
    json["contentType"] = evidence.contentType;
    json["createdAt"] = evidence.createdAt;
    return json;
}

Json::Value toJson(const Dispute& dispute, const Viewer& viewer) {
    Json::Value json;
    json["id"] = dispute.id;
    json["kind"] = dispute.kind;
    json["status"] = dispute.status;
    json["bookTitle"] = dispute.bookTitle;
    json["description"] = dispute.description;
    json["reportedBy"] = actorName(dispute.reporterId, dispute.reporterName, event::kOpened, viewer);
    json["reportedByMe"] = mine(dispute.reporterId, viewer);
    json["resolution"] = optionalText(dispute.resolution);
    json["resolvedAt"] = optionalText(dispute.resolvedAt);
    json["createdAt"] = dispute.createdAt;
    json["updatedAt"] = dispute.updatedAt;
    json["open"] = isLive(dispute.status);
    if (viewer.moderator) json["exchangeId"] = dispute.exchangeId;

    json["evidence"] = Json::Value(Json::arrayValue);
    for (const auto& item : dispute.evidence) json["evidence"].append(toJson(item, viewer));
    json["timeline"] = Json::Value(Json::arrayValue);
    for (const auto& step : dispute.events) {
        Json::Value entry;
        entry["type"] = step.type;
        entry["by"] = actorName(step.userId, step.userName, step.type, viewer);
        entry["mine"] = mine(step.userId, viewer);
        entry["note"] = optionalText(step.note);
        entry["createdAt"] = step.createdAt;
        json["timeline"].append(entry);
    }
    return json;
}

Json::Value toJson(const DisputeDetail& detail, const Viewer& viewer) {
    auto json = toJson(detail.dispute, viewer);
    Json::Value exchange;
    exchange["status"] = detail.exchange.status;
    if (const auto* transfer = detail.exchange.transfer(detail.dispute.transferId)) {
        exchange["transfer"] = transferJson(*transfer, viewer);
    }
    const auto* agreed = detail.exchange.snapshot(detail.dispute.copyId);
    exchange["agreed"] = agreed ? snapshotJson(*agreed) : Json::Value(Json::nullValue);
    if (viewer.moderator) {
        exchange["readers"] = Json::Value(Json::arrayValue);
        for (const auto& name : detail.exchange.participantNames) exchange["readers"].append(name);
        exchange["transfers"] = Json::Value(Json::arrayValue);
        for (const auto& transfer : detail.exchange.transfers) exchange["transfers"].append(transferJson(transfer, viewer));
    }
    json["exchange"] = exchange;
    return json;
}

Json::Value toJson(const DisputePage& page, const Viewer& viewer) {
    Json::Value json;
    json["items"] = Json::Value(Json::arrayValue);
    for (const auto& dispute : page.items) json["items"].append(toJson(dispute, viewer));
    json["page"] = page.page;
    json["pageSize"] = page.pageSize;
    json["total"] = static_cast<Json::Int64>(page.total);
    return json;
}

}  // namespace swapcycle::disputes
