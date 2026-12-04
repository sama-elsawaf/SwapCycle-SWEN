#pragma once

// Expires proposals and releases reservations.

#include <trantor/net/EventLoop.h>

#include <memory>

#include "modules/exchange/ReservationService.h"

namespace swapcycle::jobs {

// Runs once now and then every `intervalSeconds` on `loop`.
void startExpiryJob(trantor::EventLoop* loop, std::shared_ptr<exchange::ReservationService> reservations,
                    double intervalSeconds = 60.0);

}  // namespace swapcycle::jobs
