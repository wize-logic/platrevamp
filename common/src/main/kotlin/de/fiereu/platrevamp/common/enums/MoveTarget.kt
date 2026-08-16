package de.fiereu.platrevamp.common.enums

/**
 * Who a move is aimed at. [mask] is the GBA tree's own bit for the target, kept because that is
 * where these entries came from; the DS tree numbers its ranges sequentially instead, and the two
 * are lined up in the move generator by what the 351 shared moves actually use.
 *
 * The last two are ranges Gen 4 added, so no shared move witnesses them and the GBA tree has no bit
 * for either. Their masks continue the sequence and are ours, not a claim about the GBA tree.
 */
enum class MoveTarget(val mask: Int) {
  SELECTED(0),
  DEPENDS(1 shl 0),
  USER_OR_SELECTED(1 shl 1),
  RANDOM(1 shl 2),
  BOTH(1 shl 3),
  USER(1 shl 4),
  FOES_AND_ALLY(1 shl 5),
  OPPONENTS_FIELD(1 shl 6),
  USER_OR_ALLY(1 shl 7),
  SELECTED_ME_FIRST(1 shl 8),
}
