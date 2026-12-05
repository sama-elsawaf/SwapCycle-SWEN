#include "HandoverParticipantChecker.h"

#include <drogon/utils/coroutine.h>
#include <trantor/utils/Logger.h>

#include <utility>

namespace swapcycle::handover {

HandoverParticipantChecker::HandoverParticipantChecker(std::shared_ptr<HandoverRepository> repository)
    : repository_(std::move(repository)) {}

void HandoverParticipantChecker::check(const std::string& exchangeId, const std::string& userId,
                                       std::function<void(ParticipantCheck)> done) const {
    drogon::async_run([repository = repository_, exchangeId, userId, done = std::move(done)]() -> drogon::Task<> {
        auto result = ParticipantCheck::kError;
        try {
            result = co_await repository->isParticipant(exchangeId, userId) ? ParticipantCheck::kParticipant
                                                                            : ParticipantCheck::kNotParticipant;
        } catch (const std::exception& error) {
            LOG_ERROR << "Participant lookup failed: " << error.what();
        }
        done(result);
    });
}

}  // namespace swapcycle::handover
