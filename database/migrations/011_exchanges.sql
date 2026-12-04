-- 011_exchanges
-- Exchange proposals: a direct swap (two readers) or a three-way cycle.
-- Migrations 004 and 005 were merged as empty placeholders, and merged
-- migrations are never edited, so the exchange tables start here.
--
-- Participants form a ring ordered by `position`: each gives gives_copy_id to
-- the participant at the next position (the last gives to the first).

CREATE TABLE exchanges (
    id           UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    proposer_id  UUID NOT NULL REFERENCES users (id),
    status       TEXT NOT NULL DEFAULT 'PROPOSED' CHECK (status IN (
        'PROPOSED', 'ACTIVE', 'COMPLETED', 'PARTIALLY_COMPLETED',
        'REJECTED', 'EXPIRED', 'CANCELLED', 'DISPUTED')),
    -- Plain-language reason shown to every participant.
    explanation  TEXT NOT NULL CHECK (char_length(explanation) BETWEEN 1 AND 500),
    -- The exchange this one replaced after a revision.
    previous_id  UUID REFERENCES exchanges (id),
    -- Proposals not fully accepted by this time expire.
    expires_at   TIMESTAMPTZ NOT NULL,
    accepted_at  TIMESTAMPTZ,
    closed_at    TIMESTAMPTZ,
    created_at   TIMESTAMPTZ NOT NULL DEFAULT now(),
    updated_at   TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE INDEX idx_exchanges_expiry ON exchanges (expires_at) WHERE status = 'PROPOSED';

CREATE TABLE exchange_participants (
    exchange_id   UUID NOT NULL REFERENCES exchanges (id) ON DELETE CASCADE,
    user_id       UUID NOT NULL REFERENCES users (id),
    position      SMALLINT NOT NULL CHECK (position BETWEEN 0 AND 2),
    gives_copy_id UUID NOT NULL REFERENCES book_copies (id),
    response      TEXT NOT NULL DEFAULT 'PENDING' CHECK (response IN ('PENDING', 'ACCEPTED', 'REJECTED')),
    responded_at  TIMESTAMPTZ,
    PRIMARY KEY (exchange_id, user_id),
    UNIQUE (exchange_id, position),
    UNIQUE (exchange_id, gives_copy_id)
);

CREATE INDEX idx_exchange_participants_user ON exchange_participants (user_id);

-- The condition and photos of each copy as the participants agreed them.
-- Written when the proposal is made (the copy is locked from then on) and
-- stamped again when the last participant accepts.
CREATE TABLE exchange_snapshots (
    exchange_id     UUID NOT NULL REFERENCES exchanges (id) ON DELETE CASCADE,
    copy_id         UUID NOT NULL REFERENCES book_copies (id),
    title           TEXT NOT NULL,
    author          TEXT NOT NULL,
    edition         TEXT NOT NULL,
    language        TEXT NOT NULL,
    genre           TEXT NOT NULL,
    condition       TEXT NOT NULL,
    condition_notes TEXT NOT NULL,
    photo_ids       UUID[] NOT NULL DEFAULT '{}',
    taken_at        TIMESTAMPTZ NOT NULL DEFAULT now(),
    PRIMARY KEY (exchange_id, copy_id)
);

-- Timestamped record of who did what. user_id is NULL for system actions.
CREATE TABLE exchange_events (
    id          BIGSERIAL PRIMARY KEY,
    exchange_id UUID NOT NULL REFERENCES exchanges (id) ON DELETE CASCADE,
    user_id     UUID REFERENCES users (id),
    type        TEXT NOT NULL CHECK (type IN (
        'PROPOSED', 'ACCEPTED', 'ACTIVATED', 'REJECTED', 'WITHDRAWN', 'REVISED', 'EXPIRED')),
    created_at  TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE INDEX idx_exchange_events_exchange ON exchange_events (exchange_id, id);
