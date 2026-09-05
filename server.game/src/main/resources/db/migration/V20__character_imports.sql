-- What a save file did to a character, kept so it can be read back and undone.

-- An import replaces a whole character at once: party, boxes, bag, money, story and the engine
-- blocks. That is the honest shape -- two saves that both moved a monster have no field-level
-- answer -- but it means a wrong one takes everything with it. So the record the character had
-- before is written here first, whole, and the replacement happens in the same transaction. A
-- rollback is then one row: put the blob back.

-- The rest of the row is what a person needs to read a pattern without opening the blob. Two
-- imports whose levels jumped further than the play time between them could earn, the same field
-- clamped over and over, money landing exactly on the cap, a dozen imports in a day: each of those
-- is visible from these columns alone.

CREATE TABLE character_imports (
  id                BIGINT       NOT NULL PRIMARY KEY,
  character_id      BIGINT       NOT NULL REFERENCES characters (id) ON DELETE CASCADE,
  imported_at       TIMESTAMP    NOT NULL,
  -- The save's own play-time counter. A signal, never a gate: the offline clock is the player's.
  play_time_seconds INT          NOT NULL,
  -- The client's hash of the file it read. It is the client's word and nothing is decided on it;
  -- what it buys is recognising the same file arriving twice.
  save_sha256       VARCHAR(64)  NOT NULL,
  client_revision   INT          NOT NULL,
  -- The save's own trainer id pair. This server keeps no trainer id of its own, so the first
  -- import's is the character's from then on: shininess is read off it, and a second save with a
  -- different one would make the same monsters shiny or not at will.
  trainer_id        INT          NOT NULL,
  party_count       INT          NOT NULL,
  box_count         INT          NOT NULL,
  species_count     INT          NOT NULL,
  level_total       INT          NOT NULL,
  level_max         INT          NOT NULL,
  money_before      INT          NOT NULL,
  money_after       INT          NOT NULL,
  badges_before     INT          NOT NULL,
  badges_after      INT          NOT NULL,
  -- Every clamp, drop and allow-and-log the door made, one to a line. The same sentences the
  -- player was shown, so the two never disagree.
  verdicts          TEXT         NOT NULL,
  -- Filled by a replayed session, which is the only thing that can clear the provenance mark.
  -- Nothing writes these yet; they are here so the verdict lands on the import it is about rather
  -- than in a second table keyed to it.
  replay_verdict    VARCHAR(16),
  replay_frame      BIGINT,
  -- The character as it was, immediately before the replacement.
  snapshot          BYTEA        NOT NULL,
  snapshot_version  INT          NOT NULL,
  rolled_back_at    TIMESTAMP,
  rolled_back_by    VARCHAR(64),
  -- Set the moment something leaves the character: a trade settling, a monster going onto the
  -- shelf. The player's own undo is refused after that, because what it would put back is a copy
  -- of something somebody else is now holding.
  sealed_at         TIMESTAMP,
  sealed_reason     VARCHAR(64)
);

CREATE INDEX character_imports_by_character ON character_imports (character_id, imported_at);

-- The refusals, on disk.

-- The counters this mirrors live in memory and turn over in ten minutes, which is the right window
-- for "is this session doing it right now" and the wrong one for the only question anybody asks
-- later: has this account done it before. A restart used to be an amnesty.

CREATE TABLE violations (
  character_id BIGINT       NOT NULL REFERENCES characters (id) ON DELETE CASCADE,
  kind         VARCHAR(32)  NOT NULL,
  total        BIGINT       NOT NULL,
  first_at     TIMESTAMP    NOT NULL,
  last_at      TIMESTAMP    NOT NULL,
  last_detail  VARCHAR(256) NOT NULL,
  PRIMARY KEY (character_id, kind)
);
