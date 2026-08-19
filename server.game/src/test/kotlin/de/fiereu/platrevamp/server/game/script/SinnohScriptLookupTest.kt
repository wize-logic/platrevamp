package de.fiereu.platrevamp.server.game.script

import de.fiereu.platrevamp.server.game.script.generated.sinnoh.TwinleafTownPlayerHouse2F_Wii
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe
import io.kotest.matchers.types.shouldBeSameInstanceAs

class SinnohScriptLookupTest :
    FunSpec({
      test("the Twinleaf bedroom Wii is keyed by map and numeric id") {
        val registry = ScriptRegistry.generated()
        registry.forMap(3, 1, 159, "1") shouldBeSameInstanceAs TwinleafTownPlayerHouse2F_Wii
        registry.forMap(3, 1, 159.toByte().toInt(), "1") shouldBeSameInstanceAs
            TwinleafTownPlayerHouse2F_Wii
        registry.forLabel("1") shouldBe null
        registry.forMap(3, 1, 159, "0") shouldBe null

        // Script 1 on the town outside is a different script, which is the whole reason the key
        // carries the map.
        val town = registry.forMap(3, 1, 155, "1")
        (town != null) shouldBe true
        (town !== TwinleafTownPlayerHouse2F_Wii) shouldBe true
      }
    })
