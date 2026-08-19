package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SolaceonTownPokemonNewsPress
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SolaceonTownPokemonNewsPress_GymGuide`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_COULD_NOT_RECEIVE_POKEMON_NEWS_PRESS_REWARD, SolaceonTownPokemonNewsPress_TryGiveReward
 * GoToIfSet FLAG_DAILY_RECEIVED_POKEMON_NEWS_PRESS_REWARD, SolaceonTownPokemonNewsPress_AnotherAssignmentTomorrow
 * GoToIfUnset FLAG_TALKED_TO_POKEMON_NEWS_PRESS_GYM_GUIDE, SolaceonTownPokemonNewsPress_ExpertWeveBeenLookingFor
 * GoToIfEq VAR_POKEMON_NEWS_PRESS_REQUESTED_POKEMON, 0, SolaceonTownPokemonNewsPress_HeresYourAssignment
 * GoTo SolaceonTownPokemonNewsPress_CheckBroughtRequestedPokemon
 * ```
 */
internal object SolaceonTownPokemonNewsPress_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonTownPokemonNewsPress_GymGuide")
}

internal object SolaceonTownPokemonNewsPress_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SolaceonTownPokemonNewsPress.TheNewspaperIsTiny)
}

/**
 * Not ported yet. Decomp `SolaceonTownPokemonNewsPress_PC`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message SolaceonTownPokemonNewsPress_Text_TopStory
 * Message SolaceonTownPokemonNewsPress_Text_ReadWhichArticle
 * InitGlobalTextMenu 1, 1, 0, VAR_RESULT
 * AddMenuEntry MenuEntries_Text_Article_DuskBall, 0
 * AddMenuEntry MenuEntries_Text_Article_HealBall, 1
 * AddMenuEntry MenuEntries_Text_Article_QuickBall, 2
 * AddMenuEntry MenuEntries_Text_Article_DiveBall, 3
 * AddMenuEntry MenuEntries_Text_Article_Exit, 4
 * ShowMenu
 * SetVar VAR_0x8008, VAR_RESULT
 * GoToIfEq VAR_0x8008, 0, SolaceonTownPokemonNewsPress_ArticleDuskBall
 * GoToIfEq VAR_0x8008, 1, SolaceonTownPokemonNewsPress_ArticleHealBall
 * GoToIfEq VAR_0x8008, 2, SolaceonTownPokemonNewsPress_ArticleQuickBall
 * GoToIfEq VAR_0x8008, 3, SolaceonTownPokemonNewsPress_ArticleDiveBall
 * GoTo SolaceonTownPokemonNewsPress_PCEnd
 * End
 * ```
 */
internal object SolaceonTownPokemonNewsPress_PC : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonTownPokemonNewsPress_PC")
}

/** Script ids on `MAP_HEADER_SOLACEON_TOWN_POKEMON_NEWS_PRESS`, keyed `region:bank:map:id`. */
internal val SolaceonTownPokemonNewsPressScripts: Map<String, Script> =
    mapOf(
        "3:1:183:1" to SolaceonTownPokemonNewsPress_GymGuide,
        "3:1:183:2" to SolaceonTownPokemonNewsPress_PokemonBreederM,
        "3:1:183:3" to SolaceonTownPokemonNewsPress_PC,
    )
