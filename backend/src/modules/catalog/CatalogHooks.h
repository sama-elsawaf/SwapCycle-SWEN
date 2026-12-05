#pragma once

// Hooks that other modules can plug into the catalog module.

#include <drogon/utils/coroutine.h>

#include "CatalogTypes.h"

namespace swapcycle::catalog {

// Told about every new listing, right after it was saved. The notifications
// module uses this to alert readers who wished for the book.
// A listener that throws never undoes the listing (CatalogService catches it).
class ListingListener {
public:
    virtual ~ListingListener() = default;
    virtual drogon::Task<void> listingCreated(BookCopy copy) = 0;
};

}  // namespace swapcycle::catalog
