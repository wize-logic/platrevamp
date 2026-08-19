package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonLeagueHallwayToHallOfFame
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * Cynthia and Rowan walk the player to the Hall of Fame. The exclamation mark, the fade and the
 * stair SE are presentation. Local ids are the events-file order: Cynthia is 0, Rowan is 1.
 */
internal object PokemonLeagueHallwayToHallOfFame_OnFrame_EnterHallOfFame : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(*List(17) { MovementStep.WALK_UP }.toTypedArray(), MovementStep.FACE_DOWN)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_HALLWAY_TO_HALL_OF_FAME_CYNTHIA)
    ctx.showNpcAt(CYNTHIA, CYNTHIA_APPROACH_X, CYNTHIA_APPROACH_Y)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
        CYNTHIA to List(8) { MovementStep.WALK_UP } + MovementStep.FACE_LEFT,
    )
    ctx.say(PokemonLeagueHallwayToHallOfFame.RoomAheadIsHallOfFame)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_HALLWAY_TO_HALL_OF_FAME_PROF_ROWAN)
    ctx.showNpcAt(ROWAN, ROWAN_APPROACH_X, ROWAN_APPROACH_Y)
    ctx.moveNpc(ROWAN, *List(8) { MovementStep.WALK_UP }.toTypedArray(), MovementStep.FACE_RIGHT)
    ctx.moveSelf(MovementStep.FACE_LEFT)
    ctx.say(PokemonLeagueHallwayToHallOfFame.YourLastBattleWasSplendid)
    ctx.moveNpc(CYNTHIA, MovementStep.FACE_LEFT)
    ctx.say(PokemonLeagueHallwayToHallOfFame.HelloProfessorRowan)
    ctx.say(PokemonLeagueHallwayToHallOfFame.GrownIntoRealChampion)
    ctx.moveNpc(CYNTHIA, MovementStep.FACE_LEFT)
    ctx.say(PokemonLeagueHallwayToHallOfFame.YouStillEnjoyEnthusiasm)
    ctx.say(
        if (ctx.isFemale) PokemonLeagueHallwayToHallOfFame.StepThisWayPleaseFemale
        else PokemonLeagueHallwayToHallOfFame.StepThisWayPleaseMale)
    ctx.say(PokemonLeagueHallwayToHallOfFame.ProfessorPleaseJoinUs)
    ctx.moveSelfAndNpcs(
        listOf(
            MovementStep.DELAY_8,
            MovementStep.FACE_UP,
            MovementStep.DELAY_8,
            MovementStep.WALK_UP,
            MovementStep.WALK_UP,
            MovementStep.WALK_UP,
            MovementStep.WALK_UP,
        ),
        CYNTHIA to
            listOf(
                MovementStep.WALK_UP,
                MovementStep.WALK_UP,
                MovementStep.WALK_LEFT,
                MovementStep.WALK_UP,
                MovementStep.WALK_UP,
                MovementStep.SET_INVISIBLE,
            ),
        ROWAN to
            listOf(
                MovementStep.DELAY_8,
                MovementStep.WALK_UP,
                MovementStep.WALK_UP,
                MovementStep.WALK_RIGHT,
                MovementStep.WALK_UP,
                MovementStep.WALK_UP,
                MovementStep.SET_INVISIBLE,
            ),
    )
    ctx.warp(
        PokemonLeagueMaps.REGION,
        PokemonLeagueMaps.BANK,
        PokemonLeagueMaps.HALL_OF_FAME,
        HOF_ENTRY_X,
        HOF_ENTRY_Y,
        Direction.UP,
    )
  }
}

/**
 * Script ids on `MAP_HEADER_POKEMON_LEAGUE_HALLWAY_TO_HALL_OF_FAME`, keyed `region:bank:map:id`.
 */
internal val PokemonLeagueHallwayToHallOfFameScripts: Map<String, Script> =
    mapOf(
        "3:0:186:1" to PokemonLeagueHallwayToHallOfFame_OnFrame_EnterHallOfFame,
        "3:0:186:2" to PokemonLeagueHallwayToHallOfFame_OnFrame_EnterHallOfFame,
    )

/**
 * `LOCALID_CYNTHIA` / `LOCALID_PROF_ROWAN`. Events-file order, which is also
 * `PlatinumNdsParser`'s `entityIdx`.
 */
private const val CYNTHIA = 0
private const val ROWAN = 1

private const val CYNTHIA_APPROACH_X = 6
private const val CYNTHIA_APPROACH_Y = 14
private const val ROWAN_APPROACH_X = 4
private const val ROWAN_APPROACH_Y = 14

/** Decomp `Warp MAP_HEADER_POKEMON_LEAGUE_HALL_OF_FAME, 8, 15, DIR_NORTH`. */
private const val HOF_ENTRY_X = 8
private const val HOF_ENTRY_Y = 15
