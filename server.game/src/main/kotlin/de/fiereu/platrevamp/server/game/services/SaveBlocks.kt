package de.fiereu.platrevamp.server.game.services

/**
 * The widest save block this server will store, matching the client's own `MMO_SAVE_BLOCK_BYTES`.
 * It is a sanity bound on a blob, not a schema: the real check is on the client, which refuses a
 * seat whose length disagrees with what its own build says the block is.
 *
 * The game itself is nowhere near it. Read out of this build, the fifteen blocks the client keeps
 * come to 16,980 bytes together and the widest of them is the Battle Frontier's at 5,680.
 */
const val MAX_SAVE_BLOCK_BYTES = 8192

/** Distinct save block ids one character may hold. The client keeps fifteen. */
const val MAX_SAVE_BLOCK_IDS = 24
