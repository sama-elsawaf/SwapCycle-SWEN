#pragma once

// Releases the reservations of proposals nobody finished answering in time.
// (Reserving, rechecking and releasing on reject or withdraw happen inside the
// repository's transactions.)

#include <drogon/utils/coroutine.h>

#include <memory>

#include "ExchangeHooks.h"
#include "ExchangeRepository.h"

namespace swapcycle::exchange {

class ReservationService {
public:
    ReservationService(std::shared_ptr<ExchangeRepository> repository, std::shared_ptr<ExchangeNotifier> notifier);

    // Expires overdue proposals and returns how many were expired.
    drogon::Task<int> expireOverdue();

private:
    std::shared_ptr<ExchangeRepository> repository_;
    std::shared_ptr<ExchangeNotifier> notifier_;
};

}  // namespace swapcycle::exchange
