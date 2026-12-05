#pragma once

// HTTP endpoints for notifications. Every route needs a login and only ever
// touches the signed-in reader's own alerts.
//   GET  /api/notifications               ?unread=true&page=&pageSize=
//   GET  /api/notifications/unread-count
//   POST /api/notifications/read-all
//   POST /api/notifications/<id>/read

#include <drogon/HttpController.h>

#include <memory>
#include <string>

#include "NotificationService.h"

#ifndef SWAPCYCLE_UUID_RE
#define SWAPCYCLE_UUID_RE "[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}"
#endif

namespace swapcycle::notifications {

class NotificationController final : public drogon::HttpController<NotificationController, false> {
public:
    explicit NotificationController(std::shared_ptr<NotificationService> service);

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(NotificationController::list, "/api/notifications", drogon::Get, "AuthFilter");
    ADD_METHOD_TO(NotificationController::unreadCount, "/api/notifications/unread-count", drogon::Get, "AuthFilter");
    ADD_METHOD_TO(NotificationController::markAllRead, "/api/notifications/read-all", drogon::Post, "AuthFilter");
    ADD_METHOD_VIA_REGEX(NotificationController::markRead, "/api/notifications/(" SWAPCYCLE_UUID_RE ")/read",
                         drogon::Post, "AuthFilter");
    METHOD_LIST_END

    drogon::Task<drogon::HttpResponsePtr> list(drogon::HttpRequestPtr req);
    drogon::Task<drogon::HttpResponsePtr> unreadCount(drogon::HttpRequestPtr req);
    drogon::Task<drogon::HttpResponsePtr> markAllRead(drogon::HttpRequestPtr req);
    drogon::Task<drogon::HttpResponsePtr> markRead(drogon::HttpRequestPtr req, std::string notificationId);

private:
    std::shared_ptr<NotificationService> service_;
};

}  // namespace swapcycle::notifications
