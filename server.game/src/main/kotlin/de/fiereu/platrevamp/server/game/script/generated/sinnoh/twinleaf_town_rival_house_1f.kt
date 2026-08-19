package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.TwinleafTownRivalHouse1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The rival's mother, downstairs, whose whole part is a ladder of the same story states the rest of
 * Twinleaf reads. Her first line is the only one in the opening that depends on the player's
 * gender.
 */
internal object TwinleafTownRivalHouse1F_RivalsMom : Script {
  override suspend fun run(ctx: ScriptContext) {
    when {
      ctx.isFlagSet(SinnohFlags.FLAG_HAS_POKEDEX) ->
          ctx.say(TwinleafTownRivalHouse1f.TwinleafTownRivalHouse1F_Text_TookOffLikeUsual)
      ctx.getVar(SinnohVars.VAR_VISITED_LAKE_VERITY_WITH_RIVAL) >= 1 ->
          ctx.say(TwinleafTownRivalHouse1f.TwinleafTownRivalHouse1F_Text_FriendsWithPokemonToo)
      ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_RIVAL_HOUSE_RIVAL_MOM_RIVAL_LEFT) ->
          ctx.say(TwinleafTownRivalHouse1f.TwinleafTownRivalHouse1F_Text_HeShouldBeOnRoute201)
      ctx.isFlagSet(SinnohFlags.FLAG_RIVAL_LEFT_HOME) -> {
        ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_RIVAL_HOUSE_RIVAL_MOM_RIVAL_LEFT)
        ctx.say(TwinleafTownRivalHouse1f.TwinleafTownRivalHouse1F_Text_RocketedOffLikeUsual)
      }
      ctx.isFemale ->
          ctx.say(TwinleafTownRivalHouse1f.TwinleafTownRivalHouse1F_Text_ComeCallingOnRival)
      else -> ctx.say(TwinleafTownRivalHouse1f.TwinleafTownRivalHouse1F_Text_LookingForRival)
    }
  }
}

/** Script ids on `MAP_HEADER_TWINLEAF_TOWN_RIVAL_HOUSE_1F`, keyed `region:bank:map:id`. */
internal val TwinleafTownRivalHouse1fScripts: Map<String, Script> =
    mapOf(
        "3:1:156:1" to TwinleafTownRivalHouse1F_RivalsMom,
    )
