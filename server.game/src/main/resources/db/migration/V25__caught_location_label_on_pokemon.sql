-- The engine's own location label for where a monster was caught.

-- Not a second copy of the region/bank/map above it. A caught monster is stamped with the LABEL of
-- the map the battle was on, and the game's 593 map headers share 125 labels, so a label names up
-- to 46 places at once and no map reads back out of it. The two columns hold different facts and
-- both are needed: a monster this server caught has the triple, and the client turns it into a
-- label of its own; a monster brought across from a save file has only the label, because the
-- label is the only thing the file keeps.

-- 0 is the label the game itself draws as "Mystery Zone", so it is both the honest default for a
-- row that predates this column and the value that changes nothing about what those rows show.

ALTER TABLE pokemon
  ADD COLUMN caught_location_label SMALLINT NOT NULL DEFAULT 0;
