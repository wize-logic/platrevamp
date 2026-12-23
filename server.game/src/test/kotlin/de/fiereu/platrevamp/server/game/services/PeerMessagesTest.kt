package de.fiereu.platrevamp.server.game.services

import de.fiereu.platrevamp.net.game.packets.ContestCommPacket
import de.fiereu.platrevamp.net.game.packets.LinkBattleDataPacket
import de.fiereu.platrevamp.net.game.packets.TradeCommPacket
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe

/** A battle message whose header says [size] and whose body really is [body]. */
private fun message(to: Int, battler: Int, vararg body: Int, size: Int = body.size) =
    LinkBattleDataPacket(
        1,
        LinkBattleDataPacket.KIND_MESSAGE,
        (intArrayOf(to, battler, size and 0xFF, size shr 8) + body)
            .map { it.toByte() }
            .toByteArray(),
    )

class PeerMessagesTest :
    FunSpec({
      test("the messages a duel's two engines send are passed on") {
        linkBattleDataIsSound(message(1, 1, 4, 0, 0, 0), from = 0) shouldBe true
        linkBattleDataIsSound(message(1, 0, 66), from = 0) shouldBe true
        linkBattleDataIsSound(message(0, 1, 1, 0, 0, 0), from = 1) shouldBe true
        linkBattleDataIsSound(message(2, 0, 20, 1), from = 1) shouldBe true
        linkBattleDataIsSound(message(1, 0, *IntArray(255) { 20 }), from = 0) shouldBe true
      }

      test("a battle message that would index past the engine's tables is not") {
        linkBattleDataIsSound(message(1, 0, 67), from = 0) shouldBe false
        linkBattleDataIsSound(message(1, 2, 20), from = 0) shouldBe false
        linkBattleDataIsSound(message(0, 255, 1), from = 1) shouldBe false
        linkBattleDataIsSound(message(2, 0, 20, 9), from = 1) shouldBe false
        linkBattleDataIsSound(message(3, 0, 1), from = 0) shouldBe false
      }

      test("a battle message whose size is not the bytes behind it is not") {
        linkBattleDataIsSound(message(0, 1, 1, 0, 0, 0, size = 0xFFFF), from = 1) shouldBe false
        linkBattleDataIsSound(message(0, 1, 1, 0, 0, 0, size = 2), from = 1) shouldBe false
        linkBattleDataIsSound(message(0, 1, *IntArray(300)), from = 1) shouldBe false
        linkBattleDataIsSound(message(0, 1), from = 1) shouldBe false
      }

      test("the side that only presents a duel cannot command the other") {
        linkBattleDataIsSound(message(1, 0, 20), from = 1) shouldBe false
      }

      test("trade and contest commands stay inside the tables their scenes register") {
        fun trade(channel: Byte, command: Int) =
            tradeCommIsSound(TradeCommPacket(channel, command.toShort(), ByteArray(1)))
        trade(TradeCommPacket.CHANNEL_COMMAND, 22) shouldBe true
        trade(TradeCommPacket.CHANNEL_COMMAND, -1) shouldBe false
        trade(TradeCommPacket.CHANNEL_COMMAND, 14) shouldBe false
        trade(TradeCommPacket.CHANNEL_SYNC, 7) shouldBe true
        trade(9, 22) shouldBe false

        fun contest(command: Int) =
            contestCommIsSound(
                ContestCommPacket(ContestCommPacket.KIND_DATA, 1, 0, byteArrayOf(command.toByte())))
        contest(22) shouldBe true
        contest(37) shouldBe true
        contest(14) shouldBe false
        contest(200) shouldBe false
      }
    })
