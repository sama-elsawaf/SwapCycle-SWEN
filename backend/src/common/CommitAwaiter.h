#pragma once

// Awaits the COMMIT of a Drogon transaction.
//
// Drogon sends COMMIT when the last reference to a transaction is released and
// does not wait for it, so a read on another connection right afterwards could
// miss the changes. `co_await CommitAwaiter(std::move(transaction))` resumes
// once the commit has finished and returns whether it succeeded.

#include <drogon/orm/DbClient.h>

#include <coroutine>
#include <memory>
#include <utility>

namespace swapcycle::common {

class CommitAwaiter {
public:
    explicit CommitAwaiter(std::shared_ptr<drogon::orm::Transaction> transaction)
        : transaction_(std::move(transaction)) {}

    bool await_ready() const noexcept { return false; }
    void await_suspend(std::coroutine_handle<> handle) {
        transaction_->setCommitCallback([this, handle](bool committed) {
            committed_ = committed;
            handle.resume();
        });
        transaction_.reset();
    }
    bool await_resume() const noexcept { return committed_; }

private:
    std::shared_ptr<drogon::orm::Transaction> transaction_;
    bool committed_ = false;
};

}  // namespace swapcycle::common
