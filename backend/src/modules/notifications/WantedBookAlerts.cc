#include "WantedBookAlerts.h"

#include <trantor/utils/Logger.h>

#include <exception>
#include <set>
#include <string>
#include <utility>

#include "modules/matching/MatchingTypes.h"

namespace swapcycle::notifications {

WantedBookAlerts::WantedBookAlerts(OpenWishes openWishes, std::shared_ptr<NotificationService> notifications)
    : openWishes_(std::move(openWishes)), notifications_(std::move(notifications)) {}

bool WantedBookAlerts::wishWants(const wishlist_search::WishItemInput& wish, const catalog::BookCopy& copy) {
    if (wish.kind == wishlist_search::kind::kTitle) {
        const auto wishTitle = matching::normaliseKey(wish.title.value_or(""));
        if (wishTitle.empty() || wishTitle != matching::normaliseKey(copy.title)) return false;
        const auto wishAuthor = matching::normaliseKey(wish.author.value_or(""));
        if (!wishAuthor.empty() && wishAuthor != matching::normaliseKey(copy.author)) return false;
    } else if (wish.kind == wishlist_search::kind::kInterest) {
        const auto genre = wish.genre.value_or("");
        if (genre.empty() || genre != copy.genre) return false;
    } else {
        return false;
    }

    const auto language = wish.language.value_or("");
    if (!language.empty() && language != copy.language) return false;

    const auto minCondition = wish.minCondition.value_or("");
    if (!minCondition.empty()) {
        const auto wanted = catalog::conditionRank(minCondition);
        const auto actual = catalog::conditionRank(copy.condition);
        if (wanted && (!actual || *actual < *wanted)) return false;
    }
    return true;
}

drogon::Task<void> WantedBookAlerts::listingCreated(catalog::BookCopy copy) {
    const auto wishes = co_await openWishes_();
    std::set<std::string> alerted;
    for (const auto& wish : wishes) {
        if (wish.userId == copy.ownerId) continue;       // Never about your own book.
        if (alerted.count(wish.userId)) continue;        // One alert per reader per listing.
        if (!wishWants(wish.item.details, copy)) continue;
        alerted.insert(wish.userId);
        try {
            co_await notifications_->wantedBookListed(wish.userId, copy.id);
        } catch (const std::exception& error) {
            // One reader's failed alert must not stop the others.
            LOG_ERROR << "Wanted-book alert failed for listing " << copy.id << ": " << error.what();
        }
    }
}

}  // namespace swapcycle::notifications
