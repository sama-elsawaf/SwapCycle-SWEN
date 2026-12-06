-- 015_reviews
-- A reader's rating and comment about another reader after a swap.
-- Migration 007 was merged as an empty placeholder, and merged migrations are
-- never edited, so the reviews table starts here.
--
-- A review is only allowed after a recorded transfer between the two readers
-- in that exchange (checked by the reviews service): transfer_id is the
-- completed handover that allowed it. One review per reader, per person, per
-- exchange. Reviews are a record: they are never edited or deleted.

CREATE TABLE reviews (
    id           UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    exchange_id  UUID NOT NULL REFERENCES exchanges (id),
    transfer_id  UUID NOT NULL REFERENCES handover_transfers (id),
    reviewer_id  UUID NOT NULL REFERENCES users (id),
    reviewee_id  UUID NOT NULL REFERENCES users (id),
    rating       SMALLINT NOT NULL CHECK (rating BETWEEN 1 AND 5),
    comment      TEXT NOT NULL DEFAULT '' CHECK (char_length(comment) <= 500),
    created_at   TIMESTAMPTZ NOT NULL DEFAULT now(),
    CHECK (reviewer_id <> reviewee_id),
    UNIQUE (exchange_id, reviewer_id, reviewee_id)
);

-- A reader's profile lists the reviews about them, newest first.
CREATE INDEX idx_reviews_reviewee ON reviews (reviewee_id, created_at DESC);
