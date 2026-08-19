package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * The quiz doors, which are engine machinery: `InitPersistedMapFeaturesForHearthomeGym` turns this
 * room's own map blocks, and nothing on this side turns a block. The doors stand open, so the gym
 * is walkable rather than a puzzle.
 */
internal object HearthomeGym_TrainerRoom2_Init : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_GYM_TRAINER_ROOM_2`, keyed `region:bank:map:id`. */
internal val HearthomeCityGymTrainerRoom2Scripts: Map<String, Script> =
    mapOf(
        "3:0:90:1" to HearthomeGym_TrainerRoom2_Init,
    )
