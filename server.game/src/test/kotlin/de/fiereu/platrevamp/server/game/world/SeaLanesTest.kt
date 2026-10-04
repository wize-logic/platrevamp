package de.fiereu.platrevamp.server.game.world

import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.maps.MapManager
import io.kotest.assertions.withClue
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.nulls.shouldNotBeNull
import io.kotest.matchers.shouldBe

private const val CANALAVE_CITY = 33
private const val IRON_ISLAND = 288

class SeaLanesTest :
    FunSpec({
      val maps = MapManager()
      val sinnoh = Region.SINNOH.wireValue

      test("every landing is a tile somebody can stand on, on a map this server has") {
        for (lane in SeaLanes.ALL) {
          for (header in listOf(lane.from, lane.to)) {
            maps
                .getMap(sinnoh, (header shr 8).toByte(), (header and 0xFF).toByte())
                .shouldNotBeNull()
          }
          val to = maps.getMap(sinnoh, (lane.to shr 8).toByte(), (lane.to and 0xFF).toByte())!!
          withClue(lane) { to.tileAt(lane.x, lane.y)!!.blocksMovement() shouldBe false }
        }
      }

      test("Canalave and Olivine's port sail to each other") {
        SeaLanes.allows(CANALAVE_CITY, SeaLanes.OLIVINE_PORT, 27, 23) shouldBe true
        SeaLanes.allows(SeaLanes.OLIVINE_PORT, CANALAVE_CITY, 44, 750) shouldBe true
      }

      test("a landing is the trip exactly: the harbour, the map and the tile") {
        SeaLanes.allows(CANALAVE_CITY, SeaLanes.OLIVINE_PORT, 27, 22) shouldBe false
        SeaLanes.allows(IRON_ISLAND, SeaLanes.OLIVINE_PORT, 27, 23) shouldBe false
        SeaLanes.allows(SeaLanes.OLIVINE_PORT, IRON_ISLAND, 100, 502) shouldBe false
      }
    })
