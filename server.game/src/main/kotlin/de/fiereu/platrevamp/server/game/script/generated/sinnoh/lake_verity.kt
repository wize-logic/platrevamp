package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.LakeVerity
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Where Rowan and the counterpart are standing depends on whether Team Galactic is still here: down
 * by the water while they are, up by the entrance once they have gone.
 */
internal object LakeVerity_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_TEAM_GALACTIC_LEFT_LAKE_VERITY)) {
      ctx.repositionNpc(PROF_ROWAN, 50, 37)
      ctx.repositionNpc(COUNTERPART, 50, 39)
      return
    }
    ctx.repositionNpc(
        PROF_ROWAN,
        ROWAN_LAKESIDE_X,
        if (ctx.getVar(SinnohVars.VAR_LAKE_VERITY_PROF_ROWAN_STATE) == 0) 50 else 51,
    )
  }
}

/** `End` and nothing else. */
internal object LakeVerity_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object LakeVerity_ProfRowan : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_TEAM_GALACTIC_LEFT_LAKE_VERITY)) {
      ctx.say(LakeVerity.GoToLakeAcuity)
      return
    }
    ctx.moveNpc(PROF_ROWAN, MovementStep.FACE_RIGHT)
    ctx.say(LakeVerity.HowDareYou)
    ctx.say(if (ctx.isFemale) LakeVerity.LucasNeedsYourHelp else LakeVerity.DawnNeedsYourHelp)
  }
}

internal object LakeVerity_Counterpart : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          when {
            ctx.isFlagSet(SinnohFlags.FLAG_TEAM_GALACTIC_LEFT_LAKE_VERITY) && ctx.isFemale ->
                LakeVerity.LucasWhatsGalacticUpTo
            ctx.isFlagSet(SinnohFlags.FLAG_TEAM_GALACTIC_LEFT_LAKE_VERITY) ->
                LakeVerity.DawnWhatIsTeamGalacticUpTo
            ctx.isFemale -> LakeVerity.LucasILostToHerButJustBarely
            else -> LakeVerity.DawnICouldntBeatThisPerson
          })
}

/** Rowan sees the player arrive and asks them to go and help; nothing else here needs saying. */
internal object LakeVerity_OnFrame_ProfRowanNoticePlayer : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(PROF_ROWAN, MovementStep.FACE_DOWN)
    ctx.sayNpc(
        PROF_ROWAN,
        if (ctx.isFemale) LakeVerity.YouveGotToHelpLucas else LakeVerity.YouveGotToHelpDawn)
    ctx.setVar(SinnohVars.VAR_LAKE_VERITY_PROF_ROWAN_STATE, 1)
  }
}

/**
 * Commander Mars, and the end of Team Galactic's business at this lake. Beating her clears the four
 * grunts and the commander off the map and opens Lake Acuity.
 *
 * The screen fade the decomp clears them under is the client's; here they simply go.
 */
internal object LakeVerity_Mars : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(COUNTERPART, MovementStep.FACE_RIGHT)
    ctx.say(LakeVerity.MarsIntro)
    if (ctx.trainerBattle(MARS_TRAINER) != BattleResult.VICTORY) return

    ctx.say(LakeVerity.MarsDefeat)
    ctx.say(LakeVerity.WerePullingOut)
    ctx.say(LakeVerity.NowWeveGotAllLakePokemon)

    ctx.removeNpc(MARS)
    ctx.removeNpc(GRUNT_M)
    ctx.removeNpc(GALACTIC_GRUNT_1)
    ctx.removeNpc(GALACTIC_GRUNT_2)
    ctx.removeNpc(GALACTIC_GRUNT_3)
    ctx.removeNpc(GALACTIC_GRUNT_4)
    ctx.setFlag(SinnohFlags.FLAG_ALT_MUSIC_LAKE_VERITY)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_LEFT), COUNTERPART to listOf(MovementStep.FACE_DOWN))
    ctx.repositionNpc(PROF_ROWAN, 53, 39)

    ctx.setFlag(SinnohFlags.FLAG_HIDE_MT_CORONET_1F_NORTH_ROOM_1_GRUNTS_M)
    ctx.setFlag(SinnohFlags.FLAG_TEAM_GALACTIC_LEFT_LAKE_VERITY)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_LAKE_ACUITY_JUPITER)
    ctx.setVar(SinnohVars.VAR_LAKE_ACUITY_STATE, 1)
    ctx.say(LakeVerity.WhatIsHappeningAtLakeAcuity)
  }
}

internal object LakeVerity_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(LakeVerity.WhatsWithThisOldTimer)
}

/** Script ids on `MAP_HEADER_LAKE_VERITY`, keyed `region:bank:map:id`. */
internal val LakeVerityScripts: Map<String, Script> =
    mapOf(
        "3:1:56:1" to LakeVerity_OnTransition,
        "3:1:56:2" to LakeVerity_OnLoad,
        "3:1:56:3" to LakeVerity_ProfRowan,
        "3:1:56:4" to LakeVerity_Counterpart,
        "3:1:56:5" to LakeVerity_OnFrame_ProfRowanNoticePlayer,
        "3:1:56:6" to LakeVerity_Mars,
        "3:1:56:7" to LakeVerity_GruntM,
    )

/** The map's object events, in the order its table lists them. */
private const val GALACTIC_GRUNT_1 = 0

private const val GALACTIC_GRUNT_3 = 1

private const val GALACTIC_GRUNT_2 = 2

private const val GALACTIC_GRUNT_4 = 3

private const val PROF_ROWAN = 5

private const val COUNTERPART = 6

private const val MARS = 7

private const val GRUNT_M = 8

/** The column he stands on down by the water; the row is the state. */
private const val ROWAN_LAKESIDE_X = 46

/** `TRAINER_COMMANDER_MARS_LAKE_VERITY`. */
private const val MARS_TRAINER = 405
