-- 012_reservations
-- One row per physical copy held by an exchange. The partial unique index is
-- the last line of defence: a copy can never be held by two exchanges at once,
-- even if application code has a bug.
--
-- ACTIVE    the copy is held (book_copies.status = 'RESERVED')
-- RELEASED  the exchange was rejected, withdrawn or expired
-- CONSUMED  the book changed hands (set by the handover module)
--
-- Records of each physical transfer belong to the handover migration.

CREATE TABLE reservations (
    id          UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    copy_id     UUID NOT NULL REFERENCES book_copies (id),
    exchange_id UUID NOT NULL REFERENCES exchanges (id) ON DELETE CASCADE,
    status      TEXT NOT NULL DEFAULT 'ACTIVE' CHECK (status IN ('ACTIVE', 'RELEASED', 'CONSUMED')),
    created_at  TIMESTAMPTZ NOT NULL DEFAULT now(),
    released_at TIMESTAMPTZ
);

CREATE UNIQUE INDEX uq_reservations_active_copy ON reservations (copy_id) WHERE status = 'ACTIVE';
CREATE INDEX idx_reservations_exchange ON reservations (exchange_id);
