package de.fiereu.platrevamp.server.game.offline

import de.fiereu.platrevamp.common.ALL_SUPER_CONTEST_RIBBONS
import de.fiereu.platrevamp.common.MAX_FRIENDSHIP
import de.fiereu.platrevamp.common.MAX_MOVE_SLOTS
import de.fiereu.platrevamp.common.MAX_PARTY_SIZE
import de.fiereu.platrevamp.common.enums.Ability
import de.fiereu.platrevamp.common.enums.MAX_IV
import de.fiereu.platrevamp.common.enums.PokemonContainer
import de.fiereu.platrevamp.common.enums.PokemonNature
import de.fiereu.platrevamp.common.enums.PokemonStat
import de.fiereu.platrevamp.common.enums.TileBehavior
import de.fiereu.platrevamp.items.ItemRegistry
import de.fiereu.platrevamp.maps.MapDef
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.moves.MoveRegistry
import de.fiereu.platrevamp.offline.CartridgeLimits
import de.fiereu.platrevamp.pokemon.EvolutionRegistry
import de.fiereu.platrevamp.pokemon.LearnsetRegistry
import de.fiereu.platrevamp.pokemon.MoveSourceRegistry
import de.fiereu.platrevamp.pokemon.SpeciesDef
import de.fiereu.platrevamp.pokemon.SpeciesRegistry
import de.fiereu.platrevamp.server.game.battle.ExpCurves
import de.fiereu.platrevamp.server.game.services.ITEM_ID_BASE
import de.fiereu.platrevamp.server.game.services.KEY_ITEM_IDS
import de.fiereu.platrevamp.server.game.services.MAX_SAVE_BLOCK_BYTES
import de.fiereu.platrevamp.server.game.services.MAX_SAVE_BLOCK_IDS
import de.fiereu.platrevamp.server.game.storage.PC_STORAGE_SIZE
import javax.inject.Inject
import javax.inject.Singleton

/**
 * The door an offline save comes back through: every field measured against what the cartridge can
 * produce.
 *
 * Three answers and only three. A value out of range is CLAMPED into it; a thing the cartridge
 * cannot make is DROPPED and named; a thing there is no table for is ALLOWED and written down, so a
 * table that arrives later can be run back over the log. A fourth, REFUSED, turns the whole import
 * away, and only the structural rows may raise one -- a party of nine, a box slot past the end of
 * the storage -- because those are shapes an honest playthrough cannot write and everything else is
 * one field of one monster, which is never worth turning a player's save away over.
 *
 * Nothing here writes anything. The save on the player's disk is untouched whatever this decides,
 * and the reading is returned rather than applied, so the caller can show it, log it and only then
 * land it.
 *
 * What this layer cannot do, said plainly so nobody builds a guard that cannot exist: a save edited
 * to obey every rule the game itself obeys is indistinguishable from an honest one. A legal,
 * level-100, six-perfect-IV team passes here. Keeping that out of the market and the ladder is the
 * provenance mark's job, not this one's.
 */
@Singleton
class OfflineImportLegality
@Inject
constructor(
    private val species: SpeciesRegistry,
    private val learnsets: LearnsetRegistry,
    private val moveSources: MoveSourceRegistry,
    private val evolutions: EvolutionRegistry,
    private val moves: MoveRegistry,
    private val items: ItemRegistry,
    private val maps: MapManager,
    private val cartridge: CartridgeLimits,
) {

  fun check(save: OfflineSave, context: ImportContext): LegalityResult {
    val verdicts = mutableListOf<ImportVerdict>()

    val structural = refuseStructural(save)
    if (structural != null) return LegalityResult(null, listOf(structural))

    val foreign = refuseForeign(save, context)
    if (foreign != null) return LegalityResult(null, listOf(foreign))

    val kept = mutableListOf<OfflineMonster>()
    val seenPids = mutableSetOf<Int>()
    for (monster in save.monsters) {
      val checked = checkMonster(monster, context, seenPids, verdicts)
      if (checked != null) {
        kept += checked
        seenPids += checked.pid
      }
    }

    return LegalityResult(
        save.copy(
            trainerId = trainerId(save, context, verdicts),
            monsters = kept,
            money = money(save.money, verdicts),
            bag = bag(save.bag, verdicts),
            badges = badges(save.badges, verdicts),
            dexSeen =
                save.dexSeen.filter { known(it) }.toSet() + save.dexCaught.filter { known(it) },
            dexCaught = dexCaught(save, verdicts),
            position = position(save.position, context, verdicts),
            blocks = blocks(save.blocks, context, verdicts),
        ),
        verdicts + playTime(save.playTimeSeconds) + story(save),
    )
  }

  /**
   * Whose game this is, which is the one question the rest of this file does not ask.
   *
   * Everything below checks whether a save COULD have been played. None of it checks whether it was
   * played by the character it is landing on, and a save file is a file: it can be copied, posted,
   * handed round a chat. Without this row a player could drop somebody else's finished game onto
   * their own account and keep the half of it that carries no mark -- eight badges, a cleared
   * story, a filled Pokedex, the key items -- because [OfflineImportService] only ever marks
   * MONSTERS ([Pokemon.offlineOrigin], migration V19). Badges are not decoration here either: the
   * server reads them to decide whether a field move may be used, so imported ones open real map.
   *
   * The test is identity, and it has two halves because a character can be known to this server in
   * two different ways:
   * - **It has imported before**, so it has a trainer id of its own -- the first import's, adopted
   *   and kept ([trainerId] below). Every save of that game carries the same pair, and a save
   *   carrying another one was played as somebody else.
   * - **It holds Pokemon here**, so its own record names them. A save this character was playing
   *   shares them: "continue offline" writes the file and leaves the record standing, so the two
   *   are copies of one game. A save that shares not one personality value with the character is
   *   not a copy of that game.
   *
   * A character that is neither -- no imports and no Pokemon -- is a new one, and that is the
   * offline-first arrival the release exists for: a player who played Sinnoh with no server and is
   * bringing it online for the first time. Nothing here can tell that from a stranger's file, and
   * no inspection can, so it is allowed and everything it brings stays marked; what stops it being
   * a way in is that a chain anchored on somebody else's export can never verify, so the mark never
   * comes off ([ReplayAdmission]).
   *
   * REFUSED WHOLE rather than half-taken, and the message says what to do instead. A save that is
   * not this character's game is not a save to merge -- there is no field-by-field answer to two
   * different games -- and the right home for it is a character of its own, where the first import
   * adopts its trainer id and it starts life as what it is.
   *
   * The one false positive is a character that exported, then offline released or traded away every
   * Pokemon the server still knows about, so the returning save shares none of them. It is rare, it
   * is recoverable (import onto a new character, or a moderator rolls the record), and it is the
   * side to be wrong on: the other way round costs somebody else's cleared game on your account.
   */
  private fun refuseForeign(save: OfflineSave, context: ImportContext): Refused? {
    if (context.serverTrainerId != 0) {
      if (save.trainerId == context.serverTrainerId) return null
      return Refused(
          WHOSE_GAME,
          "the save was played as trainer ${save.trainerId} and this character's own games are" +
              " trainer ${context.serverTrainerId}'s; a different trainer id is a different game," +
              " so bring it in on a new character rather than over this one")
    }
    if (context.exportedPids.isNotEmpty() &&
        save.monsters.none { it.pid in context.exportedPids }) {
      return Refused(
          WHOSE_GAME,
          "not one of the ${context.exportedPids.size} Pokemon this character holds is in the" +
              " save, so this is not the game it was playing; bring it in on a new character" +
              " rather than over this one")
    }
    return null
  }

  // ---- the structural rows, the only ones that may turn a save away -------------------------

  private fun refuseStructural(save: OfflineSave): Refused? {
    val party = save.monsters.filter { it.container == PokemonContainer.PARTY }
    if (party.size > MAX_PARTY_SIZE) {
      return Refused("party", "${party.size} in a party of at most $MAX_PARTY_SIZE")
    }
    val strayParty = party.firstOrNull { it.containerSlot !in 0 until MAX_PARTY_SIZE }
    if (strayParty != null) {
      return Refused("party", "a monster in slot ${strayParty.containerSlot} of $MAX_PARTY_SIZE")
    }
    val boxed = save.monsters.filter { it.container == PokemonContainer.PC }
    val past = boxed.firstOrNull { it.containerSlot !in 0 until PC_STORAGE_SIZE }
    if (past != null) {
      return Refused("boxes", "a monster in slot ${past.containerSlot} of $PC_STORAGE_SIZE")
    }
    val outside = save.monsters.firstOrNull { it.container !in HOMES }
    if (outside != null) {
      return Refused("storage", "a monster kept in ${outside.container}, which is not a home")
    }
    val slots = save.monsters.map { it.container to it.containerSlot }
    if (slots.size != slots.toSet().size) {
      return Refused("storage", "two monsters in one slot")
    }
    return null
  }

  // ---- one monster ---------------------------------------------------------------------------

  private fun checkMonster(
      monster: OfflineMonster,
      context: ImportContext,
      seenPids: Set<Int>,
      verdicts: MutableList<ImportVerdict>,
  ): OfflineMonster? {
    val name = "#${monster.dexId} ${monster.nickname}"

    val def = species.get(monster.dexId)
    if (def == null) {
      verdicts += Dropped(name, "species ${monster.dexId} is not one this server has")
      return null
    }
    if (!cartridge.canProduce(monster.dexId) && monster.pid !in context.exportedPids) {
      verdicts += Dropped(name, "${def.name} is not a species this game can produce")
      return null
    }
    if (monster.pid in seenPids) {
      verdicts += Dropped(name, "a second copy of the same monster")
      return null
    }
    if (monster.pid in context.pidsElsewhere) {
      verdicts += Dropped(name, "this monster lives on another character here")
      return null
    }
    if (monster.pid in context.daycarePids) {
      verdicts += Dropped(name, "this monster is boarding at the day care here, which keeps it")
      return null
    }
    if (monster.form != 0) {
      // No form table exists on this server yet, so there is nothing to measure a form against and
      // an invented rule would drop an honest Giratina. Carried as it stands and written down.
      verdicts += Allowed("$name form", "no form table to check form ${monster.form} against")
    }

    val level = clamp(monster.level, 1, ExpCurves.MAX_LEVEL, "$name level", verdicts)
    val xp = ExpCurves.totalXpFor(def.growthRate, level)
    if (xp != monster.xp) {
      verdicts += Clamped("$name experience", "${monster.xp}", "$xp")
    }

    val ivs = stats(monster.ivs, MAX_IV, IV_TOTAL_MAX, "$name IVs", verdicts)
    val evs = stats(monster.evs, EV_MAX, EV_TOTAL_MAX, "$name EVs", verdicts)

    val nature = PokemonNature.entries[(monster.pid.toLong() and 0xFFFFFFFFL).mod(NATURES)].ordinal
    if (nature != monster.natureByte) {
      verdicts += Clamped("$name nature", "${monster.natureByte}", "$nature")
    }

    val shiny = isShiny(monster.otId, monster.pid)
    if (shiny != monster.isShiny) {
      verdicts += Clamped("$name shiny", "${monster.isShiny}", "$shiny")
    }

    val ability = abilityOf(def, monster.pid)
    if (monster.hasHiddenAbility) {
      verdicts += Clamped("$name ability", "a hidden ability", ability.name)
    } else if (ability.ordinal != monster.abilityId) {
      verdicts += Clamped("$name ability", "${monster.abilityId}", ability.name)
    }

    val heldItem =
        if (monster.heldItemId != 0 && items.get(monster.heldItemId) == null) {
          verdicts +=
              Dropped("$name held item", "item ${monster.heldItemId} is not one this server has")
          0
        } else {
          monster.heldItemId
        }

    val friendship = clamp(monster.friendship, 0, MAX_FRIENDSHIP, "$name friendship", verdicts)
    // The conditions and sheen are single bytes on the wire and the game's own ceiling is 255, so
    // there is nothing to bring into range. The ribbon mask is sixty-four bits of which twenty are
    // ribbons, and a bit outside them is not a ribbon this game has ever awarded.
    val ribbons = monster.superContestRibbons and ALL_SUPER_CONTEST_RIBBONS
    if (ribbons != monster.superContestRibbons) {
      verdicts +=
          Clamped(
              "$name contest ribbons",
              "0x%x".format(monster.superContestRibbons),
              "0x%x".format(ribbons))
    }
    val eggCycles =
        if (monster.isEgg) clamp(monster.eggCyclesLeft, 0, def.eggCycles, "$name egg", verdicts)
        else monster.eggCyclesLeft

    return monster.copy(
        level = level,
        xp = xp,
        ivs = ivs,
        evs = evs,
        natureByte = nature,
        isShiny = shiny,
        abilityId = ability.ordinal,
        hasHiddenAbility = false,
        heldItemId = heldItem,
        friendship = friendship,
        superContestRibbons = ribbons,
        eggCyclesLeft = eggCycles,
        moves = movesOf(monster, def, level, name, verdicts),
        nickname = clampName(monster.nickname, MON_NAME_LEN, def.name, "$name nickname", verdicts),
        otName = clampName(monster.otName, TRAINER_NAME_LEN, DEFAULT_OT, "$name OT name", verdicts),
    )
  }

  /**
   * The moves the monster may keep. A move is legal where a table says the species can know it: its
   * level up list at or below its level, a machine it is compatible with, an egg move or a tutor's.
   * The lists of everything it evolved FROM count too: a Raichu has no way at all to Agility and
   * every Raichu that wanted it learned it as a Pikachu, so a check that read only the species' own
   * lists would take an honest monster's move away.
   *
   * Where no table exists for the species the move is allowed and written down: "this species
   * cannot learn that" and "nothing here knows what this species can learn" are different answers
   * and only the first is grounds for taking a move away.
   */
  private fun movesOf(
      monster: OfflineMonster,
      def: SpeciesDef,
      level: Int,
      name: String,
      verdicts: MutableList<ImportVerdict>,
  ): List<OfflineMove> {
    val chain = withPreEvolutions(monster.dexId)
    val levelUp =
        chain.flatMap { id -> learnsets.get(id).filter { it.level <= level }.map { it.moveId } }
    val taught = chain.mapNotNull { moveSources.get(it) }
    val hasTable = levelUp.isNotEmpty() || taught.isNotEmpty()

    val kept = mutableListOf<OfflineMove>()
    for (slot in monster.moves.take(MAX_MOVE_SLOTS)) {
      val move = moves.get(slot.moveId)
      if (move == null) {
        verdicts += Dropped("$name move ${slot.moveId}", "not a move this server has")
        continue
      }
      val legal = slot.moveId in levelUp || taught.any { it.teaches(slot.moveId) }
      if (!legal) {
        if (hasTable) {
          verdicts += Dropped("$name ${move.name}", "${def.name} cannot learn it")
          continue
        }
        verdicts +=
            Allowed("$name ${move.name}", "no move table for ${def.name} to check it against")
      }
      val ppUps = clamp(slot.ppUps, 0, MAX_PP_UPS, "$name ${move.name} PP Ups", verdicts)
      val maxPp = move.pp + move.pp * PP_UP_PERCENT * ppUps / 100
      kept +=
          slot.copy(pp = clamp(slot.pp, 0, maxPp, "$name ${move.name} PP", verdicts), ppUps = ppUps)
    }

    if (kept.isEmpty()) {
      // The cartridge has no monster with an empty moveset, so one is given its first move back
      // rather than landing as something the battle engine cannot use.
      val first = learnsets.get(monster.dexId).firstOrNull()?.moveId
      if (first != null) {
        val pp = moves.get(first)?.pp ?: 0
        verdicts += Clamped("$name moves", "none left", moves.get(first)?.name ?: "$first")
        return listOf(OfflineMove(first, pp, 0))
      }
    }
    return kept
  }

  /** The species and everything that evolves into it, walked all the way back. */
  private fun withPreEvolutions(dexId: Int): List<Int> {
    val chain = mutableListOf(dexId)
    var frontier = listOf(dexId)
    repeat(EvolutionRegistry.MAX_EVOLUTION_STEPS) {
      frontier = frontier.flatMap { evolutions.preEvolutionsOf(it) }.filter { it !in chain }
      chain += frontier
    }
    return chain
  }

  // ---- the rest of the character ---------------------------------------------------------------

  /**
   * A brand new online character takes the save's trainer id; one that already exists keeps its
   * own, and the save's monsters keep theirs as data the way a traded monster does.
   *
   * The second branch is a belt now rather than a rule: [refuseForeign] turns away a save whose
   * trainer id is not the one this character adopted, so by the time this runs the two agree and
   * either answer is the same number. It stays because the id the character keeps should be stated
   * here, where it is written, rather than inferred from a row three hundred lines up.
   */
  private fun trainerId(
      save: OfflineSave,
      context: ImportContext,
      verdicts: MutableList<ImportVerdict>,
  ): Int =
      if (context.firstImport) {
        verdicts += Allowed("trainer id", "the save's own id becomes this character's")
        save.trainerId
      } else {
        verdicts += Allowed("trainer id", "this character keeps the id it already had")
        context.serverTrainerId
      }

  /**
   * Money does not cross. The character keeps the wallet it earned here and the file keeps the one
   * it earned there, and the two are never the same wallet.
   *
   * WHY THIS IS A WALL AND NOT A CAP (owner's call, 2026-09-06; it was a cap until that day). Money
   * is the one thing an import brings that no mark can follow. A Pokemon out of a save file is
   * fenced from the market until somebody replays the play behind it; a coin out of the same file
   * is a coin, and it buys a monster somebody else earned. Every version of bounding it was a
   * number somebody had to defend -- a wallet a week, then a wallet a week per account -- and each
   * one still let an edited file spend on other people's games, just more slowly. Separating the
   * two wallets does not bound the exposure, it removes it: what a player types into their own save
   * buys what their own save sells, and nothing else.
   *
   * The number is still read and still written down ([ImportRecord]), because what a save claimed
   * is worth knowing even when nothing acts on it.
   */
  private fun money(money: Int, verdicts: MutableList<ImportVerdict>): Int {
    if (money > 0) {
      verdicts +=
          Dropped(
              "money",
              "$money stays in the offline game; a wallet is earned in the world it is spent in")
    }
    return 0
  }

  /**
   * The bag, with anything the item table does not have dropped by name. A key item or an HM is
   * one-per-save equipment, so a stack of them is brought back to one, and the whole of
   * [DOES_NOT_CROSS] is left behind whatever the file says about it.
   */
  private fun bag(bag: List<OfflineItem>, verdicts: MutableList<ImportVerdict>): List<OfflineItem> {
    val kept = mutableListOf<OfflineItem>()
    for (line in bag) {
      val item = items.get(line.itemId)
      if (item == null) {
        verdicts += Dropped("item ${line.itemId}", "not an item this server has")
        continue
      }
      if (line.itemId - ITEM_ID_BASE in cartridge.eventItems) {
        verdicts += Dropped(item.name, "nothing in this game hands one out")
        continue
      }
      val fenced = DOES_NOT_CROSS.firstOrNull { line.itemId in it.first }
      if (fenced != null) {
        verdicts += Dropped(item.name, fenced.second)
        continue
      }
      val cap = if (line.itemId in ONE_EACH_IDS) 1 else BAG_MAX_QUANTITY
      kept += line.copy(quantity = clamp(line.quantity, 0, cap, item.name, verdicts))
    }
    return kept.filter { it.quantity > 0 }
  }

  /**
   * The badge bitfield, kept to the eight bits a region has.
   *
   * A bitfield rather than a count because the count cannot say WHICH, and the import writes one
   * story flag per badge: a save holding the Fen badge and not the Coal badge would otherwise land
   * as "two badges" and the trainer card would draw the wrong two. Bits above the eighth belong to
   * no badge, so they are dropped and said out loud.
   */
  private fun badges(badges: Int, verdicts: MutableList<ImportVerdict>): Int {
    val mask = (1 shl BADGE_COUNT) - 1
    val kept = badges and mask
    if (badges != kept) {
      verdicts +=
          Clamped("badges", "0x%x".format(badges), "0x%x, the $BADGE_COUNT there are".format(kept))
    }
    return kept
  }

  /** Caught implies seen, and a bit for a species that does not exist is not a species. */
  private fun dexCaught(save: OfflineSave, verdicts: MutableList<ImportVerdict>): Set<Int> {
    val caught = save.dexCaught.filter { known(it) }.toSet()
    val unknown = save.dexCaught.size - caught.size
    if (unknown > 0)
        verdicts += Clamped("Pokedex", "${save.dexCaught.size} caught", "${caught.size}")
    val unseen = caught - save.dexSeen
    if (unseen.isNotEmpty()) {
      verdicts += Clamped("Pokedex", "${unseen.size} caught but unseen", "seen")
    }
    return caught
  }

  /**
   * Where the save left the player, if this server can draw it and they can stand there; the last
   * place they healed otherwise, which is where a blackout would have put them anyway.
   *
   * A ported map is refused as well, and it is the only one of the three that is not simply a
   * broken address. The offline game is this cartridge's own region and nothing else, so a save
   * cannot honestly have been written on a header out of another one -- but a ported map IS a
   * header of this game's, 594 and up ([MapDef.ported]), so it is drawable and standable and would
   * otherwise be taken. Landing there is a walk into a region the offline player never travelled
   * to, out of a save that says they did.
   */
  private fun position(
      position: OfflinePosition,
      context: ImportContext,
      verdicts: MutableList<ImportVerdict>,
  ): OfflinePosition {
    val map = maps.getMap(position.regionId, position.bankId, position.mapId)
    if (map != null && !map.ported && canStandAt(map, position.x, position.y)) return position
    val why =
        when {
          map == null -> "a map this server cannot draw"
          map.ported -> "a map out of another cartridge, which no offline save was written on"
          else -> "a tile nobody can stand on"
        }
    verdicts += Clamped("position", why, "the last place this character healed")
    return context.lastHealLocation
  }

  private fun canStandAt(map: MapDef, x: Int, y: Int): Boolean {
    if (x !in 0 until map.width || y !in 0 until map.height) return false
    val tile = map.tileAt(x, y) ?: return true
    if (tile.blocksMovement()) return false
    return tile.behavior != TileBehavior.WATERFALL && tile.behavior != TileBehavior.SURFABLE_WATER
  }

  /** The play time is a signal about a save, never a gate: the offline clock is the player's. */
  private fun playTime(seconds: Int): ImportVerdict =
      Allowed("play time", "$seconds seconds, recorded and not gated on")

  /** The script VM's keys, which cross as they stand because nothing here is gated on one. */
  private fun story(save: OfflineSave): ImportVerdict =
      Allowed(
          "story",
          "${save.storyFlags.size} flags and ${save.storyVars.size} variables cross as the" +
              " script left them")

  /**
   * The engine blocks that cross: everything but [blocksKeptHere], whose server copies stand, and
   * nothing wider or more numerous than the script report's own ceilings.
   *
   * The width and the count matter here more than they do on the report, because this is the door a
   * player's own file comes through. [OfflineSaveWire] bounds a block at what its length prefix can
   * say -- 65,535 bytes -- and the report at sixty-four of them, and an import writes what it takes
   * as the whole of a character's blocks. Without a ceiling, an edited file could put megabytes on
   * a character, and the seat built out of them on the next join would be too wide to frame: the
   * join would then die at the seat, every time, with nothing the player could do about it. So the
   * same [MAX_SAVE_BLOCK_BYTES] and [MAX_SAVE_BLOCK_IDS] the reporter is held to apply, and the
   * count is measured against the blocks kept here as well, since the import writes its own around
   * those.
   */
  private fun blocks(
      blocks: Map<Int, ByteArray>,
      context: ImportContext,
      verdicts: MutableList<ImportVerdict>,
  ): Map<Int, ByteArray> {
    val stays = blocksKeptHere(context.firstImport)
    val crossing = blocks.filterKeys { it !in stays }
    for (id in blocks.keys - crossing.keys) {
      verdicts +=
          Dropped(
              "save block $id",
              BLOCKS_THAT_DO_NOT_CROSS[id] ?: "this character keeps the trainer id it already had")
    }
    val sized =
        crossing.filterValues { it.isNotEmpty() && it.size <= MAX_SAVE_BLOCK_BYTES }.toSortedMap()
    for ((id, data) in crossing) {
      if (id in sized) continue
      verdicts +=
          Dropped(
              "save block $id",
              if (data.isEmpty()) "the file carries no bytes for it"
              else
                  "${data.size} bytes, and no block this game writes is past" +
                      " $MAX_SAVE_BLOCK_BYTES")
    }
    val room = MAX_SAVE_BLOCK_IDS - stays.size
    if (sized.size <= room) return sized
    val kept = sized.entries.take(room).associate { it.key to it.value }
    verdicts += Clamped("save blocks", "${sized.size} the file carries", "$room")
    return kept
  }

  // ---- the small measurements ------------------------------------------------------------------

  private fun known(dexId: Int) = species.get(dexId) != null

  /**
   * The cartridge's own shininess: the two halves of the trainer id and the two halves of the
   * personality value, exclusive-ored together, under eight (`Pokemon_InlineIsPersonalityShiny`,
   * `pokemon.c`).
   */
  private fun isShiny(otId: Int, pid: Int): Boolean {
    val fold = (otId ushr 16) xor (otId and 0xFFFF) xor (pid ushr 16) xor (pid and 0xFFFF)
    return fold < SHINY_THRESHOLD
  }

  /**
   * Which of the species' two abilities the personality value picks. The cartridge takes the second
   * on an odd personality and the first otherwise, and a species with only one ability always has
   * that one (`BoxPokemon_SetDefaultData`, `pokemon.c`).
   */
  private fun abilityOf(def: SpeciesDef, pid: Int): Ability =
      if (def.ability2 != Ability.NONE && (pid and 1) == 1) def.ability2 else def.ability1

  /**
   * Six stats brought into the cartridge's own range: each into 0..[each], and then the six
   * together down to [total] by taking from whichever is largest, a point at a time, so a save that
   * spread its points evenly keeps the shape it had.
   */
  private fun stats(
      values: Map<PokemonStat, Int>,
      each: Int,
      total: Int,
      what: String,
      verdicts: MutableList<ImportVerdict>,
  ): Map<PokemonStat, Int> {
    val raw = PokemonStat.entries.associateWith { values[it] ?: 0 }
    var clamped = raw.mapValues { it.value.coerceIn(0, each) }
    if (clamped != raw) verdicts += Clamped(what, render(raw), render(clamped))

    if (clamped.values.sum() > total) {
      val before = clamped.values.sum()
      while (clamped.values.sum() > total) {
        val biggest = clamped.maxBy { it.value }
        if (biggest.value == 0) break
        clamped = clamped + (biggest.key to biggest.value - 1)
      }
      verdicts += Clamped("$what total", "$before", "${clamped.values.sum()}")
    }
    return clamped
  }

  private fun render(stats: Map<PokemonStat, Int>): String =
      PokemonStat.entries.joinToString("/") { "${stats[it] ?: 0}" }

  private fun clamp(
      value: Int,
      low: Int,
      high: Int,
      what: String,
      verdicts: MutableList<ImportVerdict>,
  ): Int {
    val clamped = value.coerceIn(low, high)
    if (clamped != value) verdicts += Clamped(what, "$value", "$clamped")
    return clamped
  }

  /**
   * A name the game can draw, no longer than the cartridge's own field. Everything outside the
   * drawable set is taken out rather than the name being refused, and a name with nothing left of
   * it falls back to what the game would have called it.
   */
  private fun clampName(
      name: String,
      cap: Int,
      fallback: String,
      what: String,
      verdicts: MutableList<ImportVerdict>,
  ): String {
    val drawable = name.filter { it in DRAWABLE }.trim().take(cap)
    val clamped = drawable.ifEmpty { fallback.take(cap) }
    if (clamped != name) verdicts += Clamped(what, name, clamped)
    return clamped
  }

  companion object {
    /**
     * What [refuseForeign] names itself, so the caller can tell an identity refusal from a
     * structural one and write it down under the right heading.
     */
    const val WHOSE_GAME = "whose game this is"

    /** The containers a save can put a monster in. Everything else is a server-side holding pen. */
    private val HOMES = setOf(PokemonContainer.PARTY, PokemonContainer.PC)

    /** The cartridge's name fields (`MON_NAME_LEN`, `TRAINER_NAME_LEN`, `string.h`). */
    const val MON_NAME_LEN = 10
    const val TRAINER_NAME_LEN = 7

    private const val DEFAULT_OT = "Trainer"

    private val DRAWABLE = (('A'..'Z') + ('a'..'z') + ('0'..'9') + " '.-!?♂♀".toList()).toSet()

    private val NATURES = PokemonNature.entries.size

    /** `Pokemon_InlineIsPersonalityShiny` compares the fold against 8. */
    private const val SHINY_THRESHOLD = 8

    /** Six IVs of at most 31 (`IVs`, five bits each). */
    private const val IV_TOTAL_MAX = MAX_IV * 6

    /**
     * The cartridge lets one stat hold 255 EVs and the six hold 510 together. The record's own
     * [de.fiereu.platrevamp.common.enums.EVs] refuses more than 252 in one stat -- the number past
     * which they buy nothing -- so that is where a stat is brought to, and it is a clamp rather
     * than a refusal because the three points are worth nothing to anybody.
     */
    private const val EV_MAX = 252
    private const val EV_TOTAL_MAX = 510

    /** `MoveTable_CalcMaxPP`: three PP Ups, each worth a fifth of the move's own PP. */
    private const val MAX_PP_UPS = 3
    private const val PP_UP_PERCENT = 20

    /** `BAG_MAX_QUANTITY_ITEM`, `bag.c`. */
    private const val BAG_MAX_QUANTITY = 999

    private const val BADGE_COUNT = 8

    /**
     * The HMs and the key items pocket, which the wire numbers as one unbroken run: HM01 at 5420
     * through Secret Key at 5467, read off the engine's own item table (an item's wire id is 5000
     * plus its line in `generated/items.txt`, the same block [KEY_ITEM_IDS] is cut from). One of
     * each is all the game will ever give.
     */
    private val ONE_EACH_IDS = 5420..KEY_ITEM_IDS.last

    /**
     * What a save cannot bring with it, whatever the file says, and why each band is here.
     *
     * These are all cheap to earn again online, and every one of them is what actually launders an
     * edited file. Nothing here is worth carrying and each is a way to turn an edit into something
     * the mark cannot follow: a Rare Candy out of an edited bag spent on an online-caught monster
     * makes a level 100 that carries no mark at all, and the same is true of a TM, an X Attack or a
     * stack of Ultra Balls. The monster the file brought is fenced; what the file could be used to
     * MAKE has to stay in the file's own game.
     *
     * The bands are wire ids, which are [ITEM_ID_BASE] plus an item's index in the engine's own
     * `generated/items.txt` (its line less one) -- the same join [ONE_EACH_IDS] and
     * [de.fiereu.platrevamp.server.game.services.KEY_ITEM_IDS] are cut from. Every boundary below
     * was read off that file: Master Ball line 2 and Cherish Ball 17; Potion 18 through Old Gateau
     * 55, which is the medicines and the vitamins together; Guard Spec. 56 through White Flute 70;
     * Super Repel 77 through Repel 80; Grass Mail 138 through Brick Mail 149; Cheri Berry 150
     * through Rowap Berry 213; TM01 329 through TM92 420, with HM01 at 421 -- HMs are equipment and
     * cross. [de.fiereu.platrevamp.server.game.offline.OfflineImportLegalityTest] pins each
     * endpoint by the name the item table gives it, so a table that shifts under this fails loudly
     * rather than quietly fencing the wrong pocket.
     *
     * What still crosses and could: the sellable goods -- nuggets, pearls, shards, star pieces,
     * Shoal salt and shells, mushrooms, mulch. They are money once a shop buys them, so a bagful of
     * them is a way past the money cap, and the band is one more line here the day that matters.
     */
    private val DOES_NOT_CROSS: List<Pair<IntRange, String>> =
        listOf(
            5001..5016 to "balls are caught with, and a catch is the server's roll to make",
            5017..5054 to
                "medicine and vitamins are consumables, and consumables are re-earned here",
            5055..5069 to "battle items are consumables, and consumables are re-earned here",
            5076..5079 to "repels are consumables, and consumables are re-earned here",
            5137..5148 to "mail is written and carried here, not brought in",
            5149..5212 to "berries are grown, and a berry from a file is a berry nobody grew",
            5328..5419 to "a TM teaches a move, and a move is taught on this side of the door",
            // A fossil is a Pokemon with a waiting room. Revived here it would be minted online,
            // unmarked and sellable, out of an item from a file -- the same road the static sites
            // took, and closed the same way. Everything else with a price still crosses and is
            // marked instead ([OfflineItemRepository]), because an item a player earned is theirs
            // to keep and use; what it may not do is turn into money on this side.
            5099..5105 to "a fossil is revived into a Pokemon, and that happens on this side",
            5572..5573 to "a fossil is revived into a Pokemon, and that happens on this side",
        )

    /**
     * The engine save blocks that do not cross, and why. Ids are the engine's own save table
     * (`save_table.h`) except where the mod had to invent one for a field the table has no entry
     * for, which is where OPTIONS' 0xC0 comes from.
     *
     * The day care block carries whole monsters -- two boarders and an egg -- and nothing above
     * reads them: a block crosses as bytes. Taken as it stood, a save could walk two unchecked,
     * unmarked monsters through the one door built to check and mark them, and the client would
     * show them boarding beside the ones this server actually holds. The server's day care is the
     * only one there is; a boarder left in the file stays with the file.
     *
     * The Underground and the frontier are the two the download page promises stay behind, and for
     * the reason it gives: Battle Points buy things and Underground goods are traded, so an edited
     * file's are worth something to somebody, and both are earned again here in an afternoon. Each
     * is one struct, so the frontier's streaks and the secret base go with the points and the
     * goods; the page says so.
     */
    private val BLOCKS_THAT_DO_NOT_CROSS =
        mapOf(
            8 to
                "the day care is kept here; a boarder in the file stays with the file, so" +
                    " withdraw it before bringing the save online",
            12 to "the Underground's goods, spheres and traps are earned below ground here",
            16 to "Poffins are a consumable, and consumables are re-made online",
            23 to "Battle Points and the frontier's records are earned at the frontier here",
            0xC0 to "the settings screen is this machine's, not the character's",
        )

    /**
     * The trainer id and secret id, under the id the mod gave them (`platrevamp_save_blocks.c`).
     */
    const val TRAINER_ID_BLOCK = 0xC1

    /**
     * The blocks whose server copies stand through an import: the ones that never cross, and on any
     * import but the first the trainer id -- the verdict says the character keeps the id it already
     * had, and that was only a record until this block stopped crossing with the file. The import
     * writes the file's blocks around these and takes every other old one away.
     */
    fun blocksKeptHere(firstImport: Boolean): Set<Int> =
        if (firstImport) BLOCKS_THAT_DO_NOT_CROSS.keys
        else BLOCKS_THAT_DO_NOT_CROSS.keys + TRAINER_ID_BLOCK
  }
}
