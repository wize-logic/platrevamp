-- The contest half of a monster.
--
-- A Super Contest scores on five conditions and awards a ribbon, and both live on the monster
-- rather than on the trainer. Until this migration neither had anywhere to be kept, so a won ribbon
-- lasted exactly as long as the session that won it -- and the ribbon is not a trophy: the contest
-- hall refuses a rank above the number of that type's ribbons the monster already holds, so
-- without this every character restarted at Normal rank forever.
--
-- The conditions and sheen already have bytes of their own in the monster record on the wire; only
-- the ribbon mask needed a new place to sit. Bit layout is the game's own: four ranks per type,
-- types in order, twenty of the sixty-four used.

ALTER TABLE pokemon
  ADD COLUMN cond_cool             SMALLINT NOT NULL DEFAULT 0,
  ADD COLUMN cond_beauty           SMALLINT NOT NULL DEFAULT 0,
  ADD COLUMN cond_cute             SMALLINT NOT NULL DEFAULT 0,
  ADD COLUMN cond_smart            SMALLINT NOT NULL DEFAULT 0,
  ADD COLUMN cond_tough            SMALLINT NOT NULL DEFAULT 0,
  ADD COLUMN sheen                 SMALLINT NOT NULL DEFAULT 0,
  ADD COLUMN super_contest_ribbons BIGINT   NOT NULL DEFAULT 0;
