package de.fiereu.platrevamp.server.game.session

import de.fiereu.platrevamp.common.auth.AccountRoles
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.maps.NpcDef
import de.fiereu.platrevamp.server.game.world.UndergroundExit
import java.util.concurrent.ConcurrentHashMap

/**
 * Per-session player state. Scripts run on their own coroutine while packets are answered on the
 * mailbox coroutine, and both threads touch every field here, so all of them are volatile.
 */
data class PlayerState(
    val userId: Int,
    /**
     * What this account may do beyond playing, as its join ticket stated it. Read from the ticket
     * rather than from the character, because roles belong to the account and this server has no
     * user table of its own to ask.
     */
    val roles: AccountRoles = AccountRoles.NONE,
    @field:Volatile var characterId: Long? = null,
    @field:Volatile var justWarped: Boolean = false,
    @field:Volatile var facingDirection: Direction = Direction.DOWN,
    @field:Volatile var inDialog: Boolean = false,
    @field:Volatile var dialogNpcEntityId: Long = 0,
    @field:Volatile var dialogSeqId: Int = 0,
    @field:Volatile var regionId: Int = 1,
    @field:Volatile var bankId: Int = 51,
    @field:Volatile var mapId: Int = 3,
    @field:Volatile var x: Short = 4,
    @field:Volatile var y: Short = 2,
    @field:Volatile var elevation: Int = 0,
    /**
     * What the avatar is riding, the byte `LoadEntity` and `EntityTransportation` (0x28) both
     * carry. Only the surfing bit is ever set here, and the server is the one that sets it: a
     * client cannot decide it, because deciding needs the party and the badge (SETTLED §96). It is
     * session state rather than stored state, so a player who logs out on the water comes back
     * standing on it — which is what the games do with a save made mid-surf as well.
     */
    @field:Volatile var transportation: Byte = 0,
    /**
     * Whether Strength is on for this visit. The decomp's `FLAG_STRENGTH_ACTIVE`: set when the
     * player uses the move, cleared on a map change, never stored. A boulder only slides while this
     * is true.
     */
    @field:Volatile var strengthActive: Boolean = false,
    /**
     * Where this visit's Strength boulders sit, keyed by the map's local object id. Empty means
     * every boulder is where the map put it. Cleared on a map change, the way the cartridge forgets
     * a push.
     */
    val boulderTiles: MutableMap<Int, Pair<Int, Int>> = ConcurrentHashMap(),
    /**
     * Whether this session is sitting at a trade table.
     *
     * Set while the table is open and read by
     * [de.fiereu.platrevamp.server.game.services.PokemonStorageService], which refuses to move a
     * monster between containers for as long as it is true. A settlement is two separate durable
     * writes, and a box move landing between them takes back the monster the first one just handed
     * over, which leaves the second nothing to give and both players holding a copy. The trade
     * screen owns the whole display on the cartridge, so a box gesture cannot honestly arrive
     * during one anyway.
     */
    @field:Volatile var atTradeTable: Boolean = false,
    /**
     * A script is warping and will run the destination's entry scripts itself. The arrival must not
     * start a second copy, which [inDialog] alone cannot prevent because a stray dialog packet
     * clears it while the script is parked on the map load.
     */
    @field:Volatile var scriptOwnsMapEntry: Boolean = false,
    /**
     * A white out this player is owed, because the battle that wiped their party was one a script
     * staged and that script still owns the connection. The script runner clears it and runs the
     * white out on its own coroutine once the script has ended.
     */
    @field:Volatile var pendingBlackOut: Boolean = false,
    /** Maps the client already holds. A warp sends deleteCache, which empties this. */
    val loadedMaps: MutableSet<Int> = ConcurrentHashMap.newKeySet(),
    /**
     * The npc walking behind this player, or null. Session-only: the decomp's `FLAG_HAS_PARTNER` is
     * a save flag, but a disconnect mid-walk leaves the destination map's own object to finish the
     * scene. The snapshot is the map npc at the moment they started following, so a later map can
     * spawn them without looking them up on a list they are not on.
     */
    @field:Volatile var partner: PartnerFollow? = null,
    /**
     * The surface tile this session descended into the Underground from, or null when it is not
     * down there. Session-only, like the cartridge's own answer: retail saves before the descent
     * and so resumes on the surface, and this is how a disconnect underground does the same —
     * [de.fiereu.platrevamp.server.game.world.UndergroundMap] carries the reasoning.
     */
    @field:Volatile var undergroundExit: UndergroundExit? = null,
)

/** The npc setHasPartner named, kept so a map change can spawn them again. */
data class PartnerFollow(val entityId: Long, val npc: NpcDef)

/**
 * Where the player is, from three numbers that reached here as signed bytes.
 *
 * Every id on the wire is one unsigned byte and a stored `Byte.toInt()` is negative above 127 --
 * Sinnoh's Pokemon Centers are map 159 and every ported Johto map is over 128, so this is the
 * common case rather than an edge. An unmasked id disagrees with the same address written by a
 * warp, which is enough to put two players on one map into different presence buckets and to make
 * `mapManager.getMap` answer nothing for the map the player is standing on.
 */
fun PlayerState.setMapAddress(regionId: Int, bankId: Int, mapId: Int) {
  this.regionId = regionId and 0xFF
  this.bankId = bankId and 0xFF
  this.mapId = mapId and 0xFF
}

/** Packs a map address into one key for [PlayerState.loadedMaps]. Masked for the same reason. */
fun mapCacheKey(regionId: Int, bankId: Int, mapId: Int): Int =
    ((regionId and 0xFF) shl 16) or ((bankId and 0xFF) shl 8) or (mapId and 0xFF)
