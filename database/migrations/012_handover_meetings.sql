-- 012_handover_meetings
-- Campus meeting points, the agreed meeting for each exchange, the time poll,
-- and the transfers and codes used to confirm a handover.
--
-- meeting_points         Exact public spots, each inside a general meeting area
--                        from 001. Meetings only ever happen at one of these.
-- handover_meetings      One row per exchange: where and when the readers meet.
--                        Only that exchange's participants may see it.
-- meeting_time_options   A time one reader proposes for the meeting.
-- meeting_time_votes     A reader agreeing to a proposed time. When every
--                        participant has voted for the same option, the service
--                        confirms the meeting (checked in code, not here).
-- handover_transfers     One row per book changing hands in an exchange (a 3-way
--                        swap has three). It is the record of each transfer.
--                        Partial completion is not a column: an exchange is
--                        partly complete when some of its rows are COMPLETED and
--                        some are not.
-- handover_codes         The short code the giver shows and the receiver types to
--                        confirm they have the book. Only a SHA-256 hash is stored,
--                        made from the transfer id plus the code, so one code
--                        cannot be matched against another transfer's hash.
--                        failed_attempts limits guessing.

-- Guard only: 004 is expected to define the real exchanges table, and this does
-- nothing if it has. It is here so 012 can still run on its own.
CREATE TABLE IF NOT EXISTS exchanges (
    id UUID PRIMARY KEY DEFAULT gen_random_uuid()
);

CREATE TABLE meeting_points (
    id               SMALLSERIAL PRIMARY KEY,
    meeting_area_id  SMALLINT NOT NULL REFERENCES meeting_areas (id),
    name             TEXT NOT NULL CHECK (char_length(name) BETWEEN 2 AND 80),
    description      TEXT CHECK (description IS NULL OR char_length(description) <= 200),
    active           BOOLEAN NOT NULL DEFAULT TRUE,
    UNIQUE (meeting_area_id, name)
);

INSERT INTO meeting_points (meeting_area_id, name, description)
SELECT a.id, p.name, p.description
FROM (VALUES
    ('MAIN_LIBRARY',    'Library front desk',             'Staffed, busy and well lit.'),
    ('STUDENT_UNION',   'Student Union information desk', 'Next to the main entrance.'),
    ('SCIENCE_QUARTER', 'Science Quarter atrium',         'Open ground-floor seating area.'),
    ('ARTS_QUARTER',    'Arts Quarter cafe',              'Inside the cafe, in the public seating.'),
    ('SPORTS_CENTRE',   'Sports Centre reception',        'Just inside the front doors.'),
    ('CITY_CAMPUS',     'City Campus main entrance',      'In view of the security desk.')
) AS p (area_code, name, description)
JOIN meeting_areas a ON a.code = p.area_code;

CREATE TABLE handover_meetings (
    exchange_id       UUID PRIMARY KEY REFERENCES exchanges (id) ON DELETE CASCADE,
    meeting_point_id  SMALLINT REFERENCES meeting_points (id),
    scheduled_at      TIMESTAMPTZ,
    confirmed_at      TIMESTAMPTZ,
    created_at        TIMESTAMPTZ NOT NULL DEFAULT now(),
    updated_at        TIMESTAMPTZ NOT NULL DEFAULT now(),
    -- A confirmed meeting must have both a place and a time.
    CHECK (confirmed_at IS NULL OR (meeting_point_id IS NOT NULL AND scheduled_at IS NOT NULL))
);

CREATE TABLE meeting_time_options (
    id           UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    exchange_id  UUID NOT NULL REFERENCES exchanges (id) ON DELETE CASCADE,
    proposed_by  UUID NOT NULL REFERENCES users (id),
    starts_at    TIMESTAMPTZ NOT NULL,
    created_at   TIMESTAMPTZ NOT NULL DEFAULT now(),
    UNIQUE (exchange_id, starts_at)
);

CREATE INDEX idx_meeting_time_options_exchange ON meeting_time_options (exchange_id);

CREATE TABLE meeting_time_votes (
    option_id  UUID NOT NULL REFERENCES meeting_time_options (id) ON DELETE CASCADE,
    user_id    UUID NOT NULL REFERENCES users (id) ON DELETE CASCADE,
    voted_at   TIMESTAMPTZ NOT NULL DEFAULT now(),
    PRIMARY KEY (option_id, user_id)
);

CREATE INDEX idx_meeting_time_votes_user ON meeting_time_votes (user_id);

CREATE TABLE handover_transfers (
    id            UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    exchange_id   UUID NOT NULL REFERENCES exchanges (id) ON DELETE CASCADE,
    giver_id      UUID NOT NULL REFERENCES users (id),
    receiver_id   UUID NOT NULL REFERENCES users (id),
    copy_id       UUID NOT NULL REFERENCES book_copies (id),
    status        TEXT NOT NULL DEFAULT 'PENDING' CHECK (status IN ('PENDING', 'COMPLETED', 'OVERDUE')),
    due_at        TIMESTAMPTZ NOT NULL,
    completed_at  TIMESTAMPTZ,
    created_at    TIMESTAMPTZ NOT NULL DEFAULT now(),
    CHECK (giver_id <> receiver_id),
    CHECK ((status = 'COMPLETED') = (completed_at IS NOT NULL)),
    UNIQUE (exchange_id, copy_id)
);

CREATE INDEX idx_handover_transfers_exchange ON handover_transfers (exchange_id);
-- The overdue job only ever looks at transfers still waiting.
CREATE INDEX idx_handover_transfers_due ON handover_transfers (due_at) WHERE status = 'PENDING';

CREATE TABLE handover_codes (
    id               UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    transfer_id      UUID NOT NULL REFERENCES handover_transfers (id) ON DELETE CASCADE,
    code_hash        TEXT NOT NULL CHECK (code_hash ~ '^[0-9a-f]{64}$'),
    failed_attempts  SMALLINT NOT NULL DEFAULT 0 CHECK (failed_attempts >= 0),
    expires_at       TIMESTAMPTZ NOT NULL,
    used_at          TIMESTAMPTZ,
    created_at       TIMESTAMPTZ NOT NULL DEFAULT now()
);

-- At most one live code per transfer; asking for a new one replaces it.
CREATE UNIQUE INDEX idx_handover_codes_live ON handover_codes (transfer_id) WHERE used_at IS NULL;