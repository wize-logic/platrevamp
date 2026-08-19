package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeTv2fGallery
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Hiker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_0x8007, 0
 * CallIfUnset FLAG_ENTERED_DRESSING_ROOM, _006F
 * GoToIfEq VAR_MAP_LOCAL_0x01, 0, JubilifeTV2FGallery_AskDressUpPokemon
 * GoToIfEq VAR_MAP_LOCAL_0x01, 1, JubilifeTV2FGallery_AskDressUpPokemonChangePhoto
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Hiker")
}

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Frame0`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * DressUpPhotoHasData 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, JubilifeTV2FGallery_FrameForHoldingPortrait
 * FadeScreenOut
 * WaitFadeScreen
 * ShowDressUpPhoto 0, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Frame0 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Frame0")
}

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Frame1`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * DressUpPhotoHasData 1, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, JubilifeTV2FGallery_FrameForHoldingPortrait
 * FadeScreenOut
 * WaitFadeScreen
 * ShowDressUpPhoto 1, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Frame1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Frame1")
}

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Frame2`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * DressUpPhotoHasData 2, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, JubilifeTV2FGallery_FrameForHoldingPortrait
 * FadeScreenOut
 * WaitFadeScreen
 * ShowDressUpPhoto 2, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Frame2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Frame2")
}

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Frame3`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * DressUpPhotoHasData 3, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, JubilifeTV2FGallery_FrameForHoldingPortrait
 * FadeScreenOut
 * WaitFadeScreen
 * ShowDressUpPhoto 3, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Frame3 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Frame3")
}

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Frame4`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * DressUpPhotoHasData 4, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, JubilifeTV2FGallery_FrameForHoldingPortrait
 * FadeScreenOut
 * WaitFadeScreen
 * ShowDressUpPhoto 4, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Frame4 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Frame4")
}

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Frame5`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * DressUpPhotoHasData 5, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, JubilifeTV2FGallery_FrameForHoldingPortrait
 * FadeScreenOut
 * WaitFadeScreen
 * ShowDressUpPhoto 5, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Frame5 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Frame5")
}

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Frame6`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * DressUpPhotoHasData 6, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, JubilifeTV2FGallery_FrameForHoldingPortrait
 * FadeScreenOut
 * WaitFadeScreen
 * ShowDressUpPhoto 6, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Frame6 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Frame6")
}

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Frame7`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * DressUpPhotoHasData 7, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, JubilifeTV2FGallery_FrameForHoldingPortrait
 * FadeScreenOut
 * WaitFadeScreen
 * ShowDressUpPhoto 7, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Frame7 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Frame7")
}

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Frame8`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * DressUpPhotoHasData 8, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, JubilifeTV2FGallery_FrameForHoldingPortrait
 * FadeScreenOut
 * WaitFadeScreen
 * ShowDressUpPhoto 8, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Frame8 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Frame8")
}

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Frame9`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * DressUpPhotoHasData 9, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, JubilifeTV2FGallery_FrameForHoldingPortrait
 * FadeScreenOut
 * WaitFadeScreen
 * ShowDressUpPhoto 9, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Frame9 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Frame9")
}

/**
 * Not ported yet. Decomp `JubilifeTV2FGallery_Frame10`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * DressUpPhotoHasData 10, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, JubilifeTV2FGallery_FrameForHoldingPortrait
 * FadeScreenOut
 * WaitFadeScreen
 * ShowDressUpPhoto 10, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2FGallery_Frame10 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2FGallery_Frame10")
}

internal object JubilifeTV2FGallery_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv2fGallery.JubilifeTV2FGallery_Text_DisplayTrainersMixedRecordsWith)
}

internal object JubilifeTV2FGallery_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv2fGallery.JubilifeTV2FGallery_Text_SomeoneGaveNewBackdrop)
}

/** Script ids on `MAP_HEADER_JUBILIFE_TV_2F_GALLERY`, keyed `region:bank:map:id`. */
internal val JubilifeTv2fGalleryScripts: Map<String, Script> =
    mapOf(
        "3:0:15:1" to JubilifeTV2FGallery_Hiker,
        "3:0:15:2" to JubilifeTV2FGallery_Frame0,
        "3:0:15:3" to JubilifeTV2FGallery_Frame1,
        "3:0:15:4" to JubilifeTV2FGallery_Frame2,
        "3:0:15:5" to JubilifeTV2FGallery_Frame3,
        "3:0:15:6" to JubilifeTV2FGallery_Frame4,
        "3:0:15:7" to JubilifeTV2FGallery_Frame5,
        "3:0:15:8" to JubilifeTV2FGallery_Frame6,
        "3:0:15:9" to JubilifeTV2FGallery_Frame7,
        "3:0:15:10" to JubilifeTV2FGallery_Frame8,
        "3:0:15:11" to JubilifeTV2FGallery_Frame9,
        "3:0:15:12" to JubilifeTV2FGallery_Frame10,
        "3:0:15:13" to JubilifeTV2FGallery_PokemonBreederM,
        "3:0:15:14" to JubilifeTV2FGallery_Twin,
    )
