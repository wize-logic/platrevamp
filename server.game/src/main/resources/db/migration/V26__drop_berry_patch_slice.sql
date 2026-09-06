-- The berry patches stop crossing under an id of the client's own.

-- They are a slice of the game's MISC block, and they were carved out of it under 195 because
-- another writer on the client re-stated the rival's name -- a field of the same block -- on every
-- join, so a stored copy could never win. That writer only fills a name where there is none now, so
-- the whole block crosses under its own save table entry id, 10, and the patches are part of it.

-- These rows are what the slice leaves behind, and they cannot be turned into the new block: the
-- client refuses a block that is not the width its own build says, and the rest of a MISC cannot be
-- invented -- an all-zero rival name is not the empty one the engine writes, and an all-zero extra
-- save key names a storage area rather than saying there is none. So the patches of a character who
-- has any are planted again, once.

-- Leaving them is the thing that does not work. One seat carries sixteen blocks, and a character
-- with every block this client keeps plus the world clock is exactly sixteen; a row nothing reads
-- makes it seventeen and something real is dropped in its place.
DELETE FROM character_save_block WHERE block_id = 195;
