#pragma once

// Sends password-reset links by e-mail through a web e-mail service (a JSON
// POST with a bearer key, the format used by services such as Resend).
//
// It is switched on only when ALL of these are set in the environment (.env):
//   RESET_EMAIL_API_URL   https address of the service, e.g. https://api.resend.com/emails
//   RESET_EMAIL_API_KEY   the service's secret key (never committed, never logged)
//   RESET_EMAIL_FROM      the sender address, e.g. "SwapCycle <no-reply@yourdomain>"
// and FRONTEND_ORIGIN is set (the link points at its /reset-password page).
// Otherwise makeResetSender() returns the logging sender, which records that a
// reset was requested and nothing else.
//
// The reset token and the link are never written to the log.

#include <memory>
#include <string>

#include "common/Config.h"
#include "modules/accounts/AccountService.h"

namespace swapcycle::notifications {

struct ResetEmail {
    std::string to;
    std::string subject;
    std::string text;  // Plain text only, no HTML.
};

// The e-mail for one reset. The link is <linkBase>/reset-password?token=<token>.
ResetEmail buildResetEmail(const accounts::User& user, const std::string& token, const std::string& linkBase);

// Splits "https://host[:port]/path" into "https://host[:port]" and "/path".
// False for anything that is not https, so the key is never sent in clear text.
bool splitHttpsUrl(const std::string& url, std::string& origin, std::string& path);

struct EmailApiSettings {
    std::string apiUrl;
    std::string apiKey;
    std::string from;
    std::string linkBase;
};

class EmailResetSender final : public accounts::PasswordResetSender {
public:
    // apiUrl must pass splitHttpsUrl.
    explicit EmailResetSender(EmailApiSettings settings);

    // Starts the request in the background and returns at once. A failure is
    // logged (user id and status only) and never reaches the person who asked.
    void send(const accounts::User& user, const std::string& token) override;

private:
    EmailApiSettings settings_;
    std::string origin_;
    std::string path_;
};

// The real sender when everything is configured, otherwise the logging one.
std::shared_ptr<accounts::PasswordResetSender> makeResetSender(
    const std::string& frontendOrigin, const common::EnvLookup& env = common::processEnvironment());

}  // namespace swapcycle::notifications
