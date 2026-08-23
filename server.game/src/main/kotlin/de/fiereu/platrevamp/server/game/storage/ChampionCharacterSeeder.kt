package de.fiereu.platrevamp.server.game.storage

import de.fiereu.platrevamp.common.CharacterInfo
import de.fiereu.platrevamp.common.CharacterPermissions
import de.fiereu.platrevamp.common.MAX_PARTY_SIZE
import de.fiereu.platrevamp.common.Pokemon
import de.fiereu.platrevamp.common.PokemonMove
import de.fiereu.platrevamp.common.Skin
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.EVs
import de.fiereu.platrevamp.common.enums.IVs
import de.fiereu.platrevamp.common.enums.MAX_IV
import de.fiereu.platrevamp.common.enums.PokemonContainer
import de.fiereu.platrevamp.common.enums.PokemonNature
import de.fiereu.platrevamp.common.enums.PokemonStat
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.common.enums.SkinSlot
import de.fiereu.platrevamp.items.ItemRegistry
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.moves.MoveRegistry
import de.fiereu.platrevamp.pokemon.SpeciesRegistry
import de.fiereu.platrevamp.server.game.battle.BattleRng
import de.fiereu.platrevamp.server.game.battle.StatCalculator
import de.fiereu.platrevamp.server.game.battle.WildMonFactory
import de.fiereu.platrevamp.server.game.config.GameServerConfig
import de.fiereu.platrevamp.server.game.script.SinnohCompletion
import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

/** The dev accounts, in the order `R__seed_dev_users.sql` inserts them. */
private const val ADMIN_USER_ID = 1
private const val TEST_USER_ID = 2

private const val CHAMPION_LEVEL = 100

/** The cartridge's own purse ceiling, which is what a finished game tends to be sitting on. */
private const val CHAMPION_MONEY = 999_999

/** 252 into each of two stats and the six that are left into hp: the ordinary trained spread. */
private const val EV_FOCUS = 252
private const val EV_SPARE = 6

/**
 * A SkinSet type at or above this is an index into the client's own appearance catalog
 * (`mmo/src/appearance.c`), and the FOREHEAD slot is where its creator writes one. Anything below
 * is a retail cosmetic the client keeps and does not draw.
 */
private const val BODY_TYPE_BASE = 512

/** `pokefan_m`, catalog row 16 — drawn from the offered rows, not chosen for meaning. */
private const val BODY_POKEFAN_M = 16

/** `waitress`, catalog row 56 — likewise. */
private const val BODY_WAITRESS = 56

private class ChampionMon(
    val dexId: Int,
    val nature: PokemonNature,
    /** The two stats the 252s go into. The last six points go to hp. */
    val focus: Pair<PokemonStat, PokemonStat>,
    val moveIds: List<Int>,
)

private class Champion(
    val userId: Int,
    val name: String,
    val gender: CharacterGender,
    val bodyIndex: Int,
    val party: List<ChampionMon>,
)

private val CHAMPIONS =
    listOf(
        Champion(
            userId = TEST_USER_ID,
            name = "Nathan",
            gender = CharacterGender.MALE,
            bodyIndex = BODY_POKEFAN_M,
            party =
                listOf(
                    ChampionMon(
                        dexId = 389, // Torterra
                        nature = PokemonNature.ADAMANT,
                        focus = PokemonStat.ATTACK to PokemonStat.DEFENSE,
                        moveIds = listOf(452, 89, 444, 235),
                    ),
                    ChampionMon(
                        dexId = 392, // Infernape
                        nature = PokemonNature.JOLLY,
                        focus = PokemonStat.ATTACK to PokemonStat.SPEED,
                        moveIds = listOf(394, 370, 369, 444),
                    ),
                    ChampionMon(
                        dexId = 395, // Empoleon
                        nature = PokemonNature.MODEST,
                        focus = PokemonStat.SP_ATTACK to PokemonStat.SP_DEFENSE,
                        moveIds = listOf(57, 58, 447, 430),
                    ),
                    ChampionMon(
                        dexId = 398, // Staraptor
                        nature = PokemonNature.ADAMANT,
                        focus = PokemonStat.ATTACK to PokemonStat.SPEED,
                        moveIds = listOf(413, 370, 216, 355),
                    ),
                    ChampionMon(
                        dexId = 405, // Luxray
                        nature = PokemonNature.ADAMANT,
                        focus = PokemonStat.ATTACK to PokemonStat.SPEED,
                        moveIds = listOf(422, 242, 423, 276),
                    ),
                    ChampionMon(
                        dexId = 445, // Garchomp
                        nature = PokemonNature.JOLLY,
                        focus = PokemonStat.ATTACK to PokemonStat.SPEED,
                        moveIds = listOf(337, 89, 14, 424),
                    ),
                ),
        ),
        Champion(
            userId = ADMIN_USER_ID,
            name = "Lauren",
            gender = CharacterGender.FEMALE,
            bodyIndex = BODY_WAITRESS,
            party =
                listOf(
                    ChampionMon(
                        dexId = 448, // Lucario
                        nature = PokemonNature.ADAMANT,
                        focus = PokemonStat.ATTACK to PokemonStat.SPEED,
                        moveIds = listOf(370, 245, 444, 14),
                    ),
                    ChampionMon(
                        dexId = 407, // Roserade
                        nature = PokemonNature.MODEST,
                        focus = PokemonStat.SP_ATTACK to PokemonStat.SPEED,
                        moveIds = listOf(412, 188, 247, 202),
                    ),
                    ChampionMon(
                        dexId = 350, // Milotic
                        nature = PokemonNature.CALM,
                        focus = PokemonStat.SP_ATTACK to PokemonStat.SP_DEFENSE,
                        moveIds = listOf(57, 58, 105, 92),
                    ),
                    ChampionMon(
                        dexId = 468, // Togekiss
                        nature = PokemonNature.MODEST,
                        focus = PokemonStat.SP_ATTACK to PokemonStat.SPEED,
                        moveIds = listOf(403, 396, 86, 355),
                    ),
                    ChampionMon(
                        dexId = 464, // Rhyperior
                        nature = PokemonNature.ADAMANT,
                        focus = PokemonStat.ATTACK to PokemonStat.DEFENSE,
                        moveIds = listOf(89, 444, 224, 359),
                    ),
                    ChampionMon(
                        dexId = 442, // Spiritomb
                        nature = PokemonNature.CALM,
                        focus = PokemonStat.SP_ATTACK to PokemonStat.SP_DEFENSE,
                        moveIds = listOf(247, 399, 94, 261),
                    ),
                ),
        ),
    )

/**
 * Two characters who have finished Sinnoh, one on each dev account, so a session that needs a
 * played-out save does not have to play one out. They carry [SinnohCompletion]'s story state, a
 * trained party at level 100, and the Explorer Kit.
 *
 * Built through [CharacterStore.createCharacter] like every other seed, so their entity ids, their
 * region start and their skins come from the same code a real character's do; what happens after is
 * the progress they would have earned.
 */
@Singleton
class ChampionCharacterSeeder
@Inject
constructor(
    private val characterStore: CharacterStore,
    private val monFactory: WildMonFactory,
    private val species: SpeciesRegistry,
    private val moves: MoveRegistry,
    private val items: ItemRegistry,
    private val config: GameServerConfig,
) {

  suspend fun seed() {
    if (!config.db.seedDev) return
    for (champion in CHAMPIONS) seed(champion)
  }

  private suspend fun seed(champion: Champion) {
    val existing = characterStore.getCharactersByUser(champion.userId)
    val already = existing.firstOrNull { it.info.name == champion.name }
    if (already != null) {
      repair(already)
      return
    }

    val created =
        characterStore.createCharacter(
            userId = champion.userId,
            name = champion.name,
            gender = champion.gender,
            startingRegion = Region.SINNOH,
            skins = mapOf(SkinSlot.FOREHEAD to bodySkin(champion.bodyIndex)),
        )
    val characterId = created.info.id

    characterStore.updateCharacter(
        outside(created.info)
            .copy(
                permissions = created.info.permissions or CharacterPermissions.DEVELOPER,
                money = CHAMPION_MONEY,
            ))
    val party =
        champion.party.mapIndexedNotNull { slot, mon -> build(characterId, champion, slot, mon) }
    if (party.size < MAX_PARTY_SIZE) {
      log.warn { "Champion '${champion.name}' got ${party.size} of $MAX_PARTY_SIZE monsters" }
    }
    characterStore.replaceProgress(
        characterId = characterId,
        party = party,
        items = mapOf(items.idOf(Items.EXPLORER_KIT) to 1),
        storyFlags = SinnohCompletion.flags(created.storyFlags),
        storyVars = SinnohCompletion.vars(created.storyVars),
    )
    characterStore.flushCharacterAsync(characterId)
    log.info { "Seeded finished-game character '${champion.name}' for user ${champion.userId}" }
  }

  /**
   * Bring a champion seeded by an older build up to what [SinnohCompletion] says finished means.
   *
   * Only flags, and only added ones. A champion who is already here has been played — their party,
   * their bag and their position are theirs, and re-seeding would take all three away. What a later
   * build can legitimately correct is the story state it got wrong when it minted them:
   * FLAG_BAG_ACQUIRED went missing for a while, and a finished character without it cannot open
   * their own bag.
   */
  private fun repair(stored: StoredCharacter) {
    val wanted = SinnohCompletion.flags(stored.storyFlags)
    val missing = wanted - stored.storyFlags
    if (missing.isEmpty()) return
    for (flag in missing) characterStore.setStoryFlag(stored.info.id, flag)
    characterStore.flushCharacterAsync(stored.info.id)
    log.info {
      "Champion '${stored.info.name}' was missing ${missing.size} completion flag(s); added them"
    }
  }

  /**
   * Stand the character on the tile Sinnoh's own first respawn names — outside their house in
   * Twinleaf Town. A finished story has no business waking up on the bedroom tile the opening scene
   * triggers from.
   */
  private fun outside(info: CharacterInfo): CharacterInfo {
    val respawn = info.lastHealLocation ?: return info
    return info.copy(
        positionBankId = respawn.bankId,
        positionMapId = respawn.mapId,
        positionX = respawn.x,
        positionY = respawn.y,
    )
  }

  /**
   * Rolled by [WildMonFactory] so its xp curve and its id come from the same place a caught
   * monster's do, then trained: the nature, the IVs, the EVs and the moves are this team's, and the
   * hp is recomputed because the factory's was for the IVs it rolled rather than these.
   */
  private fun build(ownerId: Long, champion: Champion, slot: Int, mon: ChampionMon): Pokemon? {
    val def = species.get(mon.dexId) ?: return null
    val rolled = monFactory.create(mon.dexId, CHAMPION_LEVEL, BattleRng()) ?: return null
    val trained =
        rolled.copy(
            ownerId = ownerId,
            container = PokemonContainer.PARTY,
            containerSlot = slot.toShort(),
            ot = champion.name,
            // A nature is read back out of the seed, so the seed is how one is chosen.
            seed = mon.nature.ordinal,
            iVs = perfect(),
            eVs = trainedFor(mon),
            moves =
                mon.moveIds.map { PokemonMove(it.toShort(), (moves.get(it)?.pp ?: 0).toByte()) },
        )
    return trained.copy(hp = StatCalculator.computeAll(def, trained).hp.toShort())
  }

  private fun bodySkin(catalogIndex: Int): Skin =
      Skin(SkinSlot.FOREHEAD, (BODY_TYPE_BASE + catalogIndex).toUShort(), 0u)

  private fun perfect(): IVs =
      IVs().apply {
        hp = MAX_IV
        atk = MAX_IV
        def = MAX_IV
        spAtk = MAX_IV
        spDef = MAX_IV
        spd = MAX_IV
      }

  private fun trainedFor(mon: ChampionMon): EVs =
      EVs().apply {
        hp = EV_SPARE
        give(mon.focus.first, EV_FOCUS)
        give(mon.focus.second, EV_FOCUS)
      }

  private fun EVs.give(stat: PokemonStat, value: Int) {
    when (stat) {
      PokemonStat.HP -> hp = value
      PokemonStat.ATTACK -> atk = value
      PokemonStat.DEFENSE -> def = value
      PokemonStat.SP_ATTACK -> spAtk = value
      PokemonStat.SP_DEFENSE -> spDef = value
      PokemonStat.SPEED -> spd = value
    }
  }
}
