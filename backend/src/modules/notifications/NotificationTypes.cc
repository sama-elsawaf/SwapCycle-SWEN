#include "NotificationTypes.h"

#include <utility>

#include "common/JsonUtils.h"

namespace swapcycle::notifications {

namespace {

Json::Value textOrNull(const std::optional<std::string>& text) {
    return text ? Json::Value(*text) : Json::Value(Json::nullValue);
}

}  // namespace

Json::Value toJson(const Notification& notification) {
    Json::Value json(Json::objectValue);
    json["id"] = notification.id;
    json["type"] = notification.type;
    json["message"] = notification.message;
    json["exchangeId"] = textOrNull(notification.exchangeId);
    json["copyId"] = textOrNull(notification.copyId);
    json["read"] = notification.read;
    json["createdAt"] = notification.createdAt;
    return json;
}

Json::Value toJson(const NotificationPage& page) {
    Json::Value items(Json::arrayValue);
    for (const auto& notification : page.items) items.append(toJson(notification));
    common::Pagination pagination;
    pagination.page = page.page;
    pagination.pageSize = page.pageSize;
    return common::pageJson(std::move(items), pagination, page.total);
}

}  // namespace swapcycle::notifications
