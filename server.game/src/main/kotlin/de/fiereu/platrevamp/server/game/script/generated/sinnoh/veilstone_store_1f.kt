package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneStore1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object VeilstoneStore1F_Attendant : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore1f.VeilstoneStore1F_Text_Welcome)
}

internal object VeilstoneStore1F_MiddleAgedMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore1f.VeilstoneStore1F_Text_EnsureCustomerSatisfaction)
}

internal object VeilstoneStore1F_Lady : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore1f.VeilstoneStore1F_Text_FormalAirOfLuxury)
}

/**
 * Not ported yet. Decomp `VeilstoneStore1F_RightVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_VEILSTONE_1F_RIGHT
 * End
 * ```
 */
internal object VeilstoneStore1F_RightVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore1F_RightVendor")
}

/**
 * Not ported yet. Decomp `VeilstoneStore1F_LeftVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_VEILSTONE_1F_LEFT
 * End
 * ```
 */
internal object VeilstoneStore1F_LeftVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore1F_LeftVendor")
}

internal object VeilstoneStore1F_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneStore1f.VeilstoneStore1F_Text_DiscoverANewYou)
}

internal object VeilstoneStore1F_Directory : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneStore1f.VeilstoneStore1F_Text_Directory)
}

/**
 * Not ported yet. Decomp `VeilstoneStore1F_Socialite`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_VEILSTONE_STORE_1F_ACCESSORY_STARTER_MASK, VeilstoneStore1F_Socialite_AfterMaskGiven
 * GetPlayerStarterSpecies VAR_RESULT
 * CallIfEq VAR_RESULT, SPECIES_TURTWIG, VeilstoneStore1F_Socialite_Turtwig
 * CallIfEq VAR_RESULT, SPECIES_CHIMCHAR, VeilstoneStore1F_Socialite_Chimchar
 * CallIfEq VAR_RESULT, SPECIES_PIPLUP, VeilstoneStore1F_Socialite_Piplup
 * SetVar VAR_VEILSTONE_STORE_1F_ACCESSORY_STARTER_MASK, LOCAL_VAR_ACCESSORY_ID
 * BufferAccessoryNameWithArticle 0, LOCAL_VAR_ACCESSORY_ID
 * Message VeilstoneStore1F_Text_IMadeAnAccessory
 * SetVar LOCAL_VAR_COUNT, 1
 * Common_GiveAccessoryWaitForConfirm
 * SetFlag FLAG_RECEIVED_VEILSTONE_STORE_1F_ACCESSORY_STARTER_MASK
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object VeilstoneStore1F_Socialite : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore1F_Socialite")
}

/** Script ids on `MAP_HEADER_VEILSTONE_STORE_1F`, keyed `region:bank:map:id`. */
internal val VeilstoneStore1fScripts: Map<String, Script> =
    mapOf(
        "3:0:137:1" to VeilstoneStore1F_Attendant,
        "3:0:137:2" to VeilstoneStore1F_MiddleAgedMan,
        "3:0:137:3" to VeilstoneStore1F_Lady,
        "3:0:137:4" to VeilstoneStore1F_RightVendor,
        "3:0:137:5" to VeilstoneStore1F_LeftVendor,
        "3:0:137:6" to VeilstoneStore1F_BgSign,
        "3:0:137:7" to VeilstoneStore1F_Directory,
        "3:0:137:8" to VeilstoneStore1F_Socialite,
    )
