-- Where a monster came from, for the one question the market and the ladder have to ask.

-- A save file is bytes on the player's disk. Any key the client could sign one with ships inside
-- the client, and a save edited to obey every rule the game itself obeys reads exactly like an
-- honest one. So a monster that arrives from a save is checked against what the cartridge can
-- produce, and whatever survives that is marked here rather than trusted.

-- The mark is not an accusation and it costs the player nothing they had offline: a marked monster
-- battles, evolves, holds an item and sits in the party like any other. What it may not do is enter
-- the economy or the ranked ladder, because those are the two places where one player's edited file
-- is taken out of their own game and spent on somebody else's.

-- Every row that exists was earned on this server's dice, so they all start false.

ALTER TABLE pokemon
  ADD COLUMN offline_origin BOOLEAN NOT NULL DEFAULT FALSE;

-- The shelf keeps a listed monster column for column and rebuilds the record from those columns
-- when the listing sells or is taken back, so a column it does not have is a field the monster
-- comes back without. The shelf refuses a marked monster at the counter and nothing marked should
-- ever reach this table -- but a listing is exactly the laundering move the mark exists to stop,
-- and a mark that quietly washed off in escrow would be the one failure nobody would see.

ALTER TABLE gtl_listings
  ADD COLUMN mon_offline_origin BOOLEAN;
