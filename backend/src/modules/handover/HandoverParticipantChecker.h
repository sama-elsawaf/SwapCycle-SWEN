#pragma once

// Tells ParticipantFilter who is in an exchange, from its handover transfers:
// a reader takes part if they give or receive a book in it. Register it once
// at start-up with ParticipantFilter::setChecker(...).

#include <memory>

#include "HandoverRepository.h"
#include "middleware/ParticipantFilter.h"

namespace swapcycle::handover {

class HandoverParticipantChecker final : public ExchangeParticipantChecker {
public:
    explicit HandoverParticipantChecker(std::shared_ptr<HandoverRepository> repository);

    void check(const std::string& exchangeId, const std::string& userId,
               std::function<void(ParticipantCheck)> done) const override;

private:
    std::shared_ptr<HandoverRepository> repository_;
};

}  // namespace swapcycle::handover
