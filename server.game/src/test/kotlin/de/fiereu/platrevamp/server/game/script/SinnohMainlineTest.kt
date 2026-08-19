package de.fiereu.platrevamp.server.game.script

import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldNotBe

/**
 * The mainline's front, as a lookup rather than a feeling.
 *
 * Every row is a gate on the chain from a new character in Twinleaf to Hearthome City, keyed the
 * `region:bank:map:id` way the map data references it. A row that stops resolving is a registry key
 * typed wrong — the one mistake a hand-written `mapOf` of a hundred entries makes — and it would
 * otherwise show up only as a scene that silently does not happen.
 */
class SinnohMainlineTest :
    FunSpec({
      val gates =
          listOf(
              // bedroom, the walk out, and the starter
              Triple("the rival at the bedroom door", intArrayOf(1, 159), "8"),
              Triple("mom and the parcel", intArrayOf(1, 158), "4"),
              Triple("Rowan's briefcase on Route 201", intArrayOf(1, 86), "2"),
              // Sandgem and the Pokedex
              Triple("the counterpart leading to the lab", intArrayOf(1, 162), "2"),
              Triple("Rowan handing over the Pokedex", intArrayOf(1, 166), "2"),
              // Route 202's gate and Jubilife
              Triple("the catching tutorial", intArrayOf(1, 87), "6"),
              Triple("the Looker blocking Route 203", intArrayOf(0, 3), "3"),
              Triple("the Poketch company president", intArrayOf(0, 3), "18"),
              Triple("the parcel handed to the rival", intArrayOf(0, 29), "1"),
              // Oreburgh and the first badge
              Triple("the Route 203 rival battle", intArrayOf(1, 88), "6"),
              Triple("the youngster walking the player to the gym", intArrayOf(0, 45), "3"),
              Triple("Roark at the bottom of the mine", intArrayOf(0, 199), "1"),
              Triple("Roark in his gym", intArrayOf(0, 47), "1"),
              // Team Galactic, the Works Key and Mars
              Triple("the Jubilife Galactic scene", intArrayOf(0, 3), "4"),
              Triple("the Floaroma Meadow grunts", intArrayOf(1, 0), "2"),
              Triple("the Valley Windworks door", intArrayOf(0, 200), "4"),
              Triple("Commander Mars in the works", intArrayOf(0, 201), "4"),
              // Eterna, Cut and the Bicycle
              Triple("Cheryl at the forest entrance", intArrayOf(0, 203), "1"),
              Triple("Cynthia handing over HM01", intArrayOf(0, 65), "1"),
              Triple("Commander Jupiter", intArrayOf(0, 75), "2"),
              Triple("Rad Rickshaw and the Bicycle", intArrayOf(0, 71), "1"),
              // the road to Hearthome
              Triple("the Route 207 Vs. Seeker", intArrayOf(1, 97), "2"),
              Triple("Cyrus in Mt. Coronet", intArrayOf(0, 207), "1"),
              Triple("the Odd Keystone on Route 208", intArrayOf(1, 98), "4"),
              // Spear Pillar into the Distortion World and out to Sendoff Spring
              Triple("Cyrus at Spear Pillar", intArrayOf(0, 220), "4"),
              Triple("Cynthia at Spear Pillar Distorted", intArrayOf(0, 221), "2"),
              Triple("the Distortion World 1F portal", intArrayOf(2, 61), "2"),
              Triple("Cyrus in the Distortion World", intArrayOf(2, 69), "5"),
              Triple("Giratina", intArrayOf(2, 70), "5"),
              Triple("the portal to Sendoff Spring", intArrayOf(2, 70), "3"),
              Triple("Cynthia at Sendoff Spring", intArrayOf(1, 11), "1"),
              // the League
              Triple("the League door guard", intArrayOf(0, 175), "1"),
              Triple("Aaron", intArrayOf(0, 177), "1"),
              Triple("Bertha", intArrayOf(0, 179), "1"),
              Triple("Flint", intArrayOf(0, 181), "1"),
              Triple("Lucian", intArrayOf(0, 183), "1"),
              Triple("Cynthia", intArrayOf(0, 185), "2"),
              Triple("the hallway to the Hall of Fame", intArrayOf(0, 186), "1"),
              Triple("the Hall of Fame", intArrayOf(0, 187), "1"),
          )

      test("every gate on the mainline to Hearthome resolves to a script") {
        val registry = ScriptRegistry.generated()
        gates.forEach { (what, where, id) ->
          withClue(what) { registry.forMap(SINNOH, where[0], where[1], id) shouldNotBe null }
        }
      }
    })

private const val SINNOH = 3

private fun <T> withClue(clue: String, block: () -> T): T =
    try {
      block()
    } catch (e: AssertionError) {
      throw AssertionError("$clue: ${e.message}", e)
    }
