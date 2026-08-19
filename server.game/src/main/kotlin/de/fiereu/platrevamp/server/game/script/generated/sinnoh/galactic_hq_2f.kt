package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GalacticHq2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object GalacticHQ2F_Bed : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.askYesNo(GalacticHq2f.GalacticHQ2F_Text_TakeARest)) return
    ctx.say(GalacticHq2f.GalacticHQ2F_Text_FellAsleep)
    ctx.healParty()
    ctx.say(GalacticHq2f.GalacticHQ2F_Text_PokemonBecameFullyHealed)
  }
}

internal object GalacticHQ2F_BgSignNapRoom : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GalacticHq2f.GalacticHQ2F_Text_TeamGalacticNapRoom)
}

internal object GalacticHQ2F_BgSignTVRoom : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GalacticHq2f.GalacticHQ2F_Text_TeamGalacticTVRoom)
}

internal object GalacticHQ2F_BgSignCredo : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GalacticHq2f.GalacticHQ2F_Text_TeamGalacticCredo)
}

internal object GalacticHQ2F_KitchenSink : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GalacticHq2f.GalacticHQ2F_Text_KitchenSinkNotice)
}

internal object GalacticHQ2F_Report : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.askYesNo(GalacticHq2f.GalacticHQ2F_Text_ReadReport)) {
      ctx.say(GalacticHq2f.GalacticHQ2F_Text_PutReportBack)
      return
    }
    if (!ctx.askYesNo(GalacticHq2f.GalacticHQ2F_Text_StatuePlateText1)) {
      ctx.say(GalacticHq2f.GalacticHQ2F_Text_PutReportBack)
      return
    }
    ctx.say(GalacticHq2f.GalacticHQ2F_Text_StatuePlateText2)
    ctx.say(GalacticHq2f.GalacticHQ2F_Text_PutReportBack)
  }
}

internal object GalacticHQ2F_Refrigerator : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GalacticHq2f.GalacticHQ2F_Text_RefrigeratorNotice)
}

/** Script ids on `MAP_HEADER_GALACTIC_HQ_2F`, keyed `region:bank:map:id`. */
internal val GalacticHq2fScripts: Map<String, Script> =
    mapOf(
        "3:1:50:1" to GalacticHQ2F_Bed,
        "3:1:50:2" to GalacticHQ2F_BgSignNapRoom,
        "3:1:50:3" to GalacticHQ2F_BgSignTVRoom,
        "3:1:50:4" to GalacticHQ2F_BgSignCredo,
        "3:1:50:5" to GalacticHQ2F_KitchenSink,
        "3:1:50:6" to GalacticHQ2F_Report,
        "3:1:50:7" to GalacticHQ2F_Refrigerator,
    )
