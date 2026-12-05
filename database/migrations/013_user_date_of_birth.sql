-- 013_user_date_of_birth
-- Date of birth, asked for at sign-up.
--
-- Nullable on purpose: readers who signed up before this existed have none, and
-- a reader who signs in with Google, Microsoft or Apple may not give one yet.
-- The minimum age to register is checked by the account service, because "age
-- today" cannot be checked reliably by the database. The CHECK here only rejects
-- impossible dates.

ALTER TABLE users
    ADD COLUMN date_of_birth DATE
    CHECK (date_of_birth IS NULL OR date_of_birth >= DATE '1900-01-01');
    