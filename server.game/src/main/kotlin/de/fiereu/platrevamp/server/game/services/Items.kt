package de.fiereu.platrevamp.server.game.services

/*
 * The key items. They are story progress and one-per-save equipment, not
 * goods, and two walls are built on knowing which ids they are: the GTL
 * refuses to carry them, and the registered-item slot accepts nothing else.
 *
 * Item ids on this wire are region-5 block, 5000 plus the engine's own index
 * (mmo/include/idmap.h), and the key-items pocket is the contiguous run
 * 428..467 there: Explorer Kit at 5428 through Secret Key at 5467, forty in
 * all, Old Rod 5445 and the Poke Radar 5431 among them. Read off the item
 * data of the engine tree this client is built from; a bounds pair rather
 * than a set because the pocket really is one unbroken run. The server's own
 * Gen-5 item table cannot answer this (its kind_index is an icon row, not a
 * pocket), which is why the fact lives here as a constant with its receipt.
 */
val KEY_ITEM_IDS = 5428..5467
