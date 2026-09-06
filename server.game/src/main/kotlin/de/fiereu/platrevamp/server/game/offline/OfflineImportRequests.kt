package de.fiereu.platrevamp.server.game.offline

import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.Pokedex
import de.fiereu.platrevamp.server.game.services.VmStoryKeys

/**
 * The two translations between what a client can say about a save and what this server stores.
 *
 * The client reads its own save file, so what it has are the ENGINE's numbers: flag 1234, variable
 * 56, a badge bitfield, a Pokedex block. What the store has are keys -- `sinnoh/vm/flag/1234`,
 * `sinnoh/BADGE_ID_COAL`, `sinnoh/DEX_CAUGHT_25`. Neither end can hold both tables, so the
 * translation happens here and only here.
 *
 * It is deliberately in two halves, and the order matters. [toSave] runs BEFORE
 * [OfflineImportLegality], and carries only the script VM's own flags and variables, which cross as
 * they stand because nothing this server gates on is read from one. [withEarnedKeys] runs AFTER,
 * over the badges and the Pokedex the door has already checked -- writing a `DEX_CAUGHT_` key for a
 * species the door dropped would put back exactly what it had just taken out.
 */
internal object OfflineImportRequests {

  /**
   * The report as a save to check, keyed under [regionId]'s own prefix.
   *
   * [regionId] is the CHARACTER's region as the record holds it, never the region the session's
   * avatar happens to be standing in. These keys outlive the session, and the same field is what
   * the script seat and the Pokedex read them back under.
   */
  fun toSave(wire: OfflineSaveWire, regionId: Byte): OfflineSave =
      OfflineSave(
          trainerId = wire.trainerId,
          monsters = wire.monsters,
          money = wire.money,
          bag = wire.bag,
          badges = wire.badges,
          dexSeen = wire.dexSeen,
          dexCaught = wire.dexCaught,
          position =
              OfflinePosition(
                  regionId = regionId.toInt(),
                  bankId = wire.position.bankId,
                  mapId = wire.position.mapId,
                  x = wire.position.x,
                  y = wire.position.y,
              ),
          blackOutWarpId = wire.blackOutWarpId,
          playTimeSeconds = wire.playTimeSeconds,
          storyFlags = wire.flagIds.map { VmStoryKeys.flag(regionId, it) }.toSet(),
          storyVars =
              wire.varIds
                  .filter { it.second != 0 }
                  .associate { VmStoryKeys.variable(regionId, it.first) to it.second },
          blocks = wire.blocks,
      )

  /**
   * The checked badges and Pokedex as story flags, which is where this server keeps them.
   *
   * Without this the import replaced a character's whole flag set with the script VM's half of it,
   * and every badge and every dex entry the save carried -- and every one the character already had
   * -- went with it. The flags are the record: `LocalPlayerStatePacket.badges` and the trainer card
   * read them, and so does the dex screen.
   */
  fun OfflineSave.withEarnedKeys(regionName: String): OfflineSave {
    val earned = mutableSetOf<String>()
    Badge.entries.take(Badge.PER_REGION).forEachIndexed { bit, badge ->
      if (badges and (1 shl bit) != 0) earned += badge.keyIn(regionName)
    }
    dexSeen.forEach { earned += Pokedex.seenKey(regionName, it) }
    dexCaught.forEach { earned += Pokedex.caughtKey(regionName, it) }
    return copy(storyFlags = storyFlags + earned)
  }
}
