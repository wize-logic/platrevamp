package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FlowerShop_PokemonBreederF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_DAILY_RECEIVED_FLOWER_SHOP_BERRY, FlowerShop_PlantBerryInSoil
 * Message FlowerShop_Text_BerryWillGrowIntoPlant
 * GetRandom VAR_0x8004, 5
 * AddVar VAR_0x8004, ITEM_CHERI_BERRY / * Cheri, Chesto, Pecha, Rawst or Aspear * /
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, FlowerShop_BagIsFull
 * SetFlag FLAG_DAILY_RECEIVED_FLOWER_SHOP_BERRY
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object FlowerShop_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FlowerShop_PokemonBreederF")
}

/**
 * Not ported yet. Decomp `FlowerShop_Lass`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_FLOWER_SHOP_SPRAYDUCK, FlowerShop_UseSprayduckToWaterSoil
 * Message FlowerShop_Text_WaterBerriesUsingSprayduck
 * SetVar VAR_0x8004, ITEM_SPRAYDUCK
 * SetVar VAR_0x8005, 1
 * SetFlag FLAG_RECEIVED_FLOWER_SHOP_SPRAYDUCK
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object FlowerShop_Lass : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FlowerShop_Lass")
}

/**
 * Not ported yet. Decomp `FlowerShop_Beauty`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * ShowAccessoryShop
 * ReleaseAll
 * End
 * ```
 */
internal object FlowerShop_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FlowerShop_Beauty")
}

/** Script ids on `MAP_HEADER_FLOWER_SHOP`, keyed `region:bank:map:id`. */
internal val FlowerShopScripts: Map<String, Script> =
    mapOf(
        "3:1:174:1" to FlowerShop_PokemonBreederF,
        "3:1:174:2" to FlowerShop_Lass,
        "3:1:174:3" to FlowerShop_Beauty,
    )
