#include "HandoverRepository.h"

#include <utility>

namespace swapcycle::handover {

namespace {

// Timestamps leave the database as ISO-8601 UTC text, like the rest of the API.
#define SC_ISO(column) "to_char(" column " AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')"

std::string uuidArray(const std::vector<std::string>& ids) {
    std::string out = "{";
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i) out += ',';
        out += ids[i];
    }
    return out + "}";
}

MeetingPoint pointFrom(const drogon::orm::Row& row) {
    MeetingPoint point;
    point.id = row["id"].as<int>();
    point.areaId = row["area_id"].as<int>();
    point.areaName = row["area_name"].as<std::string>();
    point.name = row["name"].as<std::string>();
    point.description = row["description"].as<std::string>();
    return point;
}

constexpr const char* kPointSelect =
    "SELECT p.id::int AS id, p.meeting_area_id::int AS area_id, a.name AS area_name, p.name, "
    "COALESCE(p.description, '') AS description "
    "FROM meeting_points p JOIN meeting_areas a ON a.id = p.meeting_area_id WHERE p.active ";

constexpr const char* kTransferSelect =
    "SELECT t.id::text AS id, t.exchange_id::text AS exchange_id, t.giver_id::text AS giver_id, "
    "t.receiver_id::text AS receiver_id, t.copy_id::text AS copy_id, g.display_name AS giver_name, "
    "r.display_name AS receiver_name, d.title AS title, d.author AS author, t.status AS status, "
    SC_ISO("t.due_at") " AS due_at, " SC_ISO("t.completed_at") " AS completed_at "
    "FROM handover_transfers t "
    "JOIN users g ON g.id = t.giver_id JOIN users r ON r.id = t.receiver_id "
    "JOIN book_copies c ON c.id = t.copy_id JOIN book_descriptions d ON d.id = c.description_id ";

Transfer transferFrom(const drogon::orm::Row& row) {
    Transfer transfer;
    transfer.id = row["id"].as<std::string>();
    transfer.exchangeId = row["exchange_id"].as<std::string>();
    transfer.giverId = row["giver_id"].as<std::string>();
    transfer.receiverId = row["receiver_id"].as<std::string>();
    transfer.copyId = row["copy_id"].as<std::string>();
    transfer.giverName = row["giver_name"].as<std::string>();
    transfer.receiverName = row["receiver_name"].as<std::string>();
    transfer.bookTitle = row["title"].as<std::string>();
    transfer.bookAuthor = row["author"].as<std::string>();
    transfer.status = transferStatusFromString(row["status"].as<std::string>()).value_or(TransferStatus::Pending);
    transfer.dueAt = row["due_at"].as<std::string>();
    if (!row["completed_at"].isNull()) transfer.completedAt = row["completed_at"].as<std::string>();
    return transfer;
}

}  // namespace

PostgresHandoverRepository::PostgresHandoverRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

drogon::Task<std::vector<MeetingPoint>> PostgresHandoverRepository::listMeetingPoints() {
    const auto result = co_await db_->execSqlCoro(std::string(kPointSelect) + "ORDER BY a.id, p.name");
    std::vector<MeetingPoint> points;
    for (const auto& row : result) points.push_back(pointFrom(row));
    co_return points;
}

drogon::Task<std::optional<MeetingPoint>> PostgresHandoverRepository::findMeetingPoint(int id) {
    const auto result = co_await db_->execSqlCoro(std::string(kPointSelect) + "AND p.id = $1::int", id);
    if (result.empty()) co_return std::nullopt;
    co_return pointFrom(result[0]);
}

drogon::Task<bool> PostgresHandoverRepository::isParticipant(std::string exchangeId, std::string userId) {
    const auto result = co_await db_->execSqlCoro(
        "SELECT EXISTS (SELECT 1 FROM handover_transfers WHERE exchange_id = $1::uuid "
        "AND (giver_id = $2::uuid OR receiver_id = $2::uuid)) AS yes",
        exchangeId, userId);
    co_return result[0]["yes"].as<bool>();
}

drogon::Task<Meeting> PostgresHandoverRepository::getMeeting(std::string exchangeId) {
    Meeting meeting;
    meeting.exchangeId = exchangeId;

    const auto row = co_await db_->execSqlCoro(
        "SELECT m.meeting_point_id::int AS point_id, " SC_ISO("m.scheduled_at") " AS scheduled_at, "
        SC_ISO("m.confirmed_at") " AS confirmed_at FROM handover_meetings m WHERE m.exchange_id = $1::uuid",
        exchangeId);
    if (!row.empty()) {
        if (!row[0]["scheduled_at"].isNull()) meeting.scheduledAt = row[0]["scheduled_at"].as<std::string>();
        if (!row[0]["confirmed_at"].isNull()) meeting.confirmedAt = row[0]["confirmed_at"].as<std::string>();
        if (!row[0]["point_id"].isNull()) {
            // The point may have been switched off since it was chosen; it still shows for this meeting.
            const auto point = co_await db_->execSqlCoro(
                "SELECT p.id::int AS id, p.meeting_area_id::int AS area_id, a.name AS area_name, p.name, "
                "COALESCE(p.description, '') AS description FROM meeting_points p "
                "JOIN meeting_areas a ON a.id = p.meeting_area_id WHERE p.id = $1::int",
                row[0]["point_id"].as<int>());
            if (!point.empty()) meeting.point = pointFrom(point[0]);
        }
    }

    const auto options = co_await db_->execSqlCoro(
        "SELECT o.id::text AS id, " SC_ISO("o.starts_at") " AS starts_at, o.proposed_by::text AS proposed_by "
        "FROM meeting_time_options o WHERE o.exchange_id = $1::uuid ORDER BY o.starts_at",
        exchangeId);
    for (const auto& r : options) {
        TimeOption option;
        option.id = r["id"].as<std::string>();
        option.startsAt = r["starts_at"].as<std::string>();
        option.proposedBy = r["proposed_by"].as<std::string>();
        meeting.options.push_back(std::move(option));
    }

    const auto votes = co_await db_->execSqlCoro(
        "SELECT v.option_id::text AS option_id, v.user_id::text AS user_id FROM meeting_time_votes v "
        "JOIN meeting_time_options o ON o.id = v.option_id WHERE o.exchange_id = $1::uuid",
        exchangeId);
    for (const auto& r : votes) {
        for (auto& option : meeting.options) {
            if (option.id == r["option_id"].as<std::string>()) option.voterIds.push_back(r["user_id"].as<std::string>());
        }
    }

    const auto people = co_await db_->execSqlCoro(
        "SELECT DISTINCT x.person::text AS id FROM handover_transfers t, "
        "LATERAL (VALUES (t.giver_id), (t.receiver_id)) AS x (person) WHERE t.exchange_id = $1::uuid ORDER BY 1",
        exchangeId);
    for (const auto& r : people) meeting.participantIds.push_back(r["id"].as<std::string>());
    co_return meeting;
}

drogon::Task<void> PostgresHandoverRepository::setMeetingPoint(std::string exchangeId, int pointId) {
    co_await db_->execSqlCoro(
        "INSERT INTO handover_meetings (exchange_id, meeting_point_id) VALUES ($1::uuid, $2::int) "
        "ON CONFLICT (exchange_id) DO UPDATE SET meeting_point_id = EXCLUDED.meeting_point_id, updated_at = now()",
        exchangeId, pointId);
}

drogon::Task<bool> PostgresHandoverRepository::addTimeOption(std::string exchangeId, std::string userId,
                                                             std::string startsAt) {
    const auto result = co_await db_->execSqlCoro(
        "INSERT INTO meeting_time_options (exchange_id, proposed_by, starts_at) "
        "VALUES ($1::uuid, $2::uuid, $3::timestamptz) ON CONFLICT (exchange_id, starts_at) DO NOTHING",
        exchangeId, userId, startsAt);
    co_return result.affectedRows() > 0;
}

drogon::Task<bool> PostgresHandoverRepository::addVote(std::string exchangeId, std::string optionId,
                                                       std::string userId) {
    const auto found = co_await db_->execSqlCoro(
        "SELECT 1 FROM meeting_time_options WHERE id = $1::uuid AND exchange_id = $2::uuid", optionId, exchangeId);
    if (found.empty()) co_return false;
    co_await db_->execSqlCoro(
        "INSERT INTO meeting_time_votes (option_id, user_id) VALUES ($1::uuid, $2::uuid) ON CONFLICT DO NOTHING",
        optionId, userId);
    co_return true;
}

drogon::Task<void> PostgresHandoverRepository::confirmMeeting(std::string exchangeId, std::string startsAt) {
    co_await db_->execSqlCoro(
        "UPDATE handover_meetings SET scheduled_at = $2::timestamptz, confirmed_at = now(), updated_at = now() "
        "WHERE exchange_id = $1::uuid AND meeting_point_id IS NOT NULL AND confirmed_at IS NULL",
        exchangeId, startsAt);
}

drogon::Task<std::vector<Transfer>> PostgresHandoverRepository::createTransfers(std::string exchangeId,
                                                                                std::vector<NewTransfer> transfers,
                                                                                int dueInDays) {
    std::vector<std::string> givers;
    std::vector<std::string> receivers;
    std::vector<std::string> copies;
    for (const auto& transfer : transfers) {
        givers.push_back(transfer.giverId);
        receivers.push_back(transfer.receiverId);
        copies.push_back(transfer.copyId);
    }
    // One statement, so an exchange never ends up with only some of its transfers.
    co_await db_->execSqlCoro(
        "INSERT INTO handover_transfers (exchange_id, giver_id, receiver_id, copy_id, due_at) "
        "SELECT $1::uuid, x.giver, x.receiver, x.copy, now() + make_interval(days => $5::int) "
        "FROM unnest($2::uuid[], $3::uuid[], $4::uuid[]) AS x (giver, receiver, copy)",
        exchangeId, uuidArray(givers), uuidArray(receivers), uuidArray(copies), dueInDays);
    co_return co_await listTransfers(std::move(exchangeId));
}

drogon::Task<std::vector<Transfer>> PostgresHandoverRepository::listTransfers(std::string exchangeId) {
    const auto result = co_await db_->execSqlCoro(
        std::string(kTransferSelect) + "WHERE t.exchange_id = $1::uuid ORDER BY t.created_at, t.id", exchangeId);
    std::vector<Transfer> transfers;
    for (const auto& row : result) transfers.push_back(transferFrom(row));
    co_return transfers;
}

drogon::Task<std::optional<Transfer>> PostgresHandoverRepository::findTransfer(std::string transferId) {
    const auto result = co_await db_->execSqlCoro(std::string(kTransferSelect) + "WHERE t.id = $1::uuid", transferId);
    if (result.empty()) co_return std::nullopt;
    co_return transferFrom(result[0]);
}

drogon::Task<std::string> PostgresHandoverRepository::replaceCode(std::string transferId, std::string codeHash,
                                                                  int validHours) {
    // One statement: a new code replaces the transfer's live one and resets its wrong-guess count.
    const auto result = co_await db_->execSqlCoro(
        "INSERT INTO handover_codes (transfer_id, code_hash, expires_at) "
        "VALUES ($1::uuid, $2, now() + make_interval(hours => $3::int)) "
        "ON CONFLICT (transfer_id) WHERE used_at IS NULL DO UPDATE SET code_hash = EXCLUDED.code_hash, "
        "failed_attempts = 0, expires_at = EXCLUDED.expires_at, created_at = now() "
        "RETURNING " SC_ISO("expires_at") " AS expires_at",
        transferId, codeHash, validHours);
    co_return result[0]["expires_at"].as<std::string>();
}

drogon::Task<std::optional<StoredCode>> PostgresHandoverRepository::findLiveCode(std::string transferId) {
    const auto result = co_await db_->execSqlCoro(
        "SELECT id::text AS id, code_hash, failed_attempts::int AS failed_attempts, "
        "(expires_at <= now()) AS expired FROM handover_codes WHERE transfer_id = $1::uuid AND used_at IS NULL",
        transferId);
    if (result.empty()) co_return std::nullopt;
    StoredCode code;
    code.id = result[0]["id"].as<std::string>();
    code.hash = result[0]["code_hash"].as<std::string>();
    code.failedAttempts = result[0]["failed_attempts"].as<int>();
    code.expired = result[0]["expired"].as<bool>();
    co_return code;
}

drogon::Task<int> PostgresHandoverRepository::addFailedAttempt(std::string codeId) {
    const auto result = co_await db_->execSqlCoro(
        "UPDATE handover_codes SET failed_attempts = failed_attempts + 1 WHERE id = $1::uuid "
        "RETURNING failed_attempts::int AS n",
        codeId);
    co_return result.empty() ? kMaxCodeAttempts : result[0]["n"].as<int>();
}

drogon::Task<bool> PostgresHandoverRepository::completeTransfer(std::string transferId, std::string codeId) {
    // One statement, so the code is never used up without the transfer being completed (or the reverse).
    const auto result = co_await db_->execSqlCoro(
        "WITH used AS (UPDATE handover_codes SET used_at = now() WHERE id = $2::uuid AND transfer_id = $1::uuid "
        "AND used_at IS NULL RETURNING transfer_id), "
        "done AS (UPDATE handover_transfers t SET status = 'COMPLETED', completed_at = now() FROM used "
        "WHERE t.id = used.transfer_id AND t.status IN ('PENDING', 'OVERDUE') "
        "RETURNING t.id, t.exchange_id, t.copy_id), "
        // The book now belongs to the receiver's side: mark it handed over and use up its reservation.
        "copy AS (UPDATE book_copies SET status = 'TRANSFERRED' WHERE id IN (SELECT copy_id FROM done)), "
        "res AS (UPDATE reservations r SET status = 'CONSUMED' FROM done "
        "WHERE r.exchange_id = done.exchange_id AND r.copy_id = done.copy_id AND r.status = 'ACTIVE'), "
        // The exchange is complete when no other transfer is still waiting.
        "ex AS (UPDATE exchanges e SET status = 'COMPLETED', updated_at = now() FROM done "
        "WHERE e.id = done.exchange_id AND e.status = 'ACTIVE' AND NOT EXISTS ("
        "SELECT 1 FROM handover_transfers o WHERE o.exchange_id = e.id AND o.status <> 'COMPLETED' "
        "AND o.id <> done.id)) "
        "SELECT id FROM done",
        transferId, codeId);
    co_return result.size() > 0;
}

drogon::Task<std::vector<OverdueTransfer>> PostgresHandoverRepository::markOverdue() {
    const auto result = co_await db_->execSqlCoro(
        "UPDATE handover_transfers SET status = 'OVERDUE' WHERE status = 'PENDING' AND due_at < now() "
        "RETURNING id::text AS id, exchange_id::text AS exchange_id, giver_id::text AS giver_id, "
        "receiver_id::text AS receiver_id");
    std::vector<OverdueTransfer> overdue;
    for (const auto& row : result) {
        overdue.push_back(OverdueTransfer{row["id"].as<std::string>(), row["exchange_id"].as<std::string>(),
                                          row["giver_id"].as<std::string>(), row["receiver_id"].as<std::string>()});
    }
    co_return overdue;
}

}  // namespace swapcycle::handover
