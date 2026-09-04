package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.items.ItemDef
import de.fiereu.platrevamp.items.ItemRegistry
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.net.game.packets.UndergroundTalkPacket
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

/**
 * An Apricorn tree on a ported map, answered.
 *
 * HeartGold's tree is one script on the cartridge: is the Apricorn Box in the bag, is there fruit
 * on the tree today, and the fruit into the box. The lines stay the client's (the package carries
 * them and a generated bank prints them); the two facts and the fruit are this server's, because
 * the record of who picked what today is per character and the bag is ours. A tree grows one fruit
 * a day, the source's rule: every tree is refilled when the day turns (`sub_0202AE0C` on the day
 * change, `sub_0202AE68` on the pick).
 *
 * The press rides the underground-talk opcode as `KIND_APRICORN_PICK` with the tree's index, and
 * the answer goes back as `KIND_APRICORN_VERDICT`: 0 no box, 1 nothing today, 2 plus the kind for a
 * fruit now in the bag. Which tree and which fruit are read off the map's own row -- the generator
 * marks a tree's npc `apricorn:<index>:<kind>` -- and the tree has to be the one the player faces,
 * so a client cannot pick a tree it is not standing at.
 */
@Singleton
class ApricornService
@Inject
constructor(
    private val npcService: NpcService,
    private val characterStore: CharacterStore,
    private val storyService: StoryService,
    private val storyPlayerService: StoryPlayerService,
    private val worldClock: WorldClock,
    private val items: ItemRegistry,
) {

  suspend fun onPick(event: PacketEvent<UndergroundTalkPacket>) {
    val session = event.session
    val state = session.attributes[PLAYER_STATE] ?: return
    val charId = state.characterId ?: return
    val stored = characterStore.getCharacter(charId) ?: return
    val index = event.packet.payload.firstOrNull()?.toInt()?.and(0xFF) ?: return
    // The tree is the one in front of the player, at the position and facing this server keeps
    // for the session -- the same tile a rod cast lands on and a sign press reads.
    val facing = state.facingDirection
    val npc =
        npcService.visibleNpcAt(
            session,
            state.regionId,
            state.bankId,
            state.mapId,
            state.x + facing.dx,
            state.y + facing.dy,
        )
    val tree = npc?.script?.let { TREE.matchEntire(it) }
    if (tree == null || tree.groupValues[1].toInt() != index) {
      log.info { "char=$charId picks apricorn tree $index, which is not the tree faced" }
      return answer(session, NO_BOX)
    }
    val kind = tree.groupValues[2].toInt()
    val fruit = FRUIT.getOrNull(kind - 1)
    if (fruit == null) {
      log.warn { "char=$charId picks apricorn tree $index of kind $kind, which is not a fruit" }
      return answer(session, NO_BOX)
    }
    val boxHeld = items.idsOf(Items.APRICORN_BOX).any { (stored.items[it] ?: 0) > 0 }
    if (!boxHeld) return answer(session, NO_BOX)
    val today = worldClock.now().toLocalDate().toEpochDay().toInt()
    val key = "apricorn/$index"
    if (storyService.getVar(charId, key) == today) return answer(session, NOTHING_TODAY)
    if (!storyPlayerService.giveItem(session, state, fruit, 1)) {
      log.info { "char=$charId picks a ${fruit.name} the bag cannot take" }
      return answer(session, NOTHING_TODAY)
    }
    storyService.setVar(charId, key, today)
    log.info { "char=$charId picks a ${fruit.name} from apricorn tree $index" }
    answer(session, PICKED + (kind - 1))
  }

  private fun answer(session: SessionContext, verdict: Int) {
    session.send(
        UndergroundTalkPacket(
            UndergroundTalkPacket.KIND_APRICORN_VERDICT, 0, byteArrayOf(verdict.toByte())))
  }

  companion object {
    private val TREE = Regex("""apricorn:(\d+):(\d+)""")

    /** The seven fruits in the source's own order of kinds, red to black. */
    private val FRUIT: List<ItemDef> =
        listOf(
            Items.RED_APRICORN,
            Items.YLW_APRICORN,
            Items.BLU_APRICORN,
            Items.GRN_APRICORN,
            Items.PNK_APRICORN,
            Items.WHT_APRICORN,
            Items.BLK_APRICORN,
        )
    const val NO_BOX = 0
    const val NOTHING_TODAY = 1
    const val PICKED = 2
  }
}
