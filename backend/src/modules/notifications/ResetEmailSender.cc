#include "ResetEmailSender.h"

#include <drogon/HttpAppFramework.h>
#include <drogon/HttpClient.h>
#include <drogon/HttpRequest.h>
#include <json/json.h>
#include <trantor/utils/Logger.h>

#include <cstddef>
#include <utility>

namespace swapcycle::notifications {

namespace {

constexpr double kRequestTimeoutSeconds = 10.0;

std::string percentEncode(const std::string& value) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (const unsigned char c : value) {
        const bool plain = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
                           c == '.' || c == '_' || c == '~';
        if (plain) {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 0x0F];
        }
    }
    return out;
}

std::string withoutTrailingSlashes(std::string value) {
    while (!value.empty() && value.back() == '/') value.pop_back();
    return value;
}

}  // namespace

ResetEmail buildResetEmail(const accounts::User& user, const std::string& token, const std::string& linkBase) {
    const std::string link = withoutTrailingSlashes(linkBase) + "/reset-password?token=" + percentEncode(token);
    ResetEmail email;
    email.to = user.email;
    email.subject = "Reset your SwapCycle password";
    email.text =
        "Hello,\n\n"
        "We received a request to reset your SwapCycle password. Open this link to choose a new one:\n\n" +
        link +
        "\n\n"
        "The link works once and expires soon. If you did not ask for this, you can ignore this e-mail "
        "and your password will stay the same.\n\n"
        "SwapCycle\n";
    return email;
}

bool splitHttpsUrl(const std::string& url, std::string& origin, std::string& path) {
    static const std::string scheme = "https://";
    if (url.compare(0, scheme.size(), scheme) != 0) return false;
    const auto slash = url.find('/', scheme.size());
    origin = url.substr(0, slash);
    path = slash == std::string::npos ? "/" : url.substr(slash);
    return origin.size() > scheme.size();
}

EmailResetSender::EmailResetSender(EmailApiSettings settings) : settings_(std::move(settings)) {
    splitHttpsUrl(settings_.apiUrl, origin_, path_);
}

void EmailResetSender::send(const accounts::User& user, const std::string& token) {
    const auto email = buildResetEmail(user, token, settings_.linkBase);

    Json::Value body;
    body["from"] = settings_.from;
    body["to"].append(email.to);
    body["subject"] = email.subject;
    body["text"] = email.text;

    auto request = drogon::HttpRequest::newHttpJsonRequest(body);
    request->setMethod(drogon::Post);
    request->setPath(path_);
    request->addHeader("Authorization", "Bearer " + settings_.apiKey);

    auto client = drogon::HttpClient::newHttpClient(origin_, drogon::app().getLoop());
    client->sendRequest(
        request,
        [client, userId = user.id](drogon::ReqResult result, const drogon::HttpResponsePtr& response) {
            // Only the user id and the status are logged: never the address, token, link or key.
            if (result != drogon::ReqResult::Ok) {
                LOG_ERROR << "Reset e-mail could not be sent for user " << userId;
            } else if (static_cast<int>(response->statusCode()) >= 300) {
                LOG_ERROR << "E-mail service refused the reset e-mail for user " << userId << " (status "
                          << static_cast<int>(response->statusCode()) << ")";
            }
        },
        kRequestTimeoutSeconds);
}

std::shared_ptr<accounts::PasswordResetSender> makeResetSender(const std::string& frontendOrigin,
                                                               const common::EnvLookup& env) {
    EmailApiSettings settings;
    settings.apiUrl = common::envOr(env, "RESET_EMAIL_API_URL", "");
    settings.apiKey = common::envOr(env, "RESET_EMAIL_API_KEY", "");
    settings.from = common::envOr(env, "RESET_EMAIL_FROM", "");
    settings.linkBase = frontendOrigin;

    std::string origin;
    std::string path;
    if (settings.apiUrl.empty() || settings.apiKey.empty() || settings.from.empty() || frontendOrigin.empty()) {
        LOG_WARN << "Password reset e-mails are not configured, so reset requests are only logged.";
        return std::make_shared<accounts::LoggingResetSender>();
    }
    if (!splitHttpsUrl(settings.apiUrl, origin, path)) {
        LOG_ERROR << "RESET_EMAIL_API_URL must start with https://, so reset requests are only logged.";
        return std::make_shared<accounts::LoggingResetSender>();
    }
    return std::make_shared<EmailResetSender>(std::move(settings));
}

}  // namespace swapcycle::notifications
