#include "ExpiryJob.h"

#include <drogon/utils/coroutine.h>
#include <trantor/utils/Logger.h>

#include <utility>

namespace swapcycle::jobs {

namespace {

drogon::Task<void> runOnce(std::shared_ptr<exchange::ReservationService> reservations) {
    try {
        const int expired = co_await reservations->expireOverdue();
        if (expired > 0) LOG_INFO << "Expired " << expired << " exchange proposal(s)";
    } catch (const std::exception& error) {
        // The next run tries again.
        LOG_ERROR << "Expiry job failed: " << error.what();
    }
}

}  // namespace

void startExpiryJob(trantor::EventLoop* loop, std::shared_ptr<exchange::ReservationService> reservations,
                    double intervalSeconds) {
    auto run = [reservations = std::move(reservations)] {
        drogon::async_run([reservations] { return runOnce(reservations); });
    };
    loop->queueInLoop(run);
    loop->runEvery(intervalSeconds, run);
}

}  // namespace swapcycle::jobs
