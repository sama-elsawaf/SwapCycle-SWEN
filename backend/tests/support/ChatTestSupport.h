#pragma once

// Small helpers for the chat and notification tests. They do the same job as
// the ones in support/FakeRepositories.h, but need nothing from the accounts or
// catalog modules, so these tests do not depend on which header a test file
// happened to include first.

#include <drogon/utils/coroutine.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <string>
#include <utility>

#include "common/ApiError.h"

namespace swapcycle::testing::chat_support {

// Runs a service coroutine to completion and expects it to throw an ApiError with `code`.
template <typename Awaitable>
void expectApiError(Awaitable&& awaitable, common::ErrorCode code) {
    try {
        drogon::sync_wait(std::forward<Awaitable>(awaitable));
        ADD_FAILURE() << "expected an ApiError";
    } catch (const common::ApiError& error) {
        EXPECT_EQ(error.code(), code) << error.what();
    }
}

inline std::string fakeId(int n) {
    char text[37];
    std::snprintf(text, sizeof(text), "00000000-0000-4000-8000-%012d", n);
    return text;
}

}  // namespace swapcycle::testing::chat_support
