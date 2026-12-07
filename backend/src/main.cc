// SwapCycle backend entry point: reads configuration from the environment,
// wires repositories -> services -> controllers, and sets global HTTP policy
// (security headers, CORS, JSON 404s).

#include <drogon/drogon.h>

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

#include "common/ApiError.h"
#include "modules/notifications/ResetEmailSender.h"
#include "common/Config.h"
#include "jobs/MatchingJob.h"
#include "modules/notifications/MatchNotificationBridge.h"
#include "jobs/ExpiryJob.h"
#include "jobs/OverdueHandoverJob.h"
#include "middleware/AuthFilter.h"
#include "middleware/ParticipantFilter.h"
#include "modules/accounts/AccountController.h"
#include "modules/accounts/AccountSecurity.h"
#include "modules/accounts/AccountSessionValidator.h"
#include "modules/catalog/CatalogController.h"
#include "modules/handover/ExchangeHandoverStatus.h"
#include "modules/handover/HandoverController.h"
#include "modules/handover/HandoverParticipantChecker.h"
#include "modules/matching/MatchingController.h"
#include "modules/exchange/ExchangeController.h"
#include "modules/messaging/MessagingController.h"
#include "modules/notifications/ExchangeNotificationBridge.h"
#include "modules/notifications/NotificationController.h"
#include "modules/reviews/ReviewController.h"
#include "modules/disputes/DisputeController.h"
#include "modules/wishlist_search/WishlistSearchController.h"
#include "modules/notifications/WantedBookAlerts.h"

namespace {

using namespace swapcycle;

void addCorsHeaders(const drogon::HttpRequestPtr& req, const drogon::HttpResponsePtr& resp,
                    const std::string& allowedOrigin) {
    if (allowedOrigin.empty() || req->getHeader("Origin") != allowedOrigin) return;
    resp->addHeader("Access-Control-Allow-Origin", allowedOrigin);
    resp->addHeader("Access-Control-Allow-Credentials", "true");
    resp->addHeader("Vary", "Origin");
}

void installHttpPolicy(const std::string& allowedOrigin) {
    auto& app = drogon::app();

    // CORS pre-flight, only for the known frontend origin.
    app.registerSyncAdvice([allowedOrigin](const drogon::HttpRequestPtr& req) -> drogon::HttpResponsePtr {
        if (req->method() != drogon::Options) return nullptr;
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::k204NoContent);
        addCorsHeaders(req, resp, allowedOrigin);
        resp->addHeader("Access-Control-Allow-Methods", "GET, POST, PATCH, DELETE");
        resp->addHeader("Access-Control-Allow-Headers", "Content-Type");
        return resp;
    });

    app.registerPostHandlingAdvice(
        [allowedOrigin](const drogon::HttpRequestPtr& req, const drogon::HttpResponsePtr& resp) {
            resp->addHeader("X-Content-Type-Options", "nosniff");
            resp->addHeader("X-Frame-Options", "DENY");
            resp->addHeader("Referrer-Policy", "strict-origin-when-cross-origin");
            resp->addHeader("Content-Security-Policy", "default-src 'none'; frame-ancestors 'none'");
            addCorsHeaders(req, resp, allowedOrigin);
        });

    app.setCustom404Page(common::errorResponse(common::ApiError(common::ErrorCode::NotFound, "Not found.")));
}

}  // namespace

int main() {
    if (!accounts::security::initialise()) {
        std::cerr << "libsodium failed to initialise\n";
        return EXIT_FAILURE;
    }

    // Reads and checks every setting at once; never prints secret values.
    common::AppConfig config;
    try {
        config = common::loadAppConfig();
    } catch (const common::ConfigError& error) {
        std::cerr << error.what() << "\n(see .env.example)\n";
        return EXIT_FAILURE;
    }

    accounts::AccountSettings accountSettings;
    accountSettings.sessionSecret = config.sessionSecret;
    accounts::SessionCookieSettings cookie;
    cookie.secure = config.cookieSecure;
    // The filter verifies exactly the tokens and cookie the accounts module issues.
    AuthFilter::configure(config.sessionSecret, cookie.name);

    const auto db = drogon::orm::DbClient::newPgClient(config.databaseUrl, static_cast<size_t>(config.dbPoolSize));

    auto accountService = std::make_shared<accounts::AccountService>(
        std::make_shared<accounts::PostgresAccountRepository>(db), accountSettings,
        notifications::makeResetSender(config.frontendOrigin));
    // Lets AuthFilter refuse sessions ended by logout, password reset or a role change.
    AuthFilter::setSessionValidator(std::make_shared<accounts::AccountSessionValidator>(accountService));
    auto catalogService = std::make_shared<catalog::CatalogService>(
        std::make_shared<catalog::PostgresCatalogRepository>(db),
        std::make_shared<catalog::FilePhotoStore>(config.uploadDir + "/books"), accountService);
    auto wishlistService = std::make_shared<wishlist_search::WishlistSearchService>(
        std::make_shared<wishlist_search::PostgresWishlistSearchRepository>(db), catalogService);
    auto matchingService =
        std::make_shared<matching::MatchingService>(catalogService, wishlistService, accountService);
    auto handoverRepository = std::make_shared<handover::PostgresHandoverRepository>(db);
    auto handoverService = std::make_shared<handover::HandoverService>(handoverRepository);
    auto transferService = std::make_shared<handover::TransferService>(handoverRepository);
    // Who is in an exchange comes from its handover transfers, so only they can see its meeting details.
    ParticipantFilter::setChecker(std::make_shared<handover::HandoverParticipantChecker>(handoverRepository));

    // Notifications (Nujood). The exchange module reports its changes through the bridge.
    auto notificationService = std::make_shared<notifications::NotificationService>(
        std::make_shared<notifications::PostgresNotificationRepository>(db));
    auto exchangeNotifier = std::make_shared<notifications::ExchangeNotificationBridge>(notificationService);
    // New-match alerts (Nujood). Created here because they need the notification service.
    auto matchingJob = std::make_shared<jobs::MatchingJob>(
        matchingService, std::make_shared<matching::PostgresMatchingRepository>(db),
        std::make_shared<notifications::MatchNotificationBridge>(notificationService), std::chrono::seconds(config.matchingIntervalSeconds));
    auto handoverStatus = std::make_shared<handover::ExchangeHandoverStatus>(handoverRepository, transferService);
    auto exchangeRepository = std::make_shared<exchange::PostgresExchangeRepository>(db);
    auto exchangeService = std::make_shared<exchange::ExchangeService>(exchangeRepository, catalogService,
                                                                       accountService, exchangeNotifier, handoverStatus);
    ParticipantFilter::setChecker(std::make_shared<exchange::ServiceParticipantChecker>(exchangeService));
    auto messagingService = std::make_shared<messaging::MessagingService>(
        std::make_shared<messaging::PostgresMessagingRepository>(db),
        std::make_shared<messaging::ExchangeServiceChatExchanges>(exchangeService), notificationService);
    // Reviews: allowed once a book has changed hands, so they read the handover transfers.
    auto reviewService = std::make_shared<reviews::ReviewService>(
        std::make_shared<reviews::PostgresReviewRepository>(db), transferService, accountService);
    // Disputes: problem reports and moderation. Settles DISPUTED exchanges from what was handed over,
    // and opens a dispute for every handover the overdue job flags. Evidence photos live outside the web root.
    auto disputeService = std::make_shared<disputes::DisputeService>(
        std::make_shared<disputes::PostgresDisputeRepository>(db),
        std::make_shared<disputes::ExchangeDisputeExchanges>(exchangeService, transferService),
        std::make_shared<catalog::FilePhotoStore>(config.uploadDir + "/evidence"));
    auto overdueJob = std::make_shared<jobs::OverdueHandoverJob>(
        handoverRepository, std::make_shared<disputes::OverdueDisputeOpener>(disputeService));

    // Wanted-book alerts (Nujood): readers hear when a book they wished for is listed.
    catalogService->setListingListener(std::make_shared<notifications::WantedBookAlerts>(
        [wishlistService] { return wishlistService->listOpenWishItems(); }, notificationService));

    auto& app = drogon::app();
    if (std::filesystem::exists(config.drogonConfig)) {
        app.loadConfigFile(config.drogonConfig);
    } else {
        std::cerr << "Config file " << config.drogonConfig << " not found; using Drogon defaults\n";
    }
    app.registerController(std::make_shared<accounts::AccountController>(accountService, cookie));
    app.registerController(std::make_shared<catalog::CatalogController>(catalogService));
    app.registerController(std::make_shared<wishlist_search::WishlistSearchController>(wishlistService));
    app.registerController(std::make_shared<matching::MatchingController>(matchingService));
    app.registerController(std::make_shared<handover::HandoverController>(handoverService, transferService));
    matchingJob->start();
    overdueJob->start();

    app.registerController(std::make_shared<exchange::ExchangeController>(exchangeService));
    app.registerController(std::make_shared<messaging::MessagingController>(messagingService));
    app.registerController(std::make_shared<notifications::NotificationController>(notificationService));
    app.registerController(std::make_shared<reviews::ReviewController>(reviewService));
    app.registerController(std::make_shared<disputes::DisputeController>(disputeService));

    installHttpPolicy(config.frontendOrigin);
    jobs::startExpiryJob(app.getLoop(), std::make_shared<exchange::ReservationService>(exchangeRepository,
                                                                                      exchangeNotifier));

    // Threads, body-size limits, logging and static-file policy come from config.json.
    app.addListener("0.0.0.0", static_cast<uint16_t>(config.port)).run();
    return EXIT_SUCCESS;
}
