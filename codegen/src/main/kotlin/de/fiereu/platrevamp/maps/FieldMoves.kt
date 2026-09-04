package de.fiereu.platrevamp.maps

import de.fiereu.platrevamp.items.ItemDef

/**
 * One tile of a headbutt tree on a ported map.
 *
 * HeartGold's per-map headbutt table (`files/arc/headbutt.json`) lists its trees as groups of
 * tiles, and a tree is the group a tile belongs to: the source walks the coordinate list and takes
 * `index / 6` as the tree, six being the width every group is padded to. Which table a tree rolls
 * is then a function of the tree's index and the trainer's id ([secret] trees roll the secret table
 * for everyone). A tile of the map that is in no group is a tree nothing lives in, which is most of
 * them.
 */
data class HeadbuttTree(val x: Int, val y: Int, val tree: Int, val secret: Boolean)

/**
 * What a smashed rock may leave behind on a ported map.
 *
 * HeartGold rolls an item out of the rubble when the rock met no Pokemon: [odds] out of a hundred
 * (the map's own row of its `a/2/5/3` archive) and then one of the eight [items] of the table the
 * same row names, by the fixed draw `src/field/rock_smash_item.c` makes. A map whose row says zero
 * has no rubble worth anything, and carries null here.
 */
data class RockSmashRubble(val odds: Int, val items: List<ItemDef>)
