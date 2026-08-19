package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CelesticTownNorthwestHouse_Vendor_Unused`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message CelesticTownNorthwestHouse_Text_AWhileSinceCustomer
 * Common_VendorGreeting
 * CloseMessageWithoutErasing
 * PokeMartCommon
 * ReleaseAll
 * End
 * ```
 */
internal object CelesticTownNorthwestHouse_Vendor_Unused : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port CelesticTownNorthwestHouse_Vendor_Unused")
}

/**
 * Not ported yet. Decomp `CelesticTownNorthwestHouse_ExpertF`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object CelesticTownNorthwestHouse_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticTownNorthwestHouse_ExpertF")
}

/**
 * Not ported yet. Decomp `CelesticTownNorthwestHouse_ExpertM`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_CELESTIC
 * End
 * ```
 */
internal object CelesticTownNorthwestHouse_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticTownNorthwestHouse_ExpertM")
}

/**
 * Not ported yet. Decomp `CelesticTownNorthwestHouse_GymGuide`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message CelesticTownNorthwestHouse_Text_GlassesChangeTheWorld
 * GetHour VAR_RESULT
 * GoToIfLt VAR_RESULT, 4, CelesticTownNorthwestHouse_TryGiveWiseGlasses
 * GoToIfLt VAR_RESULT, 10, CelesticTownNorthwestHouse_TryGiveChoiceSpecs
 * GoToIfLt VAR_RESULT, 20, CelesticTownNorthwestHouse_TryGiveBlackGlasses
 * GoTo CelesticTownNorthwestHouse_TryGiveWiseGlasses
 * ```
 */
internal object CelesticTownNorthwestHouse_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticTownNorthwestHouse_GymGuide")
}

/** Script ids on `MAP_HEADER_CELESTIC_TOWN_NORTHWEST_HOUSE`, keyed `region:bank:map:id`. */
internal val CelesticTownNorthwestHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:190:1" to CelesticTownNorthwestHouse_Vendor_Unused,
        "3:1:190:2" to CelesticTownNorthwestHouse_ExpertF,
        "3:1:190:3" to CelesticTownNorthwestHouse_ExpertM,
        "3:1:190:4" to CelesticTownNorthwestHouse_GymGuide,
    )
