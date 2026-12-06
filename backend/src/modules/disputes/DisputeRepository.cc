#include "DisputeRepository.h"

#include "common/CommitAwaiter.h"

#include <map>
#include <stdexcept>
#include <utility>

#define SC_DISPUTE_ISO(column) "to_char(" column " AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')"

namespace swapcycle::disputes {

namespace {

using drogon::orm::Row;

constexpr const char* kDisputeColumns =
    "d.id::text AS id, d.exchange_id::text AS exchange_id, d.transfer_id::text AS transfer_id, "
    "d.copy_id::text AS copy_id, d.book_title, d.reporter_id::text AS reporter_id, "
    "COALESCE(u.display_name, '') AS reporter_name, d.kind, d.description, d.status, d.resolution, "
    SC_DISPUTE_ISO("d.resolved_at") " AS resolved_at, " SC_DISPUTE_ISO("d.created_at") " AS created_at, "
    SC_DISPUTE_ISO("d.updated_at") " AS updated_at ";

std::optional<std::string> optionalText(const Row& row, const char* column) {
    if (row[column].isNull()) return std::nullopt;
    return row[column].as<std::string>();
}

Dispute toDispute(const Row& row) {
    Dispute dispute;
    dispute.id = row["id"].as<std::string>();
    dispute.exchangeId = row["exchange_id"].as<std::string>();
    dispute.transferId = row["transfer_id"].as<std::string>();
    dispute.copyId = row["copy_id"].as<std::string>();
    dispute.bookTitle = row["book_title"].as<std::string>();
    dispute.reporterId = optionalText(row, "reporter_id");
    dispute.reporterName = row["reporter_name"].as<std::string>();
    dispute.kind = row["kind"].as<std::string>();
    dispute.description = row["description"].as<std::string>();
    dispute.status = row["status"].as<std::string>();
    dispute.resolution = optionalText(row, "resolution");
    dispute.resolvedAt = optionalText(row, "resolved_at");
    dispute.createdAt = row["created_at"].as<std::string>();
    dispute.updatedAt = row["updated_at"].as<std::string>();
    return dispute;
}

Evidence toEvidence(const Row& row) {
    Evidence evidence;
    evidence.id = row["id"].as<std::string>();
    evidence.disputeId = row["dispute_id"].as<std::string>();
    evidence.uploadedBy = row["uploaded_by"].as<std::string>();
    evidence.uploaderName = row["uploader_name"].as<std::string>();
    evidence.contentType = row["content_type"].as<std::string>();
    evidence.byteSize = row["byte_size"].as<std::int64_t>();
    evidence.createdAt = row["created_at"].as<std::string>();
    return evidence;
}

std::string uuidArray(const std::vector<std::string>& ids) {
    std::string array = "{";
    for (std::size_t i = 0; i < ids.size(); ++i) array += (i ? "," : "") + ids[i];
    return array + "}";
}

std::string textArray(const std::vector<std::string>& values) {
    // Only fixed status names reach here (checked by the service), so no quoting is needed.
    return uuidArray(values);
}

constexpr const char* kEvidenceColumns =
    "e.id::text AS id, e.dispute_id::text AS dispute_id, e.uploaded_by::text AS uploaded_by, "
    "u.display_name AS uploader_name, e.content_type, e.byte_size::bigint AS byte_size, "
    SC_DISPUTE_ISO("e.created_at") " AS created_at ";

}  // namespace

PostgresDisputeRepository::PostgresDisputeRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

drogon::Task<std::optional<std::string>> PostgresDisputeRepository::create(NewDispute dispute) {
    // The partial unique index allows one open dispute per transfer, even when two reports race.
    const auto rows = co_await db_->execSqlCoro(
        "WITH created AS (INSERT INTO disputes (exchange_id, transfer_id, copy_id, book_title, reporter_id, kind, "
        "  description) VALUES ($1::uuid, $2::uuid, $3::uuid, $4, $5::uuid, $6, $7) "
        "  ON CONFLICT (transfer_id) WHERE status IN ('OPEN', 'IN_REVIEW') DO NOTHING RETURNING id, reporter_id), "
        "logged AS (INSERT INTO dispute_events (dispute_id, user_id, type) "
        "  SELECT id, reporter_id, 'OPENED' FROM created) "
        "SELECT id::text AS id FROM created",
        dispute.exchangeId, dispute.transferId, dispute.copyId, dispute.bookTitle, dispute.reporterId, dispute.kind,
        dispute.description);
    if (rows.empty()) co_return std::nullopt;
    co_return rows[0]["id"].as<std::string>();
}

drogon::Task<void> PostgresDisputeRepository::loadDetails(std::vector<Dispute>& disputes) {
    if (disputes.empty()) co_return;
    std::vector<std::string> ids;
    std::map<std::string, Dispute*> byId;
    for (auto& dispute : disputes) {
        ids.push_back(dispute.id);
        byId[dispute.id] = &dispute;
    }
    const auto array = uuidArray(ids);
    const auto evidence = co_await db_->execSqlCoro(
        std::string("SELECT ") + kEvidenceColumns +
            "FROM dispute_evidence e JOIN users u ON u.id = e.uploaded_by "
            "WHERE e.dispute_id = ANY($1::uuid[]) ORDER BY e.created_at, e.id",
        array);
    for (const auto& row : evidence) {
        auto item = toEvidence(row);
        byId[item.disputeId]->evidence.push_back(std::move(item));
    }
    const auto events = co_await db_->execSqlCoro(
        "SELECT v.dispute_id::text AS dispute_id, v.type, v.user_id::text AS user_id, "
        "COALESCE(u.display_name, '') AS user_name, v.note, " SC_DISPUTE_ISO("v.created_at") " AS created_at "
        "FROM dispute_events v LEFT JOIN users u ON u.id = v.user_id "
        "WHERE v.dispute_id = ANY($1::uuid[]) ORDER BY v.id",
        array);
    for (const auto& row : events) {
        DisputeEvent step;
        step.type = row["type"].as<std::string>();
        step.userId = optionalText(row, "user_id");
        step.userName = row["user_name"].as<std::string>();
        step.note = optionalText(row, "note");
        step.createdAt = row["created_at"].as<std::string>();
        byId[row["dispute_id"].as<std::string>()]->events.push_back(std::move(step));
    }
}

drogon::Task<std::optional<Dispute>> PostgresDisputeRepository::find(std::string disputeId) {
    const auto rows = co_await db_->execSqlCoro(
        std::string("SELECT ") + kDisputeColumns +
            "FROM disputes d LEFT JOIN users u ON u.id = d.reporter_id WHERE d.id = $1::uuid",
        disputeId);
    if (rows.empty()) co_return std::nullopt;
    std::vector<Dispute> one;
    one.push_back(toDispute(rows[0]));
    co_await loadDetails(one);
    co_return std::move(one.front());
}

drogon::Task<std::vector<Dispute>> PostgresDisputeRepository::listForExchange(std::string exchangeId) {
    const auto rows = co_await db_->execSqlCoro(
        std::string("SELECT ") + kDisputeColumns +
            "FROM disputes d LEFT JOIN users u ON u.id = d.reporter_id WHERE d.exchange_id = $1::uuid "
            "ORDER BY d.created_at DESC, d.id",
        exchangeId);
    std::vector<Dispute> disputes;
    for (const auto& row : rows) disputes.push_back(toDispute(row));
    co_await loadDetails(disputes);
    co_return disputes;
}

drogon::Task<std::pair<std::vector<Dispute>, std::int64_t>> PostgresDisputeRepository::listByStatus(
    std::vector<std::string> statuses, int page, int pageSize) {
    const auto array = textArray(statuses);
    const auto counted =
        co_await db_->execSqlCoro("SELECT count(*) AS total FROM disputes WHERE status = ANY($1::text[])", array);
    const auto rows = co_await db_->execSqlCoro(
        std::string("SELECT ") + kDisputeColumns +
            "FROM disputes d LEFT JOIN users u ON u.id = d.reporter_id WHERE d.status = ANY($1::text[]) "
            "ORDER BY d.created_at, d.id LIMIT $2::int OFFSET $3::int",
        array, pageSize, (page - 1) * pageSize);
    std::vector<Dispute> disputes;
    for (const auto& row : rows) disputes.push_back(toDispute(row));
    co_return std::make_pair(std::move(disputes), counted[0]["total"].as<std::int64_t>());
}

drogon::Task<bool> PostgresDisputeRepository::addStatement(std::string disputeId, std::string userId,
                                                           std::string note) {
    const auto rows = co_await db_->execSqlCoro(
        "WITH touched AS (UPDATE disputes SET updated_at = now() WHERE id = $1::uuid "
        "  AND status IN ('OPEN', 'IN_REVIEW') RETURNING id) "
        "INSERT INTO dispute_events (dispute_id, user_id, type, note) "
        "SELECT id, $2::uuid, 'STATEMENT', $3 FROM touched RETURNING id",
        disputeId, userId, note);
    co_return !rows.empty();
}

drogon::Task<bool> PostgresDisputeRepository::addEvidence(Evidence evidence, int maxEvidence) {
    // Lock the dispute first, then count: two parallel uploads can never both pass the limit.
    auto tx = co_await db_->newTransactionCoro();
    const auto target = co_await tx->execSqlCoro(
        "SELECT (SELECT count(*) FROM dispute_evidence WHERE dispute_id = d.id) AS files FROM disputes d "
        "WHERE d.id = $1::uuid AND d.status IN ('OPEN', 'IN_REVIEW') FOR UPDATE OF d",
        evidence.disputeId);
    const bool allowed = !target.empty() && target[0]["files"].as<std::int64_t>() < maxEvidence;
    if (allowed) {
        co_await tx->execSqlCoro(
            "INSERT INTO dispute_evidence (id, dispute_id, uploaded_by, content_type, byte_size) "
            "VALUES ($1::uuid, $2::uuid, $3::uuid, $4, $5::int)",
            evidence.id, evidence.disputeId, evidence.uploadedBy, evidence.contentType,
            static_cast<int>(evidence.byteSize));
        co_await tx->execSqlCoro(
            "WITH touched AS (UPDATE disputes SET updated_at = now() WHERE id = $1::uuid RETURNING id) "
            "INSERT INTO dispute_events (dispute_id, user_id, type) SELECT id, $2::uuid, 'EVIDENCE_ADDED' FROM touched",
            evidence.disputeId, evidence.uploadedBy);
    }
    const bool committed = co_await common::CommitAwaiter(std::move(tx));
    if (!committed) throw std::runtime_error("evidence upload did not commit");
    co_return allowed;
}

drogon::Task<bool> PostgresDisputeRepository::startReview(std::string disputeId, std::string moderatorId) {
    const auto rows = co_await db_->execSqlCoro(
        "WITH moved AS (UPDATE disputes SET status = 'IN_REVIEW', updated_at = now() "
        "  WHERE id = $1::uuid AND status = 'OPEN' RETURNING id) "
        "INSERT INTO dispute_events (dispute_id, user_id, type) SELECT id, $2::uuid, 'IN_REVIEW' FROM moved "
        "RETURNING id",
        disputeId, moderatorId);
    co_return !rows.empty();
}

drogon::Task<bool> PostgresDisputeRepository::close(std::string disputeId, std::string moderatorId,
                                                    std::string status, std::string resolution) {
    const auto rows = co_await db_->execSqlCoro(
        "WITH closed AS (UPDATE disputes SET status = $3, resolution = $4, resolved_by = $2::uuid, "
        "  resolved_at = now(), updated_at = now() WHERE id = $1::uuid AND status IN ('OPEN', 'IN_REVIEW') "
        "  RETURNING id) "
        "INSERT INTO dispute_events (dispute_id, user_id, type, note) SELECT id, $2::uuid, $3, $4 FROM closed "
        "RETURNING id",
        disputeId, moderatorId, status, resolution);
    co_return !rows.empty();
}

drogon::Task<std::optional<Evidence>> PostgresDisputeRepository::findEvidence(std::string evidenceId) {
    const auto rows = co_await db_->execSqlCoro(
        std::string("SELECT ") + kEvidenceColumns +
            "FROM dispute_evidence e JOIN users u ON u.id = e.uploaded_by WHERE e.id = $1::uuid",
        evidenceId);
    if (rows.empty()) co_return std::nullopt;
    co_return toEvidence(rows[0]);
}

drogon::Task<std::int64_t> PostgresDisputeRepository::countOpen(std::string exchangeId) {
    const auto rows = co_await db_->execSqlCoro(
        "SELECT count(*) AS total FROM disputes WHERE exchange_id = $1::uuid AND status IN ('OPEN', 'IN_REVIEW')",
        exchangeId);
    co_return rows[0]["total"].as<std::int64_t>();
}

}  // namespace swapcycle::disputes
