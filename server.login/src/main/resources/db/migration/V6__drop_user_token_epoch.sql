-- Remember me is a row in remember_me_tokens now, not a signature, so revoking one is deleting it
-- (V4). The epoch column existed to invalidate signatures that had already been handed out; nothing
-- has written it or compared it since, and a column nobody maintains reads as a control that works.
ALTER TABLE users
  DROP COLUMN token_epoch;
