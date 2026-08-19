package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.LakeVerityLowWater
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The body is `SetVar VAR_OBJ_GFX_ID_0`, which draws Rowan's assistant as the player's counterpart.
 * Sinnoh npc graphics are not modelled on this server, so there is nothing here to set — see
 * [Route201_OnTransition], which is the same three lines.
 */
internal object LakeVerityLowWater_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Clears the two Starly out of the lakeside once something has asked for it with the map's local
 * flag. Nothing in the region sets that flag, and their hide flag is already up on a new character,
 * so this is carried over rather than relied on.
 */
internal object LakeVerityLowWater_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)) return
    ctx.setFlag(SinnohFlags.FLAG_HIDE_LAKE_VERITY_LOW_WATER_STARLY)
    ctx.removeNpc(STARLY_SOUTH)
    ctx.removeNpc(STARLY_EAST)
    ctx.clearFlag(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)
  }
}

/**
 * Arriving at the lake with the rival: Cyrus is standing at the water's edge saying he will make
 * time and space his own, walks past them without explaining himself, and something in the lake
 * cries. It ends with the rival gone and `VAR_VISITED_LAKE_VERITY_WITH_RIVAL` at 1, which is what
 * every npc in Twinleaf reads to know the player has been here.
 *
 * The camera pan onto Cyrus, the cry, and the rival's exclamation marks are
 * refused (`SCRIPTS.md`), so the scene reads flatter here than it does on a
 * cartridge. The words, the walking and the state are all present.
 */
internal object LakeVerityLowWater_OnFrame_Cyrus : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearHasPartner()
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_UP),
        RIVAL to listOf(MovementStep.FAST_UP),
    )
    ctx.sayNpc(RIVAL, LakeVerityLowWater.WhatsGoingOn)
    ctx.sayNpc(CYRUS, LakeVerityLowWater.MakeTimeAndSpaceMine)

    ctx.moveNpc(
        CYRUS,
        *(List(5) { MovementStep.WALK_DOWN } +
                MovementStep.WALK_LEFT +
                List(4) { MovementStep.WALK_DOWN })
            .toTypedArray(),
    )
    ctx.sayNpc(CYRUS, LakeVerityLowWater.AllowMeToPass)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_RIGHT),
        RIVAL to listOf(MovementStep.WALK_RIGHT, MovementStep.FACE_LEFT),
    )
    ctx.moveNpc(
        CYRUS,
        MovementStep.WALK_DOWN,
        MovementStep.WALK_DOWN,
        MovementStep.WALK_DOWN,
        MovementStep.SET_INVISIBLE,
    )
    ctx.removeNpc(CYRUS)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_DOWN),
        RIVAL to listOf(MovementStep.WALK_LEFT, MovementStep.FACE_DOWN),
    )
    ctx.sayNpc(RIVAL, LakeVerityLowWater.WhatWasThatAbout)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_RIGHT),
        RIVAL to listOf(MovementStep.WALK_IN_PLACE_FAST_LEFT),
    )
    ctx.sayNpc(RIVAL, LakeVerityLowWater.LetsCatchThatLegendary)
    // The cry itself is a client sound; its line is the only part of it that reaches here.
    ctx.sign(LakeVerityLowWater.LegendaryCry)

    ctx.moveSelfAndNpcs(
        listOf(
            MovementStep.DELAY_8,
            MovementStep.FACE_UP,
            MovementStep.DELAY_8,
            MovementStep.FACE_RIGHT),
        RIVAL to
            listOf(
                MovementStep.FAST_UP,
                MovementStep.FAST_UP,
                MovementStep.FAST_UP,
                MovementStep.DELAY_8,
                MovementStep.WALK_IN_PLACE_FAST_LEFT,
                MovementStep.FACE_UP,
                MovementStep.DELAY_8,
                MovementStep.FAST_DOWN,
                MovementStep.FAST_DOWN,
                MovementStep.FAST_DOWN,
                MovementStep.WALK_IN_PLACE_FAST_LEFT,
            ),
    )
    ctx.sayNpc(RIVAL, LakeVerityLowWater.ThatWasTheLegendaryCrying)
    ctx.moveNpc(RIVAL, MovementStep.DELAY_8)
    ctx.sayNpc(RIVAL, LakeVerityLowWater.WaitWeDontHavePokeballs)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_DOWN),
        RIVAL to listOf(MovementStep.FAST_DOWN, MovementStep.FAST_DOWN),
    )
    ctx.setFlag(SinnohFlags.FLAG_HIDE_LAKE_VERITY_LOW_WATER_RIVAL)
    ctx.removeNpc(RIVAL)
    ctx.setVar(SinnohVars.VAR_FOLLOWER_RIVAL_STATE, 4)
    ctx.setVar(SinnohVars.VAR_VISITED_LAKE_VERITY_WITH_RIVAL, 1)
  }
}

/** Rowan, back at the lake later on, with one line the first time and another every time after. */
internal object LakeVerityLowWater_ProfRowan : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_LAKE_VERITY_LOW_WATER_PROF_ROWAN)) {
      ctx.say(LakeVerityLowWater.RowanHowWasLakeValor)
      return
    }
    ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_LAKE_VERITY_LOW_WATER_PROF_ROWAN)
    ctx.say(LakeVerityLowWater.RowanNoLegendaryHowWasLakeValor)
  }
}

internal object LakeVerityLowWater_Counterpart : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFemale) LakeVerityLowWater.LucasHowsLakeValor
          else LakeVerityLowWater.DawnHowHasLakeValor)
}

/** Both are a bare `End` in the decomp: a slot kept so the ids after them do not move. */
internal object LakeVerityLowWater_Dummy6 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object LakeVerityLowWater_Dummy7 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_LAKE_VERITY_LOW_WATER`, keyed `region:bank:map:id`. */
internal val LakeVerityLowWaterScripts: Map<String, Script> =
    mapOf(
        "3:1:55:1" to LakeVerityLowWater_OnTransition,
        "3:1:55:2" to LakeVerityLowWater_OnLoad,
        "3:1:55:3" to LakeVerityLowWater_OnFrame_Cyrus,
        "3:1:55:4" to LakeVerityLowWater_ProfRowan,
        "3:1:55:5" to LakeVerityLowWater_Counterpart,
        "3:1:55:6" to LakeVerityLowWater_Dummy6,
        "3:1:55:7" to LakeVerityLowWater_Dummy7,
    )

/** The map's object events, in the order the header lists them. */
private const val STARLY_EAST = 2

private const val STARLY_SOUTH = 3

private const val CYRUS = 4

private const val RIVAL = 5
