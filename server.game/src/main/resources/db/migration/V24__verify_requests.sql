-- A request to have offline play checked: one monster, or the whole chain, at a price.

-- The chain is the evidence and the frontier is how far this server has replayed it itself. What a
-- player pays for, and what a lane runs, is a REQUEST: advance the frontier to the session the named
-- monster was born in (its personality first appears in a replayed quit), or to the end. The chain
-- is kept when the save lands and costs nothing until somebody asks; each session is replayed at
-- most once in the character's life however many requests there are, because the frontier only ever
-- moves forward. So the columns that were the chain's verdict as a whole -- the fee, the settlement,
-- the requeue -- move here, one row per ask, and the chain keeps only what is true of the chain: how
-- far it has been replayed and whether it has been found to diverge, which ends it.

CREATE TABLE verify_requests (
  id               BIGINT      NOT NULL PRIMARY KEY,
  chain_id         BIGINT      NOT NULL REFERENCES import_chains (id) ON DELETE CASCADE,
  character_id     BIGINT      NOT NULL REFERENCES characters (id) ON DELETE CASCADE,
  -- The personality of the one monster asked about, or NULL for the whole chain.
  monster_pid      INT,
  requested_at     TIMESTAMP   NOT NULL,
  -- What the walk could cost at most: every frame between the frontier and the end of the chain at
  -- the moment of asking. The fee is taken on this and the unused part goes back once the walk has
  -- stopped, because a birth found early is play nobody had to replay.
  frame_budget     BIGINT      NOT NULL,
  -- The free allowance the character had left when asking, so the fee for what was actually run is
  -- reckoned against the same line the fee taken was.
  free_frames_left BIGINT      NOT NULL,
  fee_paid         INT         NOT NULL,
  fee_refunded     INT         NOT NULL,
  frames_run       BIGINT      NOT NULL,
  -- PENDING until a lane answers; then VERIFIED, DIVERGED, INCONCLUSIVE or UNVERIFIABLE.
  verdict          VARCHAR(16) NOT NULL,
  verdict_reason   VARCHAR(256),
  -- The session the walk stopped on: the birth, the end, or where it broke.
  stopped_link     INT,
  settled_at       TIMESTAMP,
  -- A settled request a moderator put back, once, and who.
  requeued_at      TIMESTAMP,
  requeued_by      VARCHAR(64)
);

CREATE INDEX verify_requests_by_character ON verify_requests (character_id, requested_at);

-- The chain keeps its state (HELD, VERIFIED or DIVERGED) and where it diverged; everything about
-- one ask leaves it.
ALTER TABLE import_chains DROP COLUMN fee_paid;
ALTER TABLE import_chains DROP COLUMN fee_refunded;
ALTER TABLE import_chains DROP COLUMN settled_at;
ALTER TABLE import_chains DROP COLUMN requeued_at;
ALTER TABLE import_chains DROP COLUMN requeued_by;
