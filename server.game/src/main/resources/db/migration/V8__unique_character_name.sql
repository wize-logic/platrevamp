-- One name, one player. A name is how the world addresses a character -- chat, whispers, the trade
-- window, the friend list -- so two characters answering to it makes every one of those ambiguous.
-- The comparison ignores case for the same reason: "Ash" and "ash" read as the same person.
--
-- A collision already in the table is settled by seniority. The oldest character keeps the name and
-- the later ones take the first free numeric suffix that fits the column. Letting the index fail
-- instead would leave a server that cannot start, and a rename the owner can see is easier to undo
-- than that.
-- The whole file is hidden from the jOOQ code generator, which reads these migrations through H2:
-- H2 parses neither a PL/pgSQL block nor an index over an expression, and neither one changes a
-- column the generated classes carry.
-- [jooq ignore start]
DO $$
DECLARE
  dup       RECORD;
  candidate TEXT;
  n         INT;
BEGIN
  FOR dup IN
    SELECT id, name
    FROM (
      SELECT id,
             name,
             row_number() OVER (PARTITION BY lower(name) ORDER BY created_at, id) AS seniority
      FROM characters
    ) ranked
    WHERE seniority > 1
    ORDER BY id
  LOOP
    n := 2;
    LOOP
      candidate := left(dup.name, 32 - length(n::text) - 1) || '_' || n;
      EXIT WHEN NOT EXISTS (SELECT 1 FROM characters WHERE lower(name) = lower(candidate));
      n := n + 1;
    END LOOP;
    UPDATE characters SET name = candidate WHERE id = dup.id;
    RAISE NOTICE 'character % renamed to % to free the duplicate name %', dup.id, candidate, dup.name;
  END LOOP;
END $$;

DROP INDEX idx_characters_name;
CREATE UNIQUE INDEX idx_characters_name ON characters (lower(name));
-- [jooq ignore stop]
