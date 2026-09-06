-- Everything else a monster has been given since the shelf was built.

-- The escrow copies a listed monster out of the seller's rows and rebuilds the record from these
-- columns when the listing sells or is taken back, so a column the shelf does not have is a field
-- the monster comes back without. Five facts have been added to a monster since the shelf's
-- columns were written and none of them were added here: the contest conditions and sheen a
-- Poffin raises, the Super Contest ribbons that are the whole of a player's contest rank, where a
-- monster was caught, the label a monster brought across from a save file carries instead, and how
-- much it likes its trainer.

-- What that cost is worth more than the columns. A monster listed with four ribbons came back with
-- none, so its rank went back to Normal; one listed at 254 friendship came back at 70, which is a
-- Golbat that can no longer evolve and a Return at a third of its power; one caught on Route 210
-- came back met in the Mystery Zone. All of it silent: nothing refused, nothing logged, the
-- monster simply arrived poorer than it left.

-- The defaults match the columns these mirror on the pokemon table, so a listing standing on the
-- shelf when this lands reads back exactly as it does today rather than gaining values it never
-- had. Null is the shelf's own "this is an item listing"; the reader turns null into the same
-- default a monster row would carry.

ALTER TABLE gtl_listings
  ADD COLUMN mon_cond_cool             SMALLINT,
  ADD COLUMN mon_cond_beauty           SMALLINT,
  ADD COLUMN mon_cond_cute             SMALLINT,
  ADD COLUMN mon_cond_smart            SMALLINT,
  ADD COLUMN mon_cond_tough            SMALLINT,
  ADD COLUMN mon_sheen                 SMALLINT,
  ADD COLUMN mon_super_contest_ribbons BIGINT,
  ADD COLUMN mon_caught_region_id      SMALLINT,
  ADD COLUMN mon_caught_bank_id        SMALLINT,
  ADD COLUMN mon_caught_map_id         SMALLINT,
  ADD COLUMN mon_caught_location_label SMALLINT,
  ADD COLUMN mon_friendship            SMALLINT;
