#pragma once

// Handover codes and per-book transfer records.
//
// For each book that changes hands the giver asks for a one-time 6-digit code
// and shows it at the meeting; the receiver types it in to confirm they have
// the book. Only a hash of the code is stored, a wrong guess is counted, and
// five wrong guesses lock the code until the giver makes a new one.
//
// Partial completion is not stored: an exchange is partly complete when some
// of its transfers are COMPLETED and some are not.

#include <drogon/utils/coroutine.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "HandoverRepository.h"
#include "HandoverTypes.h"

namespace swapcycle::handover {

class TransferService {
public:
    using CodeGenerator = std::function<std::string()>;

    // The default generator makes a random 6-digit code (accounts::security::initialise() must have run).
    explicit TransferService(std::shared_ptr<HandoverRepository> repository, CodeGenerator generator = {});

    // Called by the exchange module when a swap is agreed: records one transfer
    // per book, all due `dueInDays` from now. Fails if the exchange already has transfers.
    drogon::Task<HandoverStatus> openHandover(std::string exchangeId, std::vector<NewTransfer> transfers,
                                              int dueInDays = kDefaultDueDays);

    drogon::Task<HandoverStatus> statusFor(std::string userId, std::string exchangeId);
    // Only the reader giving this book. The code is returned once and never stored.
    drogon::Task<IssuedCode> issueCode(std::string userId, std::string exchangeId, std::string transferId);
    // Only the reader receiving this book.
    drogon::Task<HandoverStatus> confirm(std::string userId, std::string exchangeId, std::string transferId,
                                         std::string code);

private:
    drogon::Task<Transfer> requireTransfer(const std::string& exchangeId, const std::string& transferId);

    std::shared_ptr<HandoverRepository> repository_;
    CodeGenerator generator_;
};

// What is stored for a code: SHA-256 of "<transferId>:<code>", so a hash cannot be reused on another transfer.
std::string hashCode(const std::string& transferId, const std::string& code);

}  // namespace swapcycle::handover
