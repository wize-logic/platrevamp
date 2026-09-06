-- Which forme a monster is wearing.

-- The record has carried a form all along and nothing has ever written it down. Giratina is the
-- one the story turns: entering the Distortion World runs the script that puts the party's
-- Giratina into Origin Forme, and that lasted exactly as long as the session -- the next join read
-- the row back, found no form in it, and handed Origin Giratina back as Altered.

-- It is not only a picture. The ranked ladder tiers a species by (dex id, form) and reads a
-- monster's form to decide which group it may be entered in, so a form nobody kept made every
-- monster answer for its ordinary forme whatever it really was.

-- 0 is the ordinary forme, which is what every existing row really is: nothing has ever been able
-- to become anything else for longer than a session.

ALTER TABLE pokemon
  ADD COLUMN form SMALLINT NOT NULL DEFAULT 0;

-- The shelf keeps a listed monster column for column and rebuilds the record from those columns
-- when the listing sells or is taken back, so a column it does not have is a field the monster
-- comes back without.

ALTER TABLE gtl_listings
  ADD COLUMN mon_form SMALLINT;
