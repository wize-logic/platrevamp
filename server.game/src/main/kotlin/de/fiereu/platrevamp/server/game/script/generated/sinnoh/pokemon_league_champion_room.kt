package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonLeagueChampionRoom
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * The lift is engine height (`InitPersistedMapFeaturesForPlatformLift`); the fused client writes
 * that save id from the map header.
 */
internal object PokemonLeagueChampionRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Cynthia. First-time and rematch intros branch on [ScriptContext.isGameCompleted]; the rematch
 * trainer is `FLAG_ARRESTED_CHARON_STARK_MOUNTAIN`. The platform lift, the wait and the fade are
 * presentation. A loss clears the alt-music flag the decomp sets for this visit.
 */
internal object PokemonLeagueChampionRoom_OnFrame_EnterRoom : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(*List(4) { MovementStep.WALK_UP }.toTypedArray())
    ctx.say(
        if (ctx.isGameCompleted()) PokemonLeagueChampionRoom.CynthiaGameCompletedIntro
        else PokemonLeagueChampionRoom.CynthiaIntro)
    ctx.setFlag(SinnohFlags.FLAG_ALT_MUSIC_CHAMPION_ROOM)
    val trainer =
        if (ctx.isFlagSet(SinnohFlags.FLAG_ARRESTED_CHARON_STARK_MOUNTAIN)) CYNTHIA_REMATCH
        else CYNTHIA
    if (ctx.trainerBattle(trainer) != BattleResult.VICTORY) {
      ctx.clearFlag(SinnohFlags.FLAG_ALT_MUSIC_CHAMPION_ROOM)
      return
    }
    ctx.say(PokemonLeagueChampionRoom.CynthiaDefeat)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_CYNTHIA)
    ctx.say(PokemonLeagueChampionRoom.ComeWithMe)
    ctx.moveNpc(CYNTHIA_NPC, MovementStep.WALK_LEFT, MovementStep.FACE_DOWN)
    ctx.moveSelf(*List(6) { MovementStep.WALK_UP }.toTypedArray())
    ctx.moveNpc(CYNTHIA_NPC, MovementStep.FACE_UP)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_HALLWAY_TO_HALL_OF_FAME_CYNTHIA)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_HALLWAY_TO_HALL_OF_FAME_PROF_ROWAN)
    ctx.moveSelf(*List(6) { MovementStep.WALK_UP }.toTypedArray())
    ctx.warp(
        PokemonLeagueMaps.REGION,
        PokemonLeagueMaps.BANK,
        PokemonLeagueMaps.HALLWAY,
        HALLWAY_ENTRY_X,
        HALLWAY_ENTRY_Y,
        Direction.UP,
    )
  }
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_CHAMPION_ROOM`, keyed `region:bank:map:id`. */
internal val PokemonLeagueChampionRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:185:1" to PokemonLeagueChampionRoom_OnTransition,
        "3:0:185:2" to PokemonLeagueChampionRoom_OnFrame_EnterRoom,
    )

/** `LOCALID_CYNTHIA`. */
private const val CYNTHIA_NPC = 0

/** `TRAINER_CHAMPION_CYNTHIA` / `_REMATCH`. */
private const val CYNTHIA = 267
private const val CYNTHIA_REMATCH = 870

/** Decomp `Warp MAP_HEADER_POKEMON_LEAGUE_HALLWAY_TO_HALL_OF_FAME, 5, 23, DIR_NORTH`. */
private const val HALLWAY_ENTRY_X = 5
private const val HALLWAY_ENTRY_Y = 23
