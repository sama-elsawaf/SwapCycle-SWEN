#pragma once

// Turns "a new suitable swap was found" into a notification. Implements the
// MatchNotifier hook that the matching job calls (see jobs/MatchingJob.h), so
// main.cc uses this instead of LoggingMatchNotifier.
//
// The matching job already makes sure each reader hears about a swap only once,
// so this class does not need to check for repeats.

#include <drogon/utils/coroutine.h>

#include <memory>

#include "NotificationService.h"
#include "jobs/MatchingJob.h"

namespace swapcycle::notifications {

class MatchNotificationBridge final : public jobs::MatchNotifier {
public:
    explicit MatchNotificationBridge(std::shared_ptr<NotificationService> service);

    // Called by the matching job. Starts the delivery in the background and
    // returns straight away; a failure is logged and never stops the job.
    void newMatch(const matching::MatchNotice& notice) override;

    // The delivery itself. Public so tests can wait for it.
    static drogon::Task<void> deliver(std::shared_ptr<NotificationService> service, matching::MatchNotice notice);

private:
    std::shared_ptr<NotificationService> service_;
};

}  // namespace swapcycle::notifications
