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

/*
 * Where the engine's own item table starts on this wire. An item's id here is this base plus its
 * index in the engine's `generated/items.txt`, where an entry's index is its line less one -- the
 * same join the key items pocket above is cut from. HM01 is line 421 there and 5420 here; the
 * Secret Key is line 468 and 5467.
 */
const val ITEM_ID_BASE = 5000

/*
 * The TMs and HMs. They are the one pocket with a shorter stack than the rest, and they are as
 * contiguous as the key items above: TM01 is line 329 of the engine's `generated/items.txt` and
 * HM08 line 428, so on this wire (the index, which is the line less one, plus [ITEM_ID_BASE]) they
 * run 5328..5427 and end exactly where the key items begin.
 */
val TMHM_ITEM_IDS = 5328..5427

/*
 * How deep a bag stack goes, from the engine's `src/bag.c`: BAG_MAX_QUANTITY_ITEM for every pocket
 * but the TMs and HMs, which get a tenth of it. `Bag_TryAddItem` refuses an add that would take a
 * slot past its pocket's ceiling rather than clamping it, and a stack the bag refuses is a stack
 * the player cannot see, so the ceiling belongs on the side that hands the bag out.
 */
const val BAG_MAX_QUANTITY_ITEM = 999
const val BAG_MAX_QUANTITY_TMHM = 99

/** The deepest stack of [itemId] the client's bag will take. */
fun bagStackLimit(itemId: Int): Int =
    if (itemId in TMHM_ITEM_IDS) BAG_MAX_QUANTITY_TMHM else BAG_MAX_QUANTITY_ITEM
