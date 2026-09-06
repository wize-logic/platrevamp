package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.common.Pokemon
import de.fiereu.platrevamp.common.enums.PokemonContainer
import de.fiereu.platrevamp.net.game.packets.PokemonContainerPacket

/**
 * How many records one container packet carries.
 *
 * The packet's record count is one byte, so 255 is the hard ceiling on the wire, and the client's
 * own reader refuses a count above it. The frame the packet travels in is capped by a two-byte
 * length as well, and a monster record is up to about 280 bytes with two full-length names and
 * every tail entry: 255 of those is past the frame, and the join burst carried the whole PC in one
 * packet, so a player with a full box never received their boxes at login and the encode failed
 * silently. Two hundred of the widest record fit in the frame with room for the header.
 */
internal const val RECORDS_PER_CONTAINER_PACKET = 200

/**
 * One container as the packets that carry it: the first replaces the container, the rest merge into
 * it by monster id, which is how the client applies a container that does not fit in one. An empty
 * container is one packet, so the client's copy is cleared rather than left as it was.
 *
 * Every sender goes through here. Two copies of the chunking rule were one PC that drew right after
 * a box move and wrong after a login.
 */
internal fun containerPackets(
    container: PokemonContainer,
    pokemon: List<Pokemon>,
): List<PokemonContainerPacket> =
    pokemon
        .chunked(RECORDS_PER_CONTAINER_PACKET)
        .ifEmpty { listOf(emptyList()) }
        .mapIndexed { i, chunk ->
          PokemonContainerPacket(
              container = container,
              hasChange = i == 0,
              delete = false,
              pokemon = chunk,
          )
        }

/** Sends [pokemon] as [container], chunked. */
internal fun SessionContext.sendContainer(container: PokemonContainer, pokemon: List<Pokemon>) {
  containerPackets(container, pokemon).forEach { send(it) }
}
