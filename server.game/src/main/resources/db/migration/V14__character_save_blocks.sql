-- The save blocks the client owns the working copy of and this server records.
--
-- A handful of the game's own save blocks are classed server-owned by the client's save policy and
-- have never had a wire op: the fashion case and the contest hall's winner portraits (image clips),
-- the poffin case, the ball capsules, and the link contest placement board. Nothing seated them and
-- nothing recorded them, so an accessory won in a contest, a poffin cooked from berries and a link
-- contest result all lasted exactly as long as the session that produced them.
--
-- They are held as bytes on purpose. Each is a struct the game defines, this server has no reason
-- to understand, and no per-field op worth inventing -- a fashion case is a bitfield of what the
-- player owns. The id is the game's own save table entry id, which the client mirrors and pins.

CREATE TABLE character_save_block (
  character_id BIGINT   NOT NULL REFERENCES characters (id) ON DELETE CASCADE,
  block_id     SMALLINT NOT NULL,
  data         BYTEA    NOT NULL,
  PRIMARY KEY (character_id, block_id)
);
