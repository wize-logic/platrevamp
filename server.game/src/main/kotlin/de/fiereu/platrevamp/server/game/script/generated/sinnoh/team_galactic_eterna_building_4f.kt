package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.TeamGalacticEternaBuilding4f
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** A client call with no arguments and no server half. */
internal object TeamGalacticEternaBuilding4F_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Commander Jupiter at the top of the building, and the Bicycle behind her: beating her clears the
 * grunts out of Eterna and puts the cycle shop's owner back behind his counter, which is what the
 * road south over Cycling Road is waiting on.
 */
internal object TeamGalacticEternaBuilding4F_Jupiter : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(POKEFAN_M, MovementStep.FACE_UP)
    ctx.say(TeamGalacticEternaBuilding4f.TeamGalacticEternaBuilding4F_Text_IWillDealWithYou)
    if (ctx.trainerBattle(JUPITER) != BattleResult.VICTORY) return

    ctx.say(TeamGalacticEternaBuilding4f.TeamGalacticEternaBuilding4F_Text_WellArentYouTough)
    ctx.removeNpc(JUPITER_NPC)

    ctx.moveNpc(POKEFAN_M, *List(3) { MovementStep.WALK_UP }.toTypedArray())
    ctx.sayNpc(
        POKEFAN_M,
        TeamGalacticEternaBuilding4f.TeamGalacticEternaBuilding4F_Text_ThankYouCruiseByCycleShop)

    ctx.setFlag(SinnohFlags.FLAG_HIDE_ETERNA_CITY_GALACTIC_GRUNTS)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_TEAM_GALACTIC_ETERNA_BUILDING_1F_LOOKER)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_TEAM_GALACTIC_ETERNA_BUILDING_1F_GRUNT_M_LOOKER)
    ctx.setFlag(SinnohFlags.FLAG_TEAM_GALACTIC_LEFT_ETERNA_BUILDING)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CYCLE_SHOP_POKEFAN_M)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CYCLE_SHOP_CLEFAIRY)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ETERNA_CITY_POKECENTER_1F_BUNEARY)
    ctx.removeNpc(POKEFAN_M)
    ctx.removeNpc(CLEFAIRY)
    ctx.removeNpc(BUNEARY)
    ctx.setVar(SinnohVars.VAR_ETERNA_CITY_STATE, 3)
    ctx.setFlag(SinnohFlags.FLAG_ALT_MUSIC_GALACTIC_ETERNA_BUILDING)
  }
}

internal object TeamGalacticEternaBuilding4F_Clefairy : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(TeamGalacticEternaBuilding4f.TeamGalacticEternaBuilding4F_Text_ClefairyCry)
}

internal object TeamGalacticEternaBuilding4F_Buneary : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(TeamGalacticEternaBuilding4f.TeamGalacticEternaBuilding4F_Text_BunearyCry)
}

internal object TeamGalacticEternaBuilding4F_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_TEAM_GALACTIC_LEFT_ETERNA_BUILDING))
              TeamGalacticEternaBuilding4f
                  .TeamGalacticEternaBuilding4F_Text_ThankYouCruiseByCycleShop
          else TeamGalacticEternaBuilding4f.TeamGalacticEternaBuilding4F_Text_WhatsWithTeamGalactic)
}

internal object TeamGalacticEternaBuilding4F_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TeamGalacticEternaBuilding4f.TeamGalacticEternaBuilding4F_Text_WorkingForWorldPeace)
}

/** Script ids on `MAP_HEADER_TEAM_GALACTIC_ETERNA_BUILDING_4F`, keyed `region:bank:map:id`. */
internal val TeamGalacticEternaBuilding4fScripts: Map<String, Script> =
    mapOf(
        "3:0:75:1" to TeamGalacticEternaBuilding4F_OnLoad,
        "3:0:75:2" to TeamGalacticEternaBuilding4F_Jupiter,
        "3:0:75:3" to TeamGalacticEternaBuilding4F_Clefairy,
        "3:0:75:4" to TeamGalacticEternaBuilding4F_Buneary,
        "3:0:75:5" to TeamGalacticEternaBuilding4F_PokefanM,
        "3:0:75:6" to TeamGalacticEternaBuilding4F_BgSign,
    )

/** The map's object events, in the order its table lists them. */
private const val JUPITER_NPC = 0

private const val CLEFAIRY = 1

private const val POKEFAN_M = 2

private const val BUNEARY = 3

/** `TRAINER_COMMANDER_JUPITER_TEAM_GALACTIC_ETERNA_BUILDING`. */
private const val JUPITER = 406
