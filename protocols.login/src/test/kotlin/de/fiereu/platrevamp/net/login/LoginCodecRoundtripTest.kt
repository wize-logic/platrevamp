package de.fiereu.platrevamp.net.login

import de.fiereu.platrevamp.common.test.decodeBytes
import de.fiereu.platrevamp.common.test.encodeToBytes
import de.fiereu.platrevamp.net.login.packets.JoinGameServerPacket
import de.fiereu.platrevamp.net.login.packets.JoinGameServerPacketCodec
import de.fiereu.platrevamp.net.login.packets.MfaResponsePacket
import de.fiereu.platrevamp.net.login.packets.MfaResponsePacketCodec
import de.fiereu.platrevamp.net.login.packets.RequestGameServerListPacket
import de.fiereu.platrevamp.net.login.packets.RequestGameServerListPacketCodec
import de.fiereu.platrevamp.net.login.packets.ToSConfirmationPacket
import de.fiereu.platrevamp.net.login.packets.ToSConfirmationPacketCodec
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe

class LoginCodecRoundtripTest :
    FunSpec({
      test("RequestGameServerListPacket has no payload") {
        RequestGameServerListPacketCodec.encodeToBytes(RequestGameServerListPacket()).size shouldBe
            0
      }

      test("JoinGameServerPacket roundtrips") {
        val pkt = JoinGameServerPacket(gameServerId = 0x07u)
        val bytes = JoinGameServerPacketCodec.encodeToBytes(pkt)
        bytes.size shouldBe 1
        JoinGameServerPacketCodec.decodeBytes(bytes) shouldBe pkt
      }

      test("ToSConfirmationPacket roundtrip") {
        val pkt = ToSConfirmationPacket(confirmationKey = 1)
        ToSConfirmationPacketCodec.decodeBytes(
            ToSConfirmationPacketCodec.encodeToBytes(pkt)) shouldBe pkt
      }

      test("MfaResponsePacket roundtrips a string") {
        val pkt = MfaResponsePacket(mfaCode = "123456")
        MfaResponsePacketCodec.decodeBytes(MfaResponsePacketCodec.encodeToBytes(pkt)) shouldBe pkt
      }
    })
