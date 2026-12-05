#include "TransferService.h"

#include <sodium.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <set>
#include <utility>

#include "common/ApiError.h"
#include "common/Uuid.h"
#include "modules/accounts/AccountSecurity.h"

namespace swapcycle::handover {

namespace {

using common::ApiError;
using common::ErrorCode;

constexpr int kMaxDueDays = 60;

[[noreturn]] void notFound(const char* what) {
    throw ApiError(ErrorCode::NotFound, what);
}

std::string randomCode() {
    char digits[kCodeDigits + 1];
    std::snprintf(digits, sizeof digits, "%0*u", kCodeDigits, randombytes_uniform(1000000));
    return digits;
}

bool looksLikeCode(const std::string& code) {
    return code.size() == kCodeDigits &&
           std::all_of(code.begin(), code.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
}

bool sameHash(const std::string& a, const std::string& b) {
    return a.size() == b.size() && sodium_memcmp(a.data(), b.data(), a.size()) == 0;
}

}  // namespace

std::string hashCode(const std::string& transferId, const std::string& code) {
    return accounts::security::sha256Hex(transferId + ":" + code);
}

TransferService::TransferService(std::shared_ptr<HandoverRepository> repository, CodeGenerator generator)
    : repository_(std::move(repository)), generator_(generator ? std::move(generator) : CodeGenerator(randomCode)) {}

drogon::Task<HandoverStatus> TransferService::openHandover(std::string exchangeId,
                                                           std::vector<NewTransfer> transfers, int dueInDays) {
    auto invalid = [](const std::string& message) { throw ApiError(ErrorCode::ValidationFailed, message); };
    if (!common::isValidUuid(exchangeId)) invalid("Unknown exchange.");
    if (transfers.empty()) invalid("A handover needs at least one book.");
    if (dueInDays < 1 || dueInDays > kMaxDueDays) invalid("The due time must be 1 to 60 days.");
    std::set<std::string> copies;
    for (const auto& transfer : transfers) {
        if (!common::isValidUuid(transfer.giverId) || !common::isValidUuid(transfer.receiverId) ||
            !common::isValidUuid(transfer.copyId)) {
            invalid("Every transfer needs a giver, a receiver and a book.");
        }
        if (transfer.giverId == transfer.receiverId) invalid("A reader cannot give a book to themselves.");
        if (!copies.insert(transfer.copyId).second) invalid("A book can only change hands once per exchange.");
    }
    if (!(co_await repository_->listTransfers(exchangeId)).empty()) {
        throw ApiError(ErrorCode::Conflict, "This exchange already has its transfers.");
    }
    auto created = co_await repository_->createTransfers(exchangeId, std::move(transfers), dueInDays);
    co_return summarise(std::move(exchangeId), std::move(created));
}

drogon::Task<HandoverStatus> TransferService::statusFor(std::string userId, std::string exchangeId) {
    if (!co_await repository_->isParticipant(exchangeId, userId)) notFound("Exchange not found.");
    auto transfers = co_await repository_->listTransfers(exchangeId);
    co_return summarise(std::move(exchangeId), std::move(transfers));
}

drogon::Task<Transfer> TransferService::requireTransfer(const std::string& exchangeId,
                                                        const std::string& transferId) {
    auto transfer = co_await repository_->findTransfer(transferId);
    // A transfer from another exchange looks the same as one that does not exist.
    if (!transfer || transfer->exchangeId != exchangeId) notFound("Transfer not found.");
    co_return std::move(*transfer);
}

drogon::Task<IssuedCode> TransferService::issueCode(std::string userId, std::string exchangeId,
                                                    std::string transferId) {
    const auto transfer = co_await requireTransfer(exchangeId, transferId);
    if (transfer.giverId != userId) {
        throw ApiError(ErrorCode::Forbidden, "Only the reader giving this book can create its code.");
    }
    if (transfer.status == TransferStatus::Completed) {
        throw ApiError(ErrorCode::Conflict, "This handover is already confirmed.");
    }
    const auto code = generator_();
    const auto expiresAt = co_await repository_->replaceCode(transferId, hashCode(transferId, code), kCodeHoursValid);
    co_return IssuedCode{code, expiresAt};
}

drogon::Task<HandoverStatus> TransferService::confirm(std::string userId, std::string exchangeId,
                                                      std::string transferId, std::string code) {
    const auto transfer = co_await requireTransfer(exchangeId, transferId);
    if (transfer.receiverId != userId) {
        throw ApiError(ErrorCode::Forbidden, "Only the reader receiving this book can confirm it.");
    }
    if (transfer.status == TransferStatus::Completed) {
        throw ApiError(ErrorCode::Conflict, "This handover is already confirmed.");
    }
    if (!looksLikeCode(code)) throw ApiError(ErrorCode::ValidationFailed, "Enter the 6-digit code.");

    const auto live = co_await repository_->findLiveCode(transferId);
    if (!live || live->expired) {
        throw ApiError(ErrorCode::ValidationFailed, "There is no valid code. Ask the giver for a new one.");
    }
    if (live->failedAttempts >= kMaxCodeAttempts) {
        throw ApiError(ErrorCode::Conflict, "Too many wrong codes. Ask the giver for a new code.");
    }
    if (!sameHash(live->hash, hashCode(transferId, code))) {
        const auto used = co_await repository_->addFailedAttempt(live->id);
        const auto left = std::max(0, kMaxCodeAttempts - used);
        throw ApiError(ErrorCode::ValidationFailed,
                       "That code is not right. " + std::to_string(left) + (left == 1 ? " try left." : " tries left."));
    }
    if (!co_await repository_->completeTransfer(transferId, live->id)) {
        throw ApiError(ErrorCode::Conflict, "This handover is already confirmed.");
    }
    auto transfers = co_await repository_->listTransfers(exchangeId);
    co_return summarise(std::move(exchangeId), std::move(transfers));
}

}  // namespace swapcycle::handover
