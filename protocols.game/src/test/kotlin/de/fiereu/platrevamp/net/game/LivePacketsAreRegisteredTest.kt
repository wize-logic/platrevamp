package de.fiereu.platrevamp.net.game

import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe
import java.io.File

/**
 * Nothing in `packets/` is off the wire.
 *
 * A packet class with no registration is unreachable: the decoder never builds one and the encoder
 * has no opcode to send it under. That is a legitimate state for a shape read out of the retail
 * client before we know what it is called, and `packets/spec/` is where those live. It is not a
 * legitimate state next to the live ones, where it reads as part of the conversation -- two of them
 * had grown server handlers that could not fire.
 *
 * The check is over the source tree rather than the classpath because the question is about where a
 * file sits, which is exactly what reflection cannot see.
 */
class LivePacketsAreRegisteredTest :
    FunSpec({
      val declaration =
          Regex(
              """^(?:internal\s+)?(?:data\s+)?(?:class|object)\s+(\w*Packet)\b""",
              RegexOption.MULTILINE)

      test("every packet type outside packets/spec has an opcode") {
        val live = File("src/main/kotlin/de/fiereu/platrevamp/net/game/packets")
        live.isDirectory shouldBe true

        val declared =
            live
                .walkTopDown()
                .onEnter { it.name != "spec" }
                .filter { it.isFile && it.extension == "kt" }
                .flatMap { file -> declaration.findAll(file.readText()).map { it.groupValues[1] } }
                .toSet()
        val registered = GameProtocol.registrations.mapNotNull { it.type.simpleName }.toSet()

        (declared - registered).sorted() shouldBe emptyList()
      }
    })
