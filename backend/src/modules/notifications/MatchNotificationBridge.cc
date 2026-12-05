#include "MatchNotificationBridge.h"

#include <trantor/utils/Logger.h>

#include <exception>
#include <utility>

namespace swapcycle::notifications {

MatchNotificationBridge::MatchNotificationBridge(std::shared_ptr<NotificationService> service)
    : service_(std::move(service)) {}

void MatchNotificationBridge::newMatch(const matching::MatchNotice& notice) {
    // The coroutine gets its own copies, so it is safe after this call returns.
    drogon::async_run([service = service_, notice]() { return deliver(service, notice); });
}

drogon::Task<void> MatchNotificationBridge::deliver(std::shared_ptr<NotificationService> service,
                                                    matching::MatchNotice notice) {
    try {
        co_await service->newMatch(std::move(notice.userId));
    } catch (const std::exception& error) {
        // An alert that fails must never stop the matching run.
        LOG_ERROR << "New-match alert failed: " << error.what();
    }
}

}  // namespace swapcycle::notifications
