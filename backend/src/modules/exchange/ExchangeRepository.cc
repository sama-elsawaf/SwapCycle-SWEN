#include "ExchangeRepository.h"

#include <map>
#include <stdexcept>

#include "common/CommitAwaiter.h"

namespace swapcycle::exchange {

namespace {

using drogon::orm::Row;
using Transaction = std::shared_ptr<drogon::orm::Transaction>;

#define SC_ISO(column) "to_char(" column " AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')"

// Array parameters hold only validated UUIDs and are always bound.
std::string uuidArray(const std::vector<std::string>& ids) {
    std::string out = "{";
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i > 0) out += ',';
        out += ids[i];
    }
    return out + "}";
}

std::optional<std::string> optionalText(const Row& row, const char* column) {
    if (row[column].isNull()) return std::nullopt;
    return row[column].as<std::string>();
}

drogon::Task<void> commit(Transaction transaction) {
    const bool committed = co_await common::CommitAwaiter(std::move(transaction));
    if (!committed) throw std::runtime_error("exchange change did not commit");
}

// Locks copies in id order so two exchanges can never deadlock each other.
drogon::Task<void> lockCopies(const Transaction& tx, const std::string& copyIds) {
    co_await tx->execSqlCoro("SELECT id FROM book_copies WHERE id = ANY($1::uuid[]) ORDER BY id FOR UPDATE", copyIds);
}

drogon::Task<void> addEvent(const Transaction& tx, const std::string& exchangeId,
                            const std::optional<std::string>& userId, std::string_view type) {
    co_await tx->execSqlCoro(
        "INSERT INTO exchange_events (exchange_id, user_id, type) VALUES ($1::uuid, $2::uuid, $3)", exchangeId,
        userId, std::string(type));
}

// Releases the exchange's reservations and makes those copies AVAILABLE again.
drogon::Task<void> releaseCopies(const Transaction& tx, const std::string& exchangeId) {
    co_await tx->execSqlCoro(
        "SELECT c.id FROM book_copies c JOIN reservations r ON r.copy_id = c.id "
        "WHERE r.exchange_id = $1::uuid AND r.status = 'ACTIVE' ORDER BY c.id FOR UPDATE OF c",
        exchangeId);
    co_await tx->execSqlCoro(
        "WITH released AS (UPDATE reservations SET status = 'RELEASED', released_at = now() "
        "  WHERE exchange_id = $1::uuid AND status = 'ACTIVE' RETURNING copy_id) "
        "UPDATE book_copies SET status = 'AVAILABLE', updated_at = now() "
        "WHERE id IN (SELECT copy_id FROM released) AND status = 'RESERVED'",
        exchangeId);
}

drogon::Task<void> setClosed(const Transaction& tx, const std::string& exchangeId, std::string_view newStatus) {
    co_await tx->execSqlCoro(
        "UPDATE exchanges SET status = $2, closed_at = now(), updated_at = now() WHERE id = $1::uuid", exchangeId,
        std::string(newStatus));
    co_await releaseCopies(tx, exchangeId);
}

// Checks availability and stores a proposal inside `tx`. The caller has already
// locked the copies. Writes nothing unless it returns kCreated.
drogon::Task<CreateOutcome> insertProposal(const Transaction& tx, const NewExchange& exchange,
                                           const std::optional<std::string>& previousId, int maxOpenProposals) {
    // One proposal at a time per proposer, so the limit cannot be raced past.
    co_await tx->execSqlCoro("SELECT pg_advisory_xact_lock(hashtext($1))", exchange.proposerId);
    const auto open = co_await tx->execSqlCoro(
        "SELECT count(*) AS total FROM exchanges WHERE proposer_id = $1::uuid AND status = 'PROPOSED' "
        "AND expires_at > now()",
        exchange.proposerId);
    if (open[0]["total"].as<std::int64_t>() >= maxOpenProposals) {
        co_return CreateOutcome{CreateResult::kTooManyOpen, {}};
    }

    for (const auto& link : exchange.ring) {
        const auto copy = co_await tx->execSqlCoro(
            "SELECT 1 FROM book_copies WHERE id = $1::uuid AND owner_id = $2::uuid AND status = 'AVAILABLE' "
            "AND deleted_at IS NULL",
            link.copyId, link.userId);
        if (copy.empty()) co_return CreateOutcome{CreateResult::kCopyUnavailable, {}};
    }

    const auto inserted = co_await tx->execSqlCoro(
        "INSERT INTO exchanges (proposer_id, explanation, previous_id, expires_at) "
        "VALUES ($1::uuid, $2, $3::uuid, now() + make_interval(hours => $4::int)) RETURNING id::text AS id",
        exchange.proposerId, exchange.explanation, previousId, exchange.expiryHours);
    const auto id = inserted[0]["id"].as<std::string>();

    int position = 0;
    for (const auto& link : exchange.ring) {
        const bool isProposer = link.userId == exchange.proposerId;
        co_await tx->execSqlCoro(
            "INSERT INTO exchange_participants (exchange_id, user_id, position, gives_copy_id, response, responded_at) "
            "VALUES ($1::uuid, $2::uuid, $3::int, $4::uuid, $5, CASE WHEN $5 = 'ACCEPTED' THEN now() END)",
            id, link.userId, position++, link.copyId, std::string(isProposer ? "ACCEPTED" : "PENDING"));
        co_await tx->execSqlCoro("INSERT INTO reservations (copy_id, exchange_id) VALUES ($1::uuid, $2::uuid)",
                                 link.copyId, id);
        co_await tx->execSqlCoro(
            "UPDATE book_copies SET status = 'RESERVED', updated_at = now() WHERE id = $1::uuid", link.copyId);
        co_await tx->execSqlCoro(
            "INSERT INTO exchange_snapshots (exchange_id, copy_id, title, author, edition, language, genre, "
            "  condition, condition_notes, photo_ids) "
            "SELECT $1::uuid, c.id, d.title, d.author, d.edition, d.language, d.genre, c.condition, "
            "  c.condition_notes, ARRAY(SELECT p.id FROM book_photos p WHERE p.copy_id = c.id "
            "    AND p.deleted_at IS NULL ORDER BY p.created_at, p.id) "
            "FROM book_copies c JOIN book_descriptions d ON d.id = c.description_id WHERE c.id = $2::uuid",
            id, link.copyId);
    }
    co_await addEvent(tx, id, exchange.proposerId, event::kProposed);
    co_return CreateOutcome{CreateResult::kCreated, id};
}

std::vector<std::string> ringCopies(const NewExchange& exchange) {
    std::vector<std::string> ids;
    for (const auto& link : exchange.ring) ids.push_back(link.copyId);
    return ids;
}

}  // namespace

PostgresExchangeRepository::PostgresExchangeRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

drogon::Task<CreateOutcome> PostgresExchangeRepository::create(NewExchange exchange, int maxOpenProposals) {
    auto tx = co_await db_->newTransactionCoro();
    co_await lockCopies(tx, uuidArray(ringCopies(exchange)));
    const auto outcome = co_await insertProposal(tx, exchange, std::nullopt, maxOpenProposals);
    co_await commit(std::move(tx));
    co_return outcome;
}

drogon::Task<CreateOutcome> PostgresExchangeRepository::revise(std::string previousId, NewExchange exchange,
                                                               int maxOpenProposals) {
    auto tx = co_await db_->newTransactionCoro();
    const auto previous =
        co_await tx->execSqlCoro("SELECT status FROM exchanges WHERE id = $1::uuid FOR UPDATE", previousId);
    const auto replaced = co_await tx->execSqlCoro(
        "SELECT 1 FROM exchanges WHERE previous_id = $1::uuid AND status IN ('PROPOSED', 'ACTIVE')", previousId);
    const auto current = previous.empty() ? std::string() : previous[0]["status"].as<std::string>();
    if ((current != status::kProposed && current != status::kCancelled) || !replaced.empty()) {
        co_await commit(std::move(tx));
        co_return CreateOutcome{CreateResult::kNotRevisable, {}};
    }

    // Lock old and new copies together, in one ordered statement.
    co_await tx->execSqlCoro(
        "SELECT id FROM book_copies WHERE id = ANY($1::uuid[]) "
        "OR id IN (SELECT copy_id FROM reservations WHERE exchange_id = $2::uuid AND status = 'ACTIVE') "
        "ORDER BY id FOR UPDATE",
        uuidArray(ringCopies(exchange)), previousId);

    if (current == status::kProposed) {
        // Released first so the new proposal may reuse the same copies. If the
        // new one fails, everything is rolled back and the old one stays.
        co_await setClosed(tx, previousId, status::kCancelled);
    }
    const auto outcome = co_await insertProposal(tx, exchange, previousId, maxOpenProposals);
    if (outcome.result != CreateResult::kCreated) {
        tx->rollback();
        co_return outcome;
    }
    co_await addEvent(tx, previousId, exchange.proposerId, event::kRevised);
    co_await commit(std::move(tx));
    co_return outcome;
}

drogon::Task<AcceptResult> PostgresExchangeRepository::accept(std::string exchangeId, std::string userId) {
    auto tx = co_await db_->newTransactionCoro();
    const auto exchange = co_await tx->execSqlCoro(
        "SELECT status, expires_at > now() AS in_time FROM exchanges WHERE id = $1::uuid FOR UPDATE", exchangeId);
    if (exchange.empty() || exchange[0]["status"].as<std::string>() != status::kProposed ||
        !exchange[0]["in_time"].as<bool>()) {
        co_await commit(std::move(tx));
        co_return AcceptResult::kNotOpen;
    }

    const auto updated = co_await tx->execSqlCoro(
        "UPDATE exchange_participants SET response = 'ACCEPTED', responded_at = now() "
        "WHERE exchange_id = $1::uuid AND user_id = $2::uuid AND response = 'PENDING'",
        exchangeId, userId);
    if (updated.affectedRows() != 1) {
        co_await commit(std::move(tx));
        co_return AcceptResult::kAlreadyResponded;
    }
    co_await addEvent(tx, exchangeId, userId, event::kAccepted);

    const auto pending = co_await tx->execSqlCoro(
        "SELECT count(*) AS total FROM exchange_participants WHERE exchange_id = $1::uuid AND response <> 'ACCEPTED'",
        exchangeId);
    if (pending[0]["total"].as<std::int64_t>() > 0) {
        co_await commit(std::move(tx));
        co_return AcceptResult::kWaiting;
    }

    // Final acceptance: every copy must still be held by this exchange and
    // still belong to the reader who is giving it.
    co_await tx->execSqlCoro(
        "SELECT c.id FROM book_copies c JOIN exchange_participants p ON p.gives_copy_id = c.id "
        "WHERE p.exchange_id = $1::uuid ORDER BY c.id FOR UPDATE OF c",
        exchangeId);
    const auto unavailable = co_await tx->execSqlCoro(
        "SELECT count(*) AS total FROM exchange_participants p "
        "JOIN book_copies c ON c.id = p.gives_copy_id "
        "LEFT JOIN reservations r ON r.copy_id = c.id AND r.exchange_id = p.exchange_id AND r.status = 'ACTIVE' "
        "WHERE p.exchange_id = $1::uuid AND (r.id IS NULL OR c.status <> 'RESERVED' OR c.owner_id <> p.user_id "
        "  OR c.deleted_at IS NOT NULL)",
        exchangeId);
    if (unavailable[0]["total"].as<std::int64_t>() > 0) {
        co_await setClosed(tx, exchangeId, status::kCancelled);
        co_await addEvent(tx, exchangeId, std::nullopt, event::kWithdrawn);
        co_await commit(std::move(tx));
        co_return AcceptResult::kUnavailable;
    }

    co_await tx->execSqlCoro(
        "UPDATE exchanges SET status = 'ACTIVE', accepted_at = now(), updated_at = now() WHERE id = $1::uuid",
        exchangeId);
    co_await tx->execSqlCoro("UPDATE exchange_snapshots SET taken_at = now() WHERE exchange_id = $1::uuid",
                             exchangeId);
    co_await addEvent(tx, exchangeId, std::nullopt, event::kActivated);
    co_await commit(std::move(tx));
    co_return AcceptResult::kActivated;
}

drogon::Task<bool> PostgresExchangeRepository::close(std::string exchangeId, std::optional<std::string> userId,
                                                     CloseReason reason) {
    auto tx = co_await db_->newTransactionCoro();
    const auto exchange = co_await tx->execSqlCoro(
        "SELECT status, expires_at <= now() AS overdue FROM exchanges WHERE id = $1::uuid FOR UPDATE", exchangeId);
    bool allowed = false;
    if (!exchange.empty()) {
        const auto current = exchange[0]["status"].as<std::string>();
        const bool overdue = exchange[0]["overdue"].as<bool>();
        switch (reason) {
            case CloseReason::kRejected:
                allowed = current == status::kProposed && !overdue;
                break;
            case CloseReason::kWithdrawn:
                allowed = current == status::kProposed || current == status::kActive;
                break;
            case CloseReason::kExpired:
                allowed = current == status::kProposed && overdue;
                break;
        }
    }
    if (allowed && reason == CloseReason::kRejected) {
        const auto updated = co_await tx->execSqlCoro(
            "UPDATE exchange_participants SET response = 'REJECTED', responded_at = now() "
            "WHERE exchange_id = $1::uuid AND user_id = $2::uuid AND response = 'PENDING'",
            exchangeId, userId);
        allowed = updated.affectedRows() == 1;
    }
    if (!allowed) {
        co_await commit(std::move(tx));
        co_return false;
    }

    std::string_view newStatus = status::kCancelled;
    std::string_view type = event::kWithdrawn;
    if (reason == CloseReason::kRejected) {
        newStatus = status::kRejected;
        type = event::kRejected;
    } else if (reason == CloseReason::kExpired) {
        newStatus = status::kExpired;
        type = event::kExpired;
    }
    co_await setClosed(tx, exchangeId, newStatus);
    co_await addEvent(tx, exchangeId, userId, type);
    co_await commit(std::move(tx));
    co_return true;
}

drogon::Task<std::vector<Exchange>> PostgresExchangeRepository::load(std::vector<std::string> ids) {
    std::vector<Exchange> exchanges;
    if (ids.empty()) co_return exchanges;
    const auto array = uuidArray(ids);

    const auto rows = co_await db_->execSqlCoro(
        "SELECT e.id::text AS id, e.proposer_id::text AS proposer_id, e.status, e.explanation, "
        "  e.previous_id::text AS previous_id, "
        "  (SELECT n.id::text FROM exchanges n WHERE n.previous_id = e.id ORDER BY n.created_at DESC LIMIT 1) "
        "    AS replaced_by, " SC_ISO("e.expires_at") " AS expires_at, " SC_ISO("e.accepted_at") " AS accepted_at, "
        SC_ISO("e.closed_at") " AS closed_at, " SC_ISO("e.created_at") " AS created_at "
        "FROM exchanges e WHERE e.id = ANY($1::uuid[])",
        array);
    const auto participants = co_await db_->execSqlCoro(
        "SELECT exchange_id::text AS exchange_id, user_id::text AS user_id, position::int AS position, "
        "  gives_copy_id::text AS copy_id, response FROM exchange_participants "
        "WHERE exchange_id = ANY($1::uuid[]) ORDER BY exchange_id, position",
        array);
    const auto books = co_await db_->execSqlCoro(
        "SELECT exchange_id::text AS exchange_id, copy_id::text AS copy_id, title, author, edition, language, genre, "
        "  condition, condition_notes, array_to_string(photo_ids, ',') AS photo_ids "
        "FROM exchange_snapshots WHERE exchange_id = ANY($1::uuid[])",
        array);
    const auto events = co_await db_->execSqlCoro(
        "SELECT exchange_id::text AS exchange_id, type, user_id::text AS user_id, " SC_ISO("created_at") " AS at "
        "FROM exchange_events WHERE exchange_id = ANY($1::uuid[]) ORDER BY id",
        array);

    std::map<std::string, Exchange> byId;
    for (const auto& row : rows) {
        Exchange e;
        e.id = row["id"].as<std::string>();
        e.proposerId = row["proposer_id"].as<std::string>();
        e.status = row["status"].as<std::string>();
        e.explanation = row["explanation"].as<std::string>();
        e.previousId = optionalText(row, "previous_id");
        e.replacedById = optionalText(row, "replaced_by");
        e.expiresAt = row["expires_at"].as<std::string>();
        e.acceptedAt = optionalText(row, "accepted_at");
        e.closedAt = optionalText(row, "closed_at");
        e.createdAt = row["created_at"].as<std::string>();
        byId.emplace(e.id, std::move(e));
    }
    for (const auto& row : participants) {
        byId[row["exchange_id"].as<std::string>()].participants.push_back(
            Participant{row["user_id"].as<std::string>(), row["position"].as<int>(), row["copy_id"].as<std::string>(),
                        row["response"].as<std::string>()});
    }
    for (const auto& row : books) {
        BookSnapshot book;
        book.copyId = row["copy_id"].as<std::string>();
        book.title = row["title"].as<std::string>();
        book.author = row["author"].as<std::string>();
        book.edition = row["edition"].as<std::string>();
        book.language = row["language"].as<std::string>();
        book.genre = row["genre"].as<std::string>();
        book.condition = row["condition"].as<std::string>();
        book.conditionNotes = row["condition_notes"].as<std::string>();
        const auto joined = row["photo_ids"].as<std::string>();
        for (std::size_t start = 0; start < joined.size();) {
            auto end = joined.find(',', start);
            if (end == std::string::npos) end = joined.size();
            book.photoIds.push_back(joined.substr(start, end - start));
            start = end + 1;
        }
        byId[row["exchange_id"].as<std::string>()].books.push_back(std::move(book));
    }
    for (const auto& row : events) {
        byId[row["exchange_id"].as<std::string>()].events.push_back(
            Event{row["type"].as<std::string>(), optionalText(row, "user_id"), row["at"].as<std::string>()});
    }

    // Keep the order the caller asked for.
    for (const auto& id : ids) {
        auto found = byId.find(id);
        if (found != byId.end()) exchanges.push_back(std::move(found->second));
    }
    co_return exchanges;
}

drogon::Task<std::optional<Exchange>> PostgresExchangeRepository::find(std::string exchangeId) {
    // Normalise the spelling (the URL may use capitals) before matching rows.
    const auto row = co_await db_->execSqlCoro("SELECT id::text AS id FROM exchanges WHERE id = $1::uuid", exchangeId);
    if (row.empty()) co_return std::nullopt;
    std::vector<std::string> ids;
    ids.push_back(row[0]["id"].as<std::string>());
    auto loaded = co_await load(std::move(ids));
    if (loaded.empty()) co_return std::nullopt;
    co_return std::move(loaded.front());
}

drogon::Task<bool> PostgresExchangeRepository::isParticipant(std::string exchangeId, std::string userId) {
    const auto result = co_await db_->execSqlCoro(
        "SELECT 1 FROM exchange_participants WHERE exchange_id = $1::uuid AND user_id = $2::uuid", exchangeId,
        userId);
    co_return !result.empty();
}

drogon::Task<std::pair<std::vector<Exchange>, std::int64_t>> PostgresExchangeRepository::listForUser(
    std::string userId, bool open, int page, int pageSize) {
    const std::string from =
        " FROM exchanges e JOIN exchange_participants p ON p.exchange_id = e.id "
        "WHERE p.user_id = $1::uuid AND (e.status IN ('PROPOSED', 'ACTIVE', 'DISPUTED')) = $2::boolean";
    const std::string openText = open ? "true" : "false";
    const auto counted = co_await db_->execSqlCoro("SELECT count(*) AS total" + from, userId, openText);
    const auto rows = co_await db_->execSqlCoro(
        "SELECT e.id::text AS id" + from + " ORDER BY e.created_at DESC, e.id LIMIT $3::int OFFSET $4::int", userId,
        openText, pageSize, (page - 1) * pageSize);
    std::vector<std::string> ids;
    for (const auto& row : rows) ids.push_back(row["id"].as<std::string>());
    auto exchanges = co_await load(std::move(ids));
    co_return std::make_pair(std::move(exchanges), counted[0]["total"].as<std::int64_t>());
}

drogon::Task<std::vector<std::string>> PostgresExchangeRepository::findOverdue(int limit) {
    const auto rows = co_await db_->execSqlCoro(
        "SELECT id::text AS id FROM exchanges WHERE status = 'PROPOSED' AND expires_at <= now() "
        "ORDER BY expires_at LIMIT $1::int",
        limit);
    std::vector<std::string> ids;
    for (const auto& row : rows) ids.push_back(row["id"].as<std::string>());
    co_return ids;
}

drogon::Task<bool> PostgresExchangeRepository::markDisputed(std::string exchangeId) {
    const auto rows = co_await db_->execSqlCoro(
        "UPDATE exchanges SET status = 'DISPUTED', updated_at = now() WHERE id = $1::uuid "
        "AND status IN ('ACTIVE', 'COMPLETED', 'PARTIALLY_COMPLETED') RETURNING id",
        exchangeId);
    co_return !rows.empty();
}

drogon::Task<bool> PostgresExchangeRepository::settleDispute(std::string exchangeId, std::string newStatus) {
    auto tx = co_await db_->newTransactionCoro();
    const auto current = co_await tx->execSqlCoro(
        "SELECT status FROM exchanges WHERE id = $1::uuid FOR UPDATE", exchangeId);
    if (current.empty() || current[0]["status"].as<std::string>() != status::kDisputed) {
        co_await commit(std::move(tx));
        co_return false;
    }
    // Releases only ACTIVE reservations: books that changed hands are already CONSUMED.
    co_await setClosed(tx, exchangeId, newStatus);
    co_await commit(std::move(tx));
    co_return true;
}

}  // namespace swapcycle::exchange
