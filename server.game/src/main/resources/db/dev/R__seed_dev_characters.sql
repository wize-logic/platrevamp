-- The dev seed no longer creates characters either. It made them for user ids 1 and 2, which were
-- the seeded admin and test accounts; with those gone, ids 1 and 2 are whoever registers first, and
-- a fresh player would have inherited a stranger's save.
--
-- This drops what older checkouts seeded onto those two ids, by the names the seeders used: one
-- character per creatable region, plus the two finished-Sinnoh champions.
DELETE FROM characters
WHERE user_id IN (1, 2)
  AND name IN ('Kanto', 'Hoenn', 'Sinnoh', 'Lauren', 'Nathan');
