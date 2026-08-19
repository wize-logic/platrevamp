package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SurvivalArea
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SurvivalArea_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SurvivalArea.BagFullOfItems)
}

internal object SurvivalArea_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SurvivalArea.ComeHereToTrain)
}

internal object SurvivalArea_RuinManiac : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SurvivalArea.ScoreCommemorativePrints)
}

/**
 * Not ported yet. Decomp `SurvivalArea_Cameraman`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_BATTLED_STARK_MOUNTAIN_ROOM_3_HEATRAN, SurvivalArea_AllSetToProduce
 * Message SurvivalArea_Text_IFilmedRedGyarados
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SurvivalArea_Cameraman : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalArea_Cameraman")
}

/**
 * Not ported yet. Decomp `SurvivalArea_MapSignpost`:
 * ```
 * ShowMapSign SurvivalArea_Text_MapSign
 * End
 * ```
 */
internal object SurvivalArea_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalArea_MapSignpost")
}

/**
 * Not ported yet. Decomp `SurvivalArea_Buck`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 0
 * Message SurvivalArea_Text_ThisIsMyPlace
 * CloseMessage
 * ApplyMovement LOCALID_BUCK, SurvivalArea_Movement_BuckWalkOnSpotNorth
 * WaitMovement
 * LoadDoorAnimation 20, 10, 12, 18, ANIMATION_TAG_DOOR_1
 * PlayDoorOpenAnimation ANIMATION_TAG_DOOR_1
 * WaitForAnimation ANIMATION_TAG_DOOR_1
 * ApplyMovement LOCALID_BUCK, SurvivalArea_Movement_BuckEnterBattleground
 * WaitMovement
 * PlayDoorCloseAnimation ANIMATION_TAG_DOOR_1
 * WaitForAnimation ANIMATION_TAG_DOOR_1
 * UnloadAnimation ANIMATION_TAG_DOOR_1
 * RemoveObject LOCALID_BUCK
 * ReleaseAll
 * End
 * ```
 */
internal object SurvivalArea_Buck : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalArea_Buck")
}

internal object SurvivalArea_Door : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SurvivalArea.DoorMembersOnly)
}

/**
 * Not ported yet. Decomp `SurvivalArea_OnTransition`:
 * ```
 * GoTo SurvivalArea_SetRivalMessageTryRemoveWarp
 * End
 * ```
 */
internal object SurvivalArea_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalArea_OnTransition")
}

/**
 * Not ported yet. Decomp `SurvivalArea_OnLoad`:
 * ```
 * GoToIfUnset FLAG_ARRESTED_CHARON_STARK_MOUNTAIN, SurvivalArea_RemoveWarpBattleground
 * End
 * ```
 */
internal object SurvivalArea_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalArea_OnLoad")
}

/**
 * Not ported yet. Decomp `SurvivalArea_Rival`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetDayOfWeek VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, DAY_OF_WEEK_SUNDAY, SurvivalArea_RivalBattle
 * GoToIfEq VAR_MAP_LOCAL_0x00, DAY_OF_WEEK_SATURDAY, SurvivalArea_RivalBattle
 * BufferRivalName 0
 * BufferPlayerName 1
 * SetVar VAR_0x8008, VAR_RANDOM_SURVIVAL_AREA_RIVAL_MESSAGE
 * GoToIfEq VAR_0x8008, 0, SurvivalArea_PilingUpWins
 * GoToIfEq VAR_0x8008, 1, SurvivalArea_DidYouBattleEveryone
 * GoTo SurvivalArea_BestTrainersLovePokemon
 * End
 * ```
 */
internal object SurvivalArea_Rival : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalArea_Rival")
}

/** Script ids on `MAP_HEADER_SURVIVAL_AREA`, keyed `region:bank:map:id`. */
internal val SurvivalAreaScripts: Map<String, Script> =
    mapOf(
        "3:1:194:1" to SurvivalArea_Youngster,
        "3:1:194:2" to SurvivalArea_BattleGirl,
        "3:1:194:3" to SurvivalArea_RuinManiac,
        "3:1:194:4" to SurvivalArea_Cameraman,
        "3:1:194:5" to SurvivalArea_MapSignpost,
        "3:1:194:6" to SurvivalArea_Buck,
        "3:1:194:7" to SurvivalArea_Door,
        "3:1:194:8" to SurvivalArea_OnTransition,
        "3:1:194:9" to SurvivalArea_OnLoad,
        "3:1:194:10" to SurvivalArea_Rival,
    )
