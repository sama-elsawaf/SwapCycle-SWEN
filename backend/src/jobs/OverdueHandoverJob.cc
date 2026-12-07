#include "OverdueHandoverJob.h"

#include <drogon/HttpAppFramework.h>
#include <trantor/utils/Logger.h>

#include <utility>

namespace swapcycle::jobs {

drogon::Task<void> LoggingDisputeOpener::overdue(handover::OverdueTransfer /*transfer*/) {
    // No names, e-mail addresses or ids in the log.
    LOG_INFO << "Handover overdue: a transfer was not confirmed in time (disputes module not connected)";
    co_return;
}

OverdueHandoverJob::OverdueHandoverJob(std::shared_ptr<handover::HandoverRepository> repository,
                                       std::shared_ptr<DisputeOpener> opener, std::chrono::seconds interval)
    : repository_(std::move(repository)), opener_(std::move(opener)), interval_(interval) {}

void OverdueHandoverJob::start() {
    auto self = shared_from_this();
    auto* loop = drogon::app().getLoop();
    loop->runAfter(20.0, [self] { self->trigger(); });
    loop->runEvery(static_cast<double>(interval_.count()), [self] { self->trigger(); });
}

void OverdueHandoverJob::trigger() {
    if (running_.exchange(true)) {
        LOG_WARN << "Overdue handovers: previous run still going; skipping this one";
        return;
    }
    drogon::async_run([self = shared_from_this()]() -> drogon::Task<> {
        try {
            const auto flagged = co_await self->runOnce();
            if (flagged > 0) LOG_INFO << "Overdue handovers: " << flagged << " newly flagged";
        } catch (const std::exception& error) {
            LOG_ERROR << "Overdue handover run failed: " << error.what();
        }
        self->running_ = false;
    });
}

drogon::Task<int> OverdueHandoverJob::runOnce() {
    // Flagging and "which ones are new" are one statement, so two servers never report the same transfer twice.
    const auto overdue = co_await repository_->markOverdue();
    for (const auto& transfer : overdue) {
        // One failure must not stop the others from being opened.
        try {
            co_await opener_->overdue(transfer);
        } catch (const std::exception& error) {
            LOG_ERROR << "Could not open a dispute for an overdue handover: " << error.what();
        }
    }
    co_return static_cast<int>(overdue.size());
}

}  // namespace swapcycle::jobs
