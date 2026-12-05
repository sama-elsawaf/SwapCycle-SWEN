#pragma once

// "A book on your wish list was just listed." Plugs into the catalog through
// catalog::ListingListener (see catalog/CatalogHooks.h).
//
// The match rule is the same one the matching module uses (see
// matching/ExchangeGraph.cc): a TITLE wish needs the same title (and author, if
// the wish names one); an INTEREST wish needs the same genre; then the language
// and the minimum condition, if the wish sets them. Each reader is alerted once
// per listing, however many of their wishes match, and never about their own book.

#include <drogon/utils/coroutine.h>

#include <functional>
#include <memory>
#include <vector>

#include "NotificationService.h"
#include "modules/catalog/CatalogHooks.h"
#include "modules/wishlist_search/WishlistSearchTypes.h"

namespace swapcycle::notifications {

class WantedBookAlerts final : public catalog::ListingListener {
public:
    // Gives every wish that is still open (not ticked "Got it"), with its owner.
    using OpenWishes = std::function<drogon::Task<std::vector<wishlist_search::OwnedWishItem>>()>;

    WantedBookAlerts(OpenWishes openWishes, std::shared_ptr<NotificationService> notifications);

    drogon::Task<void> listingCreated(catalog::BookCopy copy) override;

    // True when this wish is satisfied by this copy. Public for tests.
    static bool wishWants(const wishlist_search::WishItemInput& wish, const catalog::BookCopy& copy);

private:
    OpenWishes openWishes_;
    std::shared_ptr<NotificationService> notifications_;
};

}  // namespace swapcycle::notifications
