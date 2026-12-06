-- 016_disputes
-- Reports of a problem with one book in an exchange, the evidence for them,
-- and a timestamped record of every step up to the moderator's decision.
-- Migration 007 was merged as an empty placeholder, and merged migrations are
-- never edited, so the dispute tables start here.
--
-- disputes          One report about one handover transfer, which fixes the
--                   exact book (copy), its giver and its receiver. reporter_id
--                   is NULL when the overdue-handover job opened it. At most
--                   one dispute per transfer is open at a time.
-- dispute_evidence  Photos (JPEG or PNG) a participant uploaded. The id is
--                   also the file name; files live outside the web root and
--                   are only served through an authorised route.
-- dispute_events    Who did what and when. Rows are only ever added.

CREATE TABLE disputes (
    id           UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    exchange_id  UUID NOT NULL REFERENCES exchanges (id),
    transfer_id  UUID NOT NULL REFERENCES handover_transfers (id),
    copy_id      UUID NOT NULL REFERENCES book_copies (id),
    -- The title as it was when the problem was reported, so the record stays readable.
    book_title   TEXT NOT NULL CHECK (char_length(book_title) BETWEEN 1 AND 200),
    reporter_id  UUID REFERENCES users (id),
    kind         TEXT NOT NULL CHECK (kind IN ('NOT_RECEIVED', 'CONDITION', 'WRONG_BOOK', 'OTHER', 'OVERDUE')),
    description  TEXT NOT NULL CHECK (char_length(description) BETWEEN 1 AND 2000),
    status       TEXT NOT NULL DEFAULT 'OPEN' CHECK (status IN ('OPEN', 'IN_REVIEW', 'RESOLVED', 'DISMISSED')),
    resolution   TEXT CHECK (resolution IS NULL OR char_length(resolution) BETWEEN 1 AND 2000),
    resolved_by  UUID REFERENCES users (id),
    resolved_at  TIMESTAMPTZ,
    created_at   TIMESTAMPTZ NOT NULL DEFAULT now(),
    updated_at   TIMESTAMPTZ NOT NULL DEFAULT now(),
    -- Only the job opens OVERDUE disputes, and a closed dispute always has its decision.
    CHECK ((kind = 'OVERDUE') = (reporter_id IS NULL)),
    CHECK ((status IN ('RESOLVED', 'DISMISSED')) = (resolution IS NOT NULL AND resolved_at IS NOT NULL))
);

CREATE UNIQUE INDEX uq_disputes_live_transfer ON disputes (transfer_id) WHERE status IN ('OPEN', 'IN_REVIEW');
CREATE INDEX idx_disputes_exchange ON disputes (exchange_id);
-- The moderator queue: by status, oldest first.
CREATE INDEX idx_disputes_queue ON disputes (status, created_at);

CREATE TABLE dispute_evidence (
    id            UUID PRIMARY KEY,
    dispute_id    UUID NOT NULL REFERENCES disputes (id),
    uploaded_by   UUID NOT NULL REFERENCES users (id),
    content_type  TEXT NOT NULL CHECK (content_type IN ('image/jpeg', 'image/png')),
    byte_size     INTEGER NOT NULL CHECK (byte_size > 0),
    created_at    TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE INDEX idx_dispute_evidence_dispute ON dispute_evidence (dispute_id);

CREATE TABLE dispute_events (
    id          BIGSERIAL PRIMARY KEY,
    dispute_id  UUID NOT NULL REFERENCES disputes (id),
    user_id     UUID REFERENCES users (id),
    type        TEXT NOT NULL CHECK (type IN ('OPENED', 'STATEMENT', 'EVIDENCE_ADDED', 'IN_REVIEW', 'RESOLVED', 'DISMISSED')),
    note        TEXT CHECK (note IS NULL OR char_length(note) BETWEEN 1 AND 2000),
    created_at  TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE INDEX idx_dispute_events_dispute ON dispute_events (dispute_id, id);
