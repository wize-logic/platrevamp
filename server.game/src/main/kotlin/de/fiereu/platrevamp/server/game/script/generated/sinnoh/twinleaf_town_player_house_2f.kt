package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.TwinleafTownPlayerHouse2f
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object TwinleafTownPlayerHouse2F_Wii : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_ItsAWii)
}

/** The bedroom PC, which is a page about the basics rather than a storage system. */
internal object TwinleafTownPlayerHouse2F_PC : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_PCPokemonBasics)
}

/**
 * The television programme the game opens on, which finishes the moment the player stands up. Its
 * fanfare and its music are the client's; the var it moves is what stops it playing twice.
 */
internal object TwinleafTownPlayerHouse2F_OnFrame_ConcludeSpecialProgram : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setVar(SinnohVars.VAR_PLAYER_HOUSE_SPECIAL_PROGRAM_STATE, 1)
    ctx.sign(TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_ConcludesSpecialProgram)
    ctx.sign(TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_SeeYouNextWeek)
  }
}

internal object TwinleafTownPlayerHouse2F_ScrollingSignpost : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_XButtonOpensMenu)
}

/**
 * The whole body is `SetInitialVolumeForSequence`, turning the television down while its programme
 * is still running. Sound is the client's, so there is nothing here to set.
 */
internal object TwinleafTownPlayerHouse2F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object TwinleafTownPlayerHouse2F_TV : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_MomBoughtTVAsGift)
}

/** The player stepped off the bed on its north side: the rival comes in from there. */
internal object TwinleafTownPlayerHouse2F_CoordEvent_RivalNorth : Script {
  override suspend fun run(ctx: ScriptContext) = rivalVisit(ctx, Approach.NORTH)
}

/** The player stepped off the bed on its west side: the rival comes in from there. */
internal object TwinleafTownPlayerHouse2F_CoordEvent_RivalWest : Script {
  override suspend fun run(ctx: ScriptContext) = rivalVisit(ctx, Approach.WEST)
}

/** The player stepped off the bed on its east side: the rival comes in from there. */
internal object TwinleafTownPlayerHouse2F_CoordEvent_RivalEast : Script {
  override suspend fun run(ctx: ScriptContext) = rivalVisit(ctx, Approach.EAST)
}

/** The player stepped off the bed on its south side: the rival comes in from there. */
internal object TwinleafTownPlayerHouse2F_CoordEvent_RivalSouth : Script {
  override suspend fun run(ctx: ScriptContext) = rivalVisit(ctx, Approach.SOUTH)
}

/** Script ids on `MAP_HEADER_TWINLEAF_TOWN_PLAYER_HOUSE_2F`, keyed `region:bank:map:id`. */
internal val TwinleafTownPlayerHouse2fScripts: Map<String, Script> =
    mapOf(
        "3:1:159:1" to TwinleafTownPlayerHouse2F_Wii,
        "3:1:159:2" to TwinleafTownPlayerHouse2F_PC,
        "3:1:159:3" to TwinleafTownPlayerHouse2F_OnFrame_ConcludeSpecialProgram,
        "3:1:159:4" to TwinleafTownPlayerHouse2F_ScrollingSignpost,
        "3:1:159:5" to TwinleafTownPlayerHouse2F_OnTransition,
        "3:1:159:6" to TwinleafTownPlayerHouse2F_TV,
        "3:1:159:7" to TwinleafTownPlayerHouse2F_CoordEvent_RivalNorth,
        "3:1:159:8" to TwinleafTownPlayerHouse2F_CoordEvent_RivalWest,
        "3:1:159:9" to TwinleafTownPlayerHouse2F_CoordEvent_RivalEast,
        "3:1:159:10" to TwinleafTownPlayerHouse2F_CoordEvent_RivalSouth,
    )

/**
 * Which side of the bed the player stepped off, which is the only thing the four coordinate
 * triggers differ by: the rival walks a different path to reach them and back out again.
 */
internal enum class Approach {
  NORTH,
  WEST,
  EAST,
  SOUTH,
}

/**
 * The rival lets himself into the player's bedroom, says his piece and leaves — the first story
 * event in the game and the one that sets `VAR_PLAYER_HOUSE_RIVAL_STATE`, which is what retires all
 * four coordinate triggers afterwards.
 *
 * Two things the decomp does have no primitive here and are left out rather than faked: the
 * exclamation-mark emote over his head, and the music the scene swaps in and out
 * (`Common_SetRivalBGM`, `Common_FadeToDefaultMusic2`, `PlaySE`) — presentation the client owns.
 * The lines themselves buffer the player's and the rival's names (`BufferPlayerName` /
 * `BufferRivalName`), which nothing on this wire carries yet, so they render with their name
 * variable unfilled.
 */
internal suspend fun rivalVisit(ctx: ScriptContext, approach: Approach) {
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_TWINLEAF_TOWN_PLAYER_HOUSE_2F_RIVAL)
  ctx.showNpc(RIVAL)
  ctx.moveNpc(RIVAL, MovementStep.FAST_LEFT, MovementStep.FAST_LEFT, MovementStep.DELAY_8)
  ctx.sayNpc(RIVAL, TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_ThereYouAre)

  approachPlayer(ctx, approach)
  ctx.sayNpc(
      RIVAL, TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_ProfRowanWouldGivePokemon)

  // The exclamation mark, kept as the beat it is even without the emote.
  ctx.moveNpc(RIVAL, MovementStep.DELAY_8)
  approachPC(ctx, approach)
  ctx.sayNpc(RIVAL, TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_IsThisANewPC)

  ctx.moveNpc(RIVAL, MovementStep.FACE_RIGHT)
  ctx.sayNpc(RIVAL, TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_WhereWasI)

  walkBackToPlayer(ctx, approach)
  ctx.sayNpc(
      RIVAL, TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_SeeProfRowanAndGetPokemon)

  leave(ctx, approach)
  ctx.removeNpc(RIVAL)
  ctx.setFlag(SinnohFlags.FLAG_HIDE_TWINLEAF_TOWN_PLAYER_HOUSE_2F_RIVAL)
  ctx.setVar(SinnohVars.VAR_PLAYER_HOUSE_RIVAL_STATE, 1)
}

/** He crosses the room to whichever side of the bed the player is standing on. */
private suspend fun approachPlayer(ctx: ScriptContext, approach: Approach) {
  val watch = listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_RIGHT)
  when (approach) {
    Approach.NORTH ->
        ctx.moveSelfAndNpcs(
            watch,
            RIVAL to
                listOf(
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_DOWN,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                ))
    Approach.WEST ->
        ctx.moveSelfAndNpcs(
            watch,
            RIVAL to
                listOf(
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_DOWN,
                    MovementStep.FAST_DOWN,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                ))
    // From the east the player is already facing him, so only he moves.
    Approach.EAST ->
        ctx.moveNpc(
            RIVAL,
            MovementStep.FAST_DOWN,
            MovementStep.FAST_DOWN,
            MovementStep.FAST_LEFT,
            MovementStep.FAST_LEFT,
        )
    Approach.SOUTH ->
        ctx.moveSelfAndNpcs(
            watch,
            RIVAL to
                listOf(
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_DOWN,
                    MovementStep.FAST_DOWN,
                    MovementStep.FAST_DOWN,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                ))
  }
}

/** He notices the PC and goes over to it; the player turns to watch. */
private suspend fun approachPC(ctx: ScriptContext, approach: Approach) {
  val watch = listOf(MovementStep.DELAY_8, MovementStep.FACE_LEFT)
  when (approach) {
    Approach.NORTH ->
        ctx.moveSelfAndNpcs(
            listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_LEFT),
            RIVAL to
                listOf(
                    MovementStep.FAST_DOWN,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_UP,
                ))
    Approach.WEST ->
        ctx.moveSelfAndNpcs(
            watch,
            RIVAL to
                listOf(
                    MovementStep.FAST_UP,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FACE_UP,
                ))
    Approach.EAST ->
        ctx.moveSelfAndNpcs(
            watch,
            RIVAL to
                listOf(
                    MovementStep.FAST_UP,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FACE_UP,
                ))
    Approach.SOUTH ->
        ctx.moveSelfAndNpcs(
            watch,
            RIVAL to
                listOf(
                    MovementStep.FAST_UP,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_LEFT,
                    MovementStep.FAST_UP,
                ))
  }
}

/** He comes back from the PC to finish what he was saying. */
private suspend fun walkBackToPlayer(ctx: ScriptContext, approach: Approach) {
  when (approach) {
    Approach.NORTH -> ctx.moveNpc(RIVAL, MovementStep.FAST_RIGHT, MovementStep.FAST_RIGHT)
    Approach.WEST ->
        ctx.moveNpc(RIVAL, MovementStep.FAST_RIGHT, MovementStep.FAST_DOWN, MovementStep.FACE_RIGHT)
    Approach.EAST ->
        ctx.moveNpc(
            RIVAL,
            MovementStep.FAST_RIGHT,
            MovementStep.FAST_DOWN,
            MovementStep.FAST_RIGHT,
            MovementStep.FAST_RIGHT,
        )
    Approach.SOUTH ->
        ctx.moveNpc(
            RIVAL,
            MovementStep.FAST_RIGHT,
            MovementStep.FAST_DOWN,
            MovementStep.FAST_DOWN,
            MovementStep.FAST_RIGHT,
        )
  }
}

/** And out down the stairs, with the player watching him go. */
private suspend fun leave(ctx: ScriptContext, approach: Approach) {
  val watch = listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_RIGHT)
  val path =
      when (approach) {
        Approach.NORTH ->
            listOf(
                MovementStep.FAST_DOWN,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_UP,
                MovementStep.FAST_UP,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
            )
        Approach.WEST ->
            listOf(
                MovementStep.FAST_UP,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_UP,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
            )
        Approach.EAST ->
            listOf(
                MovementStep.FAST_UP,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_UP,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
            )
        Approach.SOUTH ->
            listOf(
                MovementStep.FAST_UP,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_UP,
                MovementStep.FAST_UP,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
            )
      }
  ctx.moveSelfAndNpcs(watch, RIVAL to path)
}

/** `LOCALID_RIVAL`, which is the map's only object event and so its first. */
private const val RIVAL = 0
