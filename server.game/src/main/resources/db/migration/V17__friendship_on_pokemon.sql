-- How much a monster likes its trainer.

-- The client engine runs the game's own friendship rules already: walking with a party raises it
-- every 128 steps, a level up raises it more, fainting and surviving poison lower it. None of that
-- had anywhere to be kept, so the wire carried a fixed value down to every client and every one of
-- those changes died with the session.

-- What it buys is worth the column. Golbat, Chansey, Budew, Riolu, Munchlax, Togetic and both of
-- Eevee's day and night forms evolve on friendship and on nothing else, so none of them could ever
-- evolve; and Return and Frustration take their power straight from it, which left both at the
-- floor.

-- Existing rows start where the great majority of species start rather than at 0. There is no
-- history here to preserve, because nothing was ever recorded, and a stored 0 would read as a
-- monster that has been beaten and poisoned for weeks. A monster created from now on takes its own
-- species' base instead, which is what the cartridge gives a fresh catch.

ALTER TABLE pokemon
  ADD COLUMN friendship SMALLINT NOT NULL DEFAULT 70;
