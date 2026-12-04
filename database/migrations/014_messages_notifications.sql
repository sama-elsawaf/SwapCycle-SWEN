-- 014_messages_notifications
-- In-app chat for each exchange, and notifications for readers.
-- 013 is taken by the date of birth migration, and merged migrations are never
-- edited. 006 was merged as an empty placeholder, so the chat table starts here.

-- One chat per exchange, shared by its participants only.
-- The composite foreign key means a message can only be written by someone who
-- is a participant of that exchange, even if application code has a bug.
CREATE TABLE messages (
    id          BIGSERIAL PRIMARY KEY,
    exchange_id UUID NOT NULL,
    sender_id   UUID NOT NULL,
    -- Plain text only. The pages show it as text, never as HTML.
    body        TEXT NOT NULL CHECK (char_length(body) BETWEEN 1 AND 1000 AND btrim(body) <> ''),
    created_at  TIMESTAMPTZ NOT NULL DEFAULT now(),
    FOREIGN KEY (exchange_id, sender_id)
        REFERENCES exchange_participants (exchange_id, user_id) ON DELETE CASCADE
);

CREATE INDEX idx_messages_exchange ON messages (exchange_id, id);

-- One row per alert shown to one reader.
--   WANTED_BOOK_LISTED  a book matching their wish list was listed (copy_id)
--   NEW_MATCH           a new suitable swap or cycle was found
--   PROPOSAL_*          a change to a proposal they are part of (exchange_id);
--                       mirrors exchange_events
--   NEW_MESSAGE         a new chat message (exchange_id)
-- `message` is the plain-language text shown to the reader (for example why a
-- proposal expired). It must never hold contact details or handover codes.
CREATE TABLE notifications (
    id          UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    user_id     UUID NOT NULL REFERENCES users (id) ON DELETE CASCADE,
    type        TEXT NOT NULL CHECK (type IN (
        'WANTED_BOOK_LISTED', 'NEW_MATCH', 'NEW_MESSAGE',
        'PROPOSAL_RECEIVED', 'PROPOSAL_ACCEPTED', 'PROPOSAL_ACTIVATED',
        'PROPOSAL_REJECTED', 'PROPOSAL_WITHDRAWN', 'PROPOSAL_REVISED',
        'PROPOSAL_EXPIRED')),
    message     TEXT NOT NULL CHECK (char_length(message) BETWEEN 1 AND 300),
    exchange_id UUID REFERENCES exchanges (id) ON DELETE CASCADE,
    copy_id     UUID REFERENCES book_copies (id) ON DELETE CASCADE,
    read_at     TIMESTAMPTZ,
    created_at  TIMESTAMPTZ NOT NULL DEFAULT now(),
    -- Proposal and chat alerts always point at an exchange.
    CHECK (type NOT IN (
        'NEW_MESSAGE', 'PROPOSAL_RECEIVED', 'PROPOSAL_ACCEPTED', 'PROPOSAL_ACTIVATED',
        'PROPOSAL_REJECTED', 'PROPOSAL_WITHDRAWN', 'PROPOSAL_REVISED', 'PROPOSAL_EXPIRED')
        OR exchange_id IS NOT NULL),
    -- A wanted-book alert always points at the listed copy.
    CHECK (type <> 'WANTED_BOOK_LISTED' OR copy_id IS NOT NULL)
);

-- The list and the unread badge are always read per reader, newest first.
CREATE INDEX idx_notifications_user ON notifications (user_id, created_at DESC);
CREATE INDEX idx_notifications_user_unread ON notifications (user_id) WHERE read_at IS NULL;

-- Jobs can run twice, so a reader gets at most one alert per listed copy, and
-- at most one unread "new message" alert per exchange (not one per message).
CREATE UNIQUE INDEX uq_notifications_wanted_copy
    ON notifications (user_id, copy_id) WHERE type = 'WANTED_BOOK_LISTED';
CREATE UNIQUE INDEX uq_notifications_unread_message
    ON notifications (user_id, exchange_id) WHERE type = 'NEW_MESSAGE' AND read_at IS NULL;