-- 015_disputes_reviews
-- Reader reports and exchange reviews. Disputes are handled by a moderator;
-- reviews are recorded after an exchange is completed.

CREATE TABLE disputes (
    id             UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    exchange_id    UUID NOT NULL REFERENCES exchanges (id) ON DELETE CASCADE,
    reported_by    UUID NOT NULL REFERENCES users (id),
    moderator_id   UUID REFERENCES users (id),
    reason         TEXT NOT NULL CHECK (char_length(reason) BETWEEN 10 AND 1000),
    status         TEXT NOT NULL DEFAULT 'OPEN'
                   CHECK (status IN ('OPEN', 'UNDER_REVIEW', 'RESOLVED', 'DISMISSED')),
    resolution     TEXT CHECK (resolution IS NULL OR char_length(resolution) BETWEEN 1 AND 1000),
    resolved_at    TIMESTAMPTZ,
    created_at     TIMESTAMPTZ NOT NULL DEFAULT now(),
    updated_at     TIMESTAMPTZ NOT NULL DEFAULT now(),
    CHECK ((status = 'RESOLVED' AND resolution IS NOT NULL AND resolved_at IS NOT NULL)
        OR (status != 'RESOLVED'))
);

CREATE INDEX idx_disputes_exchange ON disputes (exchange_id);
CREATE INDEX idx_disputes_status ON disputes (status, created_at DESC);

CREATE UNIQUE INDEX uq_disputes_open_reporter
    ON disputes (exchange_id, reported_by)
    WHERE status IN ('OPEN', 'UNDER_REVIEW');

CREATE TABLE exchange_reviews (
    id          UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    exchange_id UUID NOT NULL REFERENCES exchanges (id) ON DELETE CASCADE,
    reviewer_id UUID NOT NULL REFERENCES users (id),
    reviewee_id UUID NOT NULL REFERENCES users (id),
    rating      SMALLINT NOT NULL CHECK (rating BETWEEN 1 AND 5),
    comment     TEXT NOT NULL DEFAULT ''
                CHECK (char_length(comment) <= 1000),
    created_at  TIMESTAMPTZ NOT NULL DEFAULT now(),
    CHECK (reviewer_id <> reviewee_id),
    UNIQUE (exchange_id, reviewer_id, reviewee_id)
);

CREATE INDEX idx_exchange_reviews_reviewee ON exchange_reviews (reviewee_id);
