package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.*

/**
 * One flag of the local script VM's state. [id] is the engine's own flag number, from Platinum's
 * `generated/vars_flags.h`; it is not the GBA id space [StoryFlagUpdatePacket] carries and the two
 * must not be mixed.
 */
data class ScriptFlagEntry(
    val id: Short,
    val on: Boolean,
)

/** One variable of that state. [id] is the un-rebased engine var number (`VARS_START`-based). */
data class ScriptVarEntry(
    val id: Short,
    val value: Short,
)

/**
 * The state the client's own script VM reads and writes: the engine's `VarsFlags` save block, sent
 * as a sparse list either way.
 *
 * This packet is not retail's. 31914's server runs the cutscene and its client only ever replies to
 * a box, so there is no opcode there for either direction of this — see `mmo/DIVERGENCE.md`. Here
 * the engine's own VM runs the scene, which makes the client the writer of every gate a scene
 * branches on, and the traffic runs the other way:
 * - **s2c**, once per join and ahead of the map, is the seat: everything the server holds for this
 *   character, so the scene the engine builds is the one their progress earned. It is absolute, not
 *   a delta — a value the server does not send is a value the character does not have.
 * - **c2s** is the report: only what the VM has written since the last one. It is a statement, not
 *   a request. The write has already landed in the client's own save block and the server's part is
 *   to record it, so nothing is sent back and nothing is awaited.
 */
data class ScriptStatePacket(
    val flags: List<ScriptFlagEntry>,
    val vars: List<ScriptVarEntry>,
)

private val ScriptFlagEntryCodec: Codec<ScriptFlagEntry> =
    object : PacketCodec<ScriptFlagEntry>() {
      override fun CodecScope<ScriptFlagEntry>.body(): ScriptFlagEntry {
        val id = field(S16LE) { it.id }
        val on = field(Bool) { it.on }
        return ScriptFlagEntry(id, on)
      }
    }

private val ScriptVarEntryCodec: Codec<ScriptVarEntry> =
    object : PacketCodec<ScriptVarEntry>() {
      override fun CodecScope<ScriptVarEntry>.body(): ScriptVarEntry {
        val id = field(S16LE) { it.id }
        val value = field(S16LE) { it.value }
        return ScriptVarEntry(id, value)
      }
    }

object ScriptStatePacketCodec : PacketCodec<ScriptStatePacket>() {
  override fun CodecScope<ScriptStatePacket>.body(): ScriptStatePacket {
    val flags = field(ScriptFlagEntryCodec.listPrefixed(U16LE)) { it.flags }
    val vars = field(ScriptVarEntryCodec.listPrefixed(U16LE)) { it.vars }
    return ScriptStatePacket(flags, vars)
  }
}
