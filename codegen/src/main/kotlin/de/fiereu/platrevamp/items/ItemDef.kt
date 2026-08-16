package de.fiereu.platrevamp.items

/** Not a data class on purpose. The catalogue instance is the identity, so equality is by it. */
class ItemDef(val name: String, val price: Int, val holdEffect: Int = HOLD_EFFECT_NONE) {

  /** The Everstone condition: what the game asks a held item before a monster evolves. */
  val preventsEvolution: Boolean
    get() = holdEffect == HOLD_EFFECT_NO_EVOLVE

  override fun toString(): String = name

  companion object {
    const val HOLD_EFFECT_NONE = 0

    /**
     * The DS decomp names its hold effects and the Gen 5 table the item catalogue is built from
     * numbers them, and the two are the same numbering: over the 445 items both tables carry, every
     * one of them agrees. `HOLD_EFFECT_NO_EVOLVE` is line 64 of the DS tree's
     * `item_hold_effects.txt`, and the Everstone carries 64 here.
     */
    const val HOLD_EFFECT_NO_EVOLVE = 64
  }
}
