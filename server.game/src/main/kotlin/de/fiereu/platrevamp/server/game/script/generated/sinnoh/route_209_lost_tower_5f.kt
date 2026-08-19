package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route209LostTower5F_OldWoman1`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfUnset FLAG_USED_DEFOG_IN_ROUTE_209_LOST_TOWER_5F, Route209LostTower5F_ThisFogObscuresEverything
 * GoToIfSet FLAG_RECEIVED_ROUTE_209_LOST_TOWER_5F_SPELL_TAG, Route209LostTower5F_FantinaIsARegularVisitor
 * Message Route209LostTower5F_Text_DontBeShyTakeIt
 * SetVar VAR_0x8004, ITEM_SPELL_TAG
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Route209LostTower5F_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_ROUTE_209_LOST_TOWER_5F_SPELL_TAG
 * GoTo Route209LostTower5F_FantinaIsARegularVisitor
 * End
 * ```
 */
internal object Route209LostTower5F_OldWoman1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route209LostTower5F_OldWoman1")
}

/**
 * Not ported yet. Decomp `Route209LostTower5F_OldWoman2`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfUnset FLAG_USED_DEFOG_IN_ROUTE_209_LOST_TOWER_5F, Route209LostTower5F_ThisFogObscuresEverything2
 * GoToIfSet FLAG_RECEIVED_ROUTE_209_LOST_TOWER_5F_CLEANSE_TAG, Route209LostTower5F_PokemonFindSolaceHere
 * Message Route209LostTower5F_Text_TakeThis
 * SetVar VAR_0x8004, ITEM_CLEANSE_TAG
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Route209LostTower5F_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_ROUTE_209_LOST_TOWER_5F_CLEANSE_TAG
 * GoTo Route209LostTower5F_PokemonFindSolaceHere
 * End
 * ```
 */
internal object Route209LostTower5F_OldWoman2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route209LostTower5F_OldWoman2")
}

/** Script ids on `MAP_HEADER_ROUTE_209_LOST_TOWER_5F`, keyed `region:bank:map:id`. */
internal val Route209LostTower5fScripts: Map<String, Script> =
    mapOf(
        "3:1:105:1" to Route209LostTower5F_OldWoman1,
        "3:1:105:2" to Route209LostTower5F_OldWoman2,
    )
