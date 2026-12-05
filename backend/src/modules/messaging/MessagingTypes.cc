#include "MessagingTypes.h"

#include <utility>

#include "common/JsonUtils.h"

namespace swapcycle::messaging {

Json::Value toJson(const Message& message, const std::string& viewerId) {
    Json::Value json(Json::objectValue);
    json["id"] = std::to_string(message.id);
    json["senderName"] = message.senderName;
    json["body"] = message.body;
    json["mine"] = message.senderId == viewerId;
    json["createdAt"] = message.createdAt;
    return json;
}

Json::Value toJson(const MessagePage& page, const std::string& viewerId) {
    Json::Value items(Json::arrayValue);
    for (const auto& message : page.items) items.append(toJson(message, viewerId));
    common::Pagination pagination;
    pagination.page = page.page;
    pagination.pageSize = page.pageSize;
    return common::pageJson(std::move(items), pagination, page.total);
}

}  // namespace swapcycle::messaging
