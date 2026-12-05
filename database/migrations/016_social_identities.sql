-- 016_social_identities
-- Which Google, Microsoft or Apple sign-in belongs to which reader.
--
-- provider_subject is the provider's own stable id for the person. (While
-- social sign-in is mocked it is the e-mail address the reader typed; with a
-- real provider it would be the provider's "sub" value.) A reader who signs up
-- this way has no password: their password_hash is a random value nobody
-- knows. One sign-in identity belongs to exactly one reader.

CREATE TABLE social_identities (
    provider          TEXT NOT NULL CHECK (provider IN ('GOOGLE', 'MICROSOFT', 'APPLE')),
    provider_subject  TEXT NOT NULL CHECK (char_length(provider_subject) BETWEEN 1 AND 255),
    user_id           UUID NOT NULL REFERENCES users (id) ON DELETE CASCADE,
    created_at        TIMESTAMPTZ NOT NULL DEFAULT now(),
    PRIMARY KEY (provider, provider_subject)
);

CREATE INDEX idx_social_identities_user ON social_identities (user_id);
