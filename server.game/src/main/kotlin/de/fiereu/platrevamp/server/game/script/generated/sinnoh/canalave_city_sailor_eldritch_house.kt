package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CanalaveCitySailorEldritchHouse_OnTransition`:
 * ```
 * GoToIfEq VAR_LUNAR_WING_EVENT_STATE, 0, CanalaveCitySailorEldritchHouse_TryInitLunarWingEvent
 * CallIfEq VAR_LUNAR_WING_EVENT_STATE, 3, CanalaveCitySailorEldritchHouse_ResetLunarWingEventState
 * CallIfGe VAR_LUNAR_WING_EVENT_STATE, 1, CanalaveCitySailorEldritchHouse_SetLittleBoyPokefanFPositionsAtBed
 * ```
 */
internal object CanalaveCitySailorEldritchHouse_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port CanalaveCitySailorEldritchHouse_OnTransition")
}

/**
 * Not ported yet. Decomp `CanalaveCitySailorEldritchHouse_LittleBoy`:
 * ```
 * GoToIfEq VAR_LUNAR_WING_EVENT_STATE, 1, CanalaveCitySailorEldritchHouse_BoyThrashingInSleep
 * GoToIfEq VAR_LUNAR_WING_EVENT_STATE, 2, CanalaveCitySailorEldritchHouse_BoyThrashingInSleep
 * GoToIfEq VAR_LUNAR_WING_EVENT_STATE, 3, CanalaveCitySailorEldritchHouse_ScaryDreamDarkPokemon
 * NPCMessage CanalaveCitySailorEldritchHouse_Text_GoingToBeSailor
 * End
 * ```
 */
internal object CanalaveCitySailorEldritchHouse_LittleBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port CanalaveCitySailorEldritchHouse_LittleBoy")
}

/**
 * Not ported yet. Decomp `CanalaveCitySailorEldritchHouse_PokefanF`:
 * ```
 * SetVar VAR_0x8008, VAR_LUNAR_WING_EVENT_STATE
 * GoToIfEq VAR_0x8008, 1, CanalaveCitySailorEldritchHouse_WeFeelFrustrated
 * GoToIfEq VAR_0x8008, 2, CanalaveCitySailorEldritchHouse_WeFeelFrustrated
 * GoToIfEq VAR_0x8008, 3, CanalaveCitySailorEldritchHouse_CantThankYouEnough
 * NPCMessage CanalaveCitySailorEldritchHouse_Text_TooMuchEnergy
 * End
 * ```
 */
internal object CanalaveCitySailorEldritchHouse_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port CanalaveCitySailorEldritchHouse_PokefanF")
}

/** Script ids on `MAP_HEADER_CANALAVE_CITY_SAILOR_ELDRITCH_HOUSE`, keyed `region:bank:map:id`. */
internal val CanalaveCitySailorEldritchHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:44:1" to CanalaveCitySailorEldritchHouse_OnTransition,
        "3:0:44:2" to CanalaveCitySailorEldritchHouse_LittleBoy,
        "3:0:44:3" to CanalaveCitySailorEldritchHouse_PokefanF,
    )
