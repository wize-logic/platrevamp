package de.fiereu.platrevamp.server.game.offline

import de.fiereu.bytecodec.CodecException
import de.fiereu.platrevamp.common.enums.PokemonContainer
import de.fiereu.platrevamp.common.enums.PokemonStat
import io.kotest.core.spec.style.StringSpec
import io.kotest.matchers.collections.shouldContainAll
import io.kotest.matchers.nulls.shouldNotBeNull
import io.kotest.matchers.shouldBe
import io.kotest.matchers.string.shouldContain

/**
 * The save report, read as the CLIENT writes it.
 *
 * [VECTOR] is not a value this file made up: it is the output of the C encoder
 * (`mmo/src/offline_import.c`), taken from a run of it on 2026-09-04, and it is here because the
 * two ends of this format are written in different languages and nothing else compares them. A
 * change on either side that the other did not make shows up as this test failing on a field, which
 * is the cheap half of the check; the expensive half is driving a real save through a running
 * server, which is how the format was measured in the first place.
 */
class OfflineSaveWireTest :
    StringSpec({
      "a report the client wrote reads back field for field" {
        val wire = OfflineSaveWire.decode(hex(VECTOR))

        wire.saveSha256 shouldBe "a6f3595e6375180db81a5f63664d73b661c1c8310450a1468de72bde4041bce2"
        wire.clientRevision shouldBe 41
        wire.trainerId shouldBe 24680
        wire.money shouldBe 123456
        wire.badges shouldBe 0x07
        wire.playTimeSeconds shouldBe 7265
        wire.position shouldBe WirePosition(bankId = 1, mapId = 155, x = 116, y = 886)

        wire.monsters.size shouldBe 2
        val lead = wire.monsters[0]
        lead.pid shouldBe 305419896
        lead.dexId shouldBe 387
        lead.level shouldBe 22
        lead.xp shouldBe 10648
        // The engine's params run HP, ATK, DEF, SPEED, SPATK, SPDEF and the wire runs the
        // server's order; the client's own table is what turns one into the other, so a swap
        // there lands here as Speed holding what Special Attack should.
        lead.ivs shouldBe
            mapOf(
                PokemonStat.HP to 1,
                PokemonStat.ATTACK to 2,
                PokemonStat.DEFENSE to 3,
                PokemonStat.SP_ATTACK to 4,
                PokemonStat.SP_DEFENSE to 5,
                PokemonStat.SPEED to 6)
        lead.evs[PokemonStat.SP_DEFENSE] shouldBe 8
        lead.moves shouldBe listOf(OfflineMove(33, 30, 1), OfflineMove(45, 40, 0))
        lead.nickname shouldBe "TURTWIG"
        lead.otName shouldBe "PROBE"
        lead.otId shouldBe 24680
        lead.abilityId shouldBe 65
        lead.natureByte shouldBe 21
        lead.isShiny shouldBe true
        lead.heldItemId shouldBe 5017
        lead.friendship shouldBe 70
        lead.isEgg shouldBe false
        lead.container shouldBe PokemonContainer.PARTY
        lead.containerSlot shouldBe 0

        // An egg keeps its remaining cycles where a hatched monster keeps its friendship, so the
        // client sends one or the other and never both.
        val egg = wire.monsters[1]
        egg.isEgg shouldBe true
        egg.eggCyclesLeft shouldBe 20
        egg.friendship shouldBe 0
        egg.container shouldBe PokemonContainer.PC
        egg.containerSlot shouldBe 31

        wire.bag shouldBe listOf(OfflineItem(5017, 10), OfflineItem(5013, 3))
        wire.dexSeen shouldBe setOf(387, 390, 393)
        wire.dexCaught shouldBe setOf(387, 393)
        wire.flagIds shouldBe listOf(1, 271, 4096)
        wire.varIds shouldBe listOf(16531 to 3, 16400 to -2)
        wire.blocks.keys shouldBe setOf(23)
        wire.blocks.getValue(23).toList() shouldBe
            listOf(0xDE, 0xAD, 0xBE, 0xEF).map { it.toByte() }
      }

      "what it decodes to is what it encodes back" {
        val wire = OfflineSaveWire.decode(hex(VECTOR))
        OfflineSaveWire.encode(wire).toList() shouldBe hex(VECTOR).toList()
      }

      "a file that is not a report is refused by name, not by exception" {
        val e =
            runCatching {
                  OfflineSaveWire.decode(
                      byteArrayOf(
                          4,
                          'N'.code.toByte(),
                          'O'.code.toByte(),
                          'P'.code.toByte(),
                          'E'.code.toByte(),
                          1,
                          0))
                }
                .exceptionOrNull()
        (e is CodecException) shouldBe true
        e!!.message.shouldNotBeNull() shouldContain "not a save report"
      }

      "a report of a version this server does not read is refused, not guessed at" {
        val bytes = hex(VECTOR)
        bytes[5] = 99
        val e = runCatching { OfflineSaveWire.decode(bytes) }.exceptionOrNull()
        (e is CodecException) shouldBe true
        e!!.message.shouldNotBeNull() shouldContain "version 99"
      }

      // The badges and the Pokedex are story flags on this server and nothing else. Before this the
      // import collected both and dropped them on the floor: the replacement wrote the script VM's
      // half of the flag set over the whole of it, so an imported save arrived with no badges and
      // an
      // empty dex, and the trainer card had nothing to draw.
      "the checked badges and Pokedex land as the keys this server keeps them under" {
        val save = OfflineImportRequests.toSave(OfflineSaveWire.decode(hex(VECTOR)), regionId = 3)
        val landed = with(OfflineImportRequests) { save.withEarnedKeys("sinnoh") }

        landed.storyFlags shouldContainAll
            setOf(
                "sinnoh/BADGE_ID_COAL",
                "sinnoh/BADGE_ID_FOREST",
                "sinnoh/BADGE_ID_COBBLE",
                "sinnoh/DEX_SEEN_390",
                "sinnoh/DEX_CAUGHT_387",
                "sinnoh/DEX_CAUGHT_393")
        landed.storyFlags.count { it.contains("BADGE") } shouldBe 3
        // A badge whose bit is clear must not appear at all: the whole flag set is replaced, so a
        // stray key here is a badge nobody earned.
        landed.storyFlags.none { it == "sinnoh/BADGE_ID_FEN" } shouldBe true
        // The script VM's own flags cross under their own prefix and keep the engine's numbers.
        landed.storyFlags shouldContainAll setOf("sinnoh/vm/flag/271", "sinnoh/vm/flag/4096")
        landed.storyVars["sinnoh/vm/var/16531"] shouldBe 3
        landed.position.regionId shouldBe 3
        landed.position.bankId shouldBe 1
        landed.position.mapId shouldBe 155
      }
    })

private fun hex(s: String): ByteArray =
    ByteArray(s.length / 2) { s.substring(it * 2, it * 2 + 2).toInt(16).toByte() }

private const val VECTOR =
    "044f4d49520100400061366633353935653633373531383064623831613566363336363464373362363631" +
        "63316338333130343530613134363864653732626465343034316263653229000000686000004" +
        "0e2010007000000611c0000019b0074007603020078563412830100169829000001020304050600020406" +
        "080a0221001e012d002800070054555254574947050050524f4245686000004100001501991346000000" +
        "000012345678890100058700000000000000000000000000000001370028000300454747050050524f42" +
        "456860000000000000000000000114011f00020099130a00951303000300830186018901020083018901" +
        "030001000f0100100200934003001040feff01170400deadbeef"
