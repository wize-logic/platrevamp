package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonLeagueNorthPokecenter1f
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * The door to the five rooms. The decomp plays a badge jingle and never reads the badges, and it
 * never asks `CheckHasTwoAliveMons` — those five fights are singles. The fanfare is presentation.
 * Talking to the guard still moves him; Victory Road is what kept an unfinished player out.
 */
internal object PokemonLeagueNorthPokecenter1F_DoorGuard : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_POKEMON_LEAGUE_DOOR_GUARD_MOVED_AWAY)) {
      ctx.say(PokemonLeagueNorthPokecenter1f.PokemonLeagueNorthPokecenter1F_Text_YouWillFaceTheEliteFour)
      return
    }
    ctx.say(PokemonLeagueNorthPokecenter1f.PokemonLeagueNorthPokecenter1F_Text_ExamineGymBadges)
    when (ctx.facingDirection) {
      Direction.UP ->
          ctx.moveNpc(DOOR_GUARD, MovementStep.WALK_RIGHT, MovementStep.FACE_DOWN)
      Direction.LEFT ->
          ctx.moveNpc(DOOR_GUARD, MovementStep.WALK_LEFT, MovementStep.FACE_RIGHT)
      Direction.RIGHT ->
          ctx.moveNpc(DOOR_GUARD, MovementStep.WALK_RIGHT, MovementStep.FACE_LEFT)
      else -> return
    }
    ctx.setFlag(SinnohFlags.FLAG_POKEMON_LEAGUE_DOOR_GUARD_MOVED_AWAY)
    ctx.say(PokemonLeagueNorthPokecenter1f.PokemonLeagueNorthPokecenter1F_Text_CollectedAllGymBadges)
  }
}

/**
 * Not ported yet. Decomp `PokemonLeagueNorthPokecenter1F_VendorCommon`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object PokemonLeagueNorthPokecenter1F_VendorCommon : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PokemonLeagueNorthPokecenter1F_VendorCommon")
}

/**
 * Not ported yet. Decomp `PokemonLeagueNorthPokecenter1F_VendorSpecial`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_POKEMON_LEAGUE
 * End
 * ```
 */
internal object PokemonLeagueNorthPokecenter1F_VendorSpecial : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PokemonLeagueNorthPokecenter1F_VendorSpecial")
}

/**
 * Not ported yet. Decomp `PokemonLeagueNorthPokecenter1F_CoordEvent_Rival`:
 * ```
 * LockAll
 * ClearFlag FLAG_HIDE_POKEMON_LEAGUE_NORTH_POKECENTER_1F_RIVAL
 * AddObject LOCALID_LEAGUE_NORTH_RIVAL
 * Common_SetRivalBGM
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * GoToIfEq VAR_0x8004, 10, PokemonLeagueNorthPokecenter1F_RivalEnterWest
 * GoToIfEq VAR_0x8004, 11, PokemonLeagueNorthPokecenter1F_RivalEnterNorth
 * GoToIfEq VAR_0x8004, 12, PokemonLeagueNorthPokecenter1F_RivalEnterEast
 * End
 * ```
 */
internal object PokemonLeagueNorthPokecenter1F_CoordEvent_Rival : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PokemonLeagueNorthPokecenter1F_CoordEvent_Rival")
}

/**
 * Entering the League Pokecenter resets the five rooms. That is how the League re-runs: the
 * defeated flags and the exit doors come back, the entrance doors hide, and the next walk through
 * is a fresh challenge.
 */
internal object PokemonLeagueNorthPokecenter1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_POKEMON_LEAGUE)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_AARON_ROOM_ENTRANCE_DOOR)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_BERTHA_ROOM_ENTRANCE_DOOR)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_FLINT_ROOM_ENTRANCE_DOOR)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_LUCIAN_ROOM_ENTRANCE_DOOR)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_AARON_ROOM_EXIT_DOOR)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_BERTHA_ROOM_EXIT_DOOR)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_FLINT_ROOM_EXIT_DOOR)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_LUCIAN_ROOM_EXIT_DOOR)
    ctx.clearFlag(SinnohFlags.FLAG_DEFEATED_AARON)
    ctx.clearFlag(SinnohFlags.FLAG_DEFEATED_BERTHA)
    ctx.clearFlag(SinnohFlags.FLAG_DEFEATED_FLINT)
    ctx.clearFlag(SinnohFlags.FLAG_DEFEATED_LUCIAN)
    if (ctx.isFlagSet(SinnohFlags.FLAG_POKEMON_LEAGUE_DOOR_GUARD_MOVED_AWAY)) {
      ctx.repositionNpc(DOOR_GUARD, DOOR_GUARD_AWAY_X, DOOR_GUARD_AWAY_Y)
    }
  }
}

internal object PokemonLeagueNorthPokecenter1F_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PokemonLeagueNorthPokecenter1f.PokemonLeagueNorthPokecenter1F_Text_ImNeverGivingUp)
}

internal object PokemonLeagueNorthPokecenter1F_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          PokemonLeagueNorthPokecenter1f
              .PokemonLeagueNorthPokecenter1F_Text_ExperienceItForYourself)
}

/**
 * Not ported yet. Decomp `PokemonLeagueNorthPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_LEAGUE_NORTH_NURSE
 * End
 * ```
 */
internal object PokemonLeagueNorthPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonLeagueNorthPokecenter1F_Nurse")
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_NORTH_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val PokemonLeagueNorthPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:175:1" to PokemonLeagueNorthPokecenter1F_DoorGuard,
        "3:0:175:2" to PokemonLeagueNorthPokecenter1F_VendorCommon,
        "3:0:175:3" to PokemonLeagueNorthPokecenter1F_VendorSpecial,
        "3:0:175:4" to PokemonLeagueNorthPokecenter1F_CoordEvent_Rival,
        "3:0:175:5" to PokemonLeagueNorthPokecenter1F_OnTransition,
        "3:0:175:6" to PokemonLeagueNorthPokecenter1F_AceTrainerF,
        "3:0:175:7" to PokemonLeagueNorthPokecenter1F_Guitarist,
        "3:0:175:8" to PokemonLeagueNorthPokecenter1F_Nurse,
    )

/** `LOCALID_LEAGUE_NORTH_DOOR_GUARD`. */
private const val DOOR_GUARD = 0

private const val DOOR_GUARD_AWAY_X = 12
private const val DOOR_GUARD_AWAY_Y = 3
