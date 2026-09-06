-- What a monster is suffering from.

-- Poison, a burn, paralysis, sleep and a freeze are all the client engine's: its battle sets them,
-- its Centers and its Full Heals clear them, and a poisoned party pays a hit point every four steps
-- of the field's own step chain. None of it was ever written down. A party that came out of a cave
-- poisoned came back from a relog perfectly well, so the walk back to a Center bought nothing and
-- the Antidote in the bag was for a condition no record held.

-- The engine's own condition word, kept as the number it is. There is nothing to translate it to:
-- this server has no status of its own and no rule that reads one, and every rule that does is on
-- the other side. Bits 0 to 2 are the sleep counter, then poison, burn, freeze, paralysis and bad
-- poison a bit each, and bits 8 to 11 count how long the bad poison has run -- twelve bits, which
-- is why it is not the single byte a status looks like it should be.

-- 0 is a healthy monster, which is what every existing row really is: nothing has been able to
-- carry a condition for longer than a session.

ALTER TABLE pokemon
  ADD COLUMN status SMALLINT NOT NULL DEFAULT 0;

-- The shelf keeps a listed monster column for column and rebuilds the record from those columns
-- when the listing sells or is taken back, so a column it does not have is a field the monster
-- comes back without. Null is the shelf's own "this is an item listing"; the reader turns null into
-- the same default a monster row would carry.

ALTER TABLE gtl_listings
  ADD COLUMN mon_status SMALLINT;
