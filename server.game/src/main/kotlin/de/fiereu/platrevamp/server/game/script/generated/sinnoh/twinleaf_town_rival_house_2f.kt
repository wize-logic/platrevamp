package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.TwinleafTownRivalHouse2f
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Coming up the stairs into the rival's room: he is packing, notices the player, tells them to wait
 * on the road and runs out past them. This is what opens Twinleaf's north exit — the guitarist
 * trigger goes to 2 here, and until it does he stops anyone leaving town.
 *
 * The decomp leaves his hide flag alone and leans on the engine's own removed-object list to keep
 * him out of the room afterwards. This server rebuilds a map's npcs from its data and the hide flag
 * every time it is entered, so the flag goes up here instead; without it he is back in his room the
 * moment the player walks downstairs and up again.
 */
internal object TwinleafTownRivalHouse2F_OnFrame_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.sayNpc(RIVAL, TwinleafTownRivalHouse2f.TwinleafTownRivalHouse2F_Text_TakeBagAndJournal)
    ctx.moveNpc(RIVAL, MovementStep.FACE_LEFT, MovementStep.DELAY_8)
    ctx.sayNpc(RIVAL, TwinleafTownRivalHouse2f.TwinleafTownRivalHouse2F_Text_WaitingOnTheRoad)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.WALK_DOWN, MovementStep.FACE_UP),
        RIVAL to
            listOf(
                MovementStep.FAST_LEFT,
                MovementStep.FAST_LEFT,
                MovementStep.FAST_LEFT,
                MovementStep.FAST_LEFT,
                MovementStep.FAST_UP,
                MovementStep.FAST_LEFT,
                MovementStep.FAST_LEFT,
                MovementStep.FAST_LEFT,
                MovementStep.SET_INVISIBLE,
            ),
    )
    ctx.removeNpc(RIVAL)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_TWINLEAF_TOWN_RIVAL_HOUSE_2F_RIVAL)
    ctx.setFlag(SinnohFlags.FLAG_RIVAL_LEFT_HOME)
    ctx.setVar(SinnohVars.VAR_RIVAL_HOUSE_STATE, 1)
    ctx.setVar(SinnohVars.VAR_TWINLEAF_TOWN_GUITARIST_TRIGGER_STATE, 2)
  }
}

internal object TwinleafTownRivalHouse2F_Wii : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TwinleafTownRivalHouse2f.TwinleafTownRivalHouse2F_Text_ItsAWii)
}

internal object TwinleafTownRivalHouse2F_PC : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TwinleafTownRivalHouse2f.TwinleafTownRivalHouse2F_Text_PCAdventureRules)
}

/** Script ids on `MAP_HEADER_TWINLEAF_TOWN_RIVAL_HOUSE_2F`, keyed `region:bank:map:id`. */
internal val TwinleafTownRivalHouse2fScripts: Map<String, Script> =
    mapOf(
        "3:1:157:1" to TwinleafTownRivalHouse2F_OnFrame_Rival,
        "3:1:157:2" to TwinleafTownRivalHouse2F_Wii,
        "3:1:157:3" to TwinleafTownRivalHouse2F_PC,
    )

/** `LOCALID_RIVAL`, the map's only object event. */
private const val RIVAL = 0
