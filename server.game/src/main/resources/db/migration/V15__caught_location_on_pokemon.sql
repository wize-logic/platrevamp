-- Where a monster was caught.
--
-- The summary screen prints a place and a date under every Pokemon, and until this migration the
-- place had nowhere to be kept. The party is rebuilt on the client from these records at every
-- join, so a field the record does not carry is one the engine gets a fresh answer for -- and its
-- fresh answer for a met location is zero, which the cartridge prints as "Mystery Zone". Every
-- Pokemon every player had ever caught said it was met there.
--
-- Kept as the same region/bank/map triple a warp names, because that is what the server knows and
-- what its id map already crosses; the engine's own location label is one step further on and is
-- the client's to work out. -1 is "nobody recorded it", which is every monster caught before this
-- column existed: where those were really caught is not recoverable, so they keep the honest
-- unknown rather than being backfilled to somewhere plausible.

ALTER TABLE pokemon
  ADD COLUMN caught_region_id SMALLINT NOT NULL DEFAULT -1,
  ADD COLUMN caught_bank_id   SMALLINT NOT NULL DEFAULT -1,
  ADD COLUMN caught_map_id    SMALLINT NOT NULL DEFAULT -1;
