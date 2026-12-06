#pragma once

// Periodic check for handovers that were not confirmed in time.
//
// Every run flags each pending transfer that is past its due time as OVERDUE
// (once only) and passes it to a DisputeOpener. The disputes module provides
// the real opener (disputes::OverdueDisputeOpener); LoggingDisputeOpener only
// logs one line per transfer, without names or ids. Runs never overlap.
// The opener is awaited, so a run ends only when every dispute is opened.

#include <drogon/utils/coroutine.h>

#include <atomic>
#include <chrono>
#include <memory>

#include "modules/handover/HandoverRepository.h"

namespace swapcycle::jobs {

class DisputeOpener {
public:
    virtual ~DisputeOpener() = default;
    virtual drogon::Task<void> overdue(handover::OverdueTransfer transfer) = 0;
};

class LoggingDisputeOpener final : public DisputeOpener {
public:
    drogon::Task<void> overdue(handover::OverdueTransfer transfer) override;
};

class OverdueHandoverJob : public std::enable_shared_from_this<OverdueHandoverJob> {
public:
    OverdueHandoverJob(std::shared_ptr<handover::HandoverRepository> repository,
                       std::shared_ptr<DisputeOpener> opener,
                       std::chrono::seconds interval = std::chrono::minutes(15));

    // Schedules runs on Drogon's main loop: once shortly after start-up, then every interval.
    void start();

    // One complete run. Returns how many transfers were newly flagged. Public so tests can run it directly.
    drogon::Task<int> runOnce();

private:
    void trigger();

    std::shared_ptr<handover::HandoverRepository> repository_;
    std::shared_ptr<DisputeOpener> opener_;
    std::chrono::seconds interval_;
    std::atomic<bool> running_{false};
};

}  // namespace swapcycle::jobs
