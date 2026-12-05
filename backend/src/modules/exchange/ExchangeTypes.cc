#include "ExchangeTypes.h"

#include <algorithm>
#include <cctype>

#include "common/ApiError.h"
#include "common/Uuid.h"

namespace swapcycle::exchange {

namespace {

Json::Value orNull(const std::optional<std::string>& value) {
    return value ? Json::Value(*value) : Json::Value(Json::nullValue);
}

Json::Value bookJson(const Exchange& exchange, const std::string& copyId) {
    Json::Value json(Json::objectValue);
    json["copyId"] = copyId;
    const auto book = std::find_if(exchange.books.begin(), exchange.books.end(),
                                   [&](const BookSnapshot& candidate) { return candidate.copyId == copyId; });
    if (book == exchange.books.end()) return json;
    json["title"] = book->title;
    json["author"] = book->author;
    json["edition"] = book->edition;
    json["language"] = book->language;
    json["genre"] = book->genre;
    json["condition"] = book->condition;
    json["conditionNotes"] = book->conditionNotes;
    json["photos"] = Json::Value(Json::arrayValue);
    for (const auto& photoId : book->photoIds) {
        Json::Value photo;
        photo["id"] = photoId;
        photo["url"] = "/api/photos/" + photoId;
        json["photos"].append(photo);
    }
    return json;
}

}  // namespace

Json::Value toJson(const ExchangeView& view) {
    const auto& exchange = view.exchange;
    Json::Value json;
    json["id"] = exchange.id;
    json["status"] = exchange.status;
    json["explanation"] = exchange.explanation;
    json["proposerId"] = exchange.proposerId;
    json["previousExchangeId"] = orNull(exchange.previousId);
    json["replacedByExchangeId"] = orNull(exchange.replacedById);
    // Only a waiting proposal can expire.
    json["expiresAt"] =
        exchange.status == status::kProposed ? Json::Value(exchange.expiresAt) : Json::Value(Json::nullValue);
    json["createdAt"] = exchange.createdAt;
    json["acceptedAt"] = orNull(exchange.acceptedAt);
    json["closedAt"] = orNull(exchange.closedAt);

    const auto count = exchange.participants.size();
    json["participants"] = Json::Value(Json::arrayValue);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& participant = exchange.participants[i];
        const auto& giver = exchange.participants[(i + count - 1) % count];  // Gives to this reader.
        Json::Value entry;
        entry["user"]["id"] = participant.userId;
        entry["user"]["displayName"] = i < view.readers.size() ? view.readers[i].displayName : "Reader";
        entry["gives"] = bookJson(exchange, participant.givesCopyId);
        entry["receives"] = bookJson(exchange, giver.givesCopyId);
        entry["response"] = participant.response;
        // TODO(Lujain, handover): true once this reader's book has been handed over.
        entry["transferred"] = false;
        json["participants"].append(entry);
    }

    json["events"] = Json::Value(Json::arrayValue);
    for (const auto& item : exchange.events) {
        Json::Value entry;
        entry["type"] = item.type;
        entry["userId"] = orNull(item.userId);
        entry["at"] = item.at;
        json["events"].append(entry);
    }
    return json;
}

Json::Value toJson(const ExchangePage& page) {
    Json::Value json;
    json["items"] = Json::Value(Json::arrayValue);
    for (const auto& item : page.items) json["items"].append(toJson(item));
    json["page"] = page.page;
    json["pageSize"] = page.pageSize;
    json["total"] = static_cast<Json::Int64>(page.total);
    return json;
}

std::vector<std::string> parseCopyIds(const Json::Value& body) {
    const auto invalid = [] {
        return common::ApiError(common::ErrorCode::ValidationFailed, "copyIds must be a list of 2 or 3 book ids.");
    };
    const auto& list = body["copyIds"];
    if (!list.isArray() || list.size() < 2 || list.size() > 3) throw invalid();

    std::vector<std::string> ids;
    for (const auto& item : list) {
        if (!item.isString()) throw invalid();
        auto id = item.asString();
        if (!common::isValidUuid(id)) throw invalid();
        // Lower case, as PostgreSQL returns it, so ids compare reliably.
        std::transform(id.begin(), id.end(), id.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        ids.push_back(std::move(id));
    }
    return ids;
}

}  // namespace swapcycle::exchange
