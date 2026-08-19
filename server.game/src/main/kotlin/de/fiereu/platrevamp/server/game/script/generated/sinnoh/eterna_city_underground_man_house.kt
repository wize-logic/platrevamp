package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.EternaCityUndergroundManHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `EternaCityUndergroundManHouse_UndergroundMan`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfGe VAR_CURRENT_UNDERGROUND_MISSION, 9, EternaCityUndergroundManHouse_YouAreSpelunkingMaster
 * GoToIfSet FLAG_ACCEPTED_UNDERGROUND_MAN_AS_MENTOR, EternaCityUndergroundManHouse_GoToCurrentMission
 * GoToIfSet FLAG_RECEIVED_EXPLORER_KIT, EternaCityUndergroundManHouse_LetMeMentorYou
 * Message EternaCityUndergroundManHouse_Text_CallMeUndergroundMan
 * SetVar VAR_0x8004, ITEM_EXPLORER_KIT
 * SetVar VAR_0x8005, 1
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_EXPLORER_KIT
 * ClearFlag FLAG_HAS_ACTIVE_UNDERGROUND_MISSION
 * Message EternaCityUndergroundManHouse_Text_MentorYouBecomingSpelunker
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, EternaCityUndergroundManHouse_CantForceAcceptProposal
 * SetFlag FLAG_ACCEPTED_UNDERGROUND_MAN_AS_MENTOR
 * GoTo EternaCityUndergroundManHouse_GoToCurrentMission
 * ```
 */
internal object EternaCityUndergroundManHouse_UndergroundMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port EternaCityUndergroundManHouse_UndergroundMan")
}

internal object EternaCityUndergroundManHouse_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(EternaCityUndergroundManHouse.TunnelsGoEverywhere)
}

/**
 * Not ported yet. Decomp `EternaCityUndergroundManHouse_ScientistM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_TALKED_TO_UNDERGROUND_MAN_HOUSE_SCIENTIST_M, EternaCityUndergroundManHouse_YoudLikeMoreAdvice
 * SetFlag FLAG_TALKED_TO_UNDERGROUND_MAN_HOUSE_SCIENTIST_M
 * Message EternaCityUndergroundManHouse_Text_LetsDigUpSomeTreasure
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object EternaCityUndergroundManHouse_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port EternaCityUndergroundManHouse_ScientistM")
}

internal object EternaCityUndergroundManHouse_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(EternaCityUndergroundManHouse.OnSaleUndergroundRadar)
}

/**
 * Not ported yet. Decomp `EternaCityUndergroundManHouse_PC`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message EternaCityUndergroundManHouse_Text_ShortcutToTheUnderground
 * GoTo EternaCityUndergroundManHouse_PCHeadingsMenu
 * End
 * ```
 */
internal object EternaCityUndergroundManHouse_PC : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityUndergroundManHouse_PC")
}

internal object EternaCityUndergroundManHouse_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(EternaCityUndergroundManHouse.AllIUnearthAreArmorFossils)
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_UNDERGROUND_MAN_HOUSE`, keyed `region:bank:map:id`. */
internal val EternaCityUndergroundManHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:84:1" to EternaCityUndergroundManHouse_UndergroundMan,
        "3:0:84:2" to EternaCityUndergroundManHouse_Youngster,
        "3:0:84:3" to EternaCityUndergroundManHouse_ScientistM,
        "3:0:84:4" to EternaCityUndergroundManHouse_BgSign,
        "3:0:84:5" to EternaCityUndergroundManHouse_PC,
        "3:0:84:6" to EternaCityUndergroundManHouse_BugCatcher,
    )
