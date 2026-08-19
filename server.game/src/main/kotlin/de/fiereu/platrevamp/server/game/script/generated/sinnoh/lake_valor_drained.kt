package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.LakeValorDrained
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object LakeValorDrained_GruntM1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(LakeValorDrained.WhatYouDoWant)
}

internal object LakeValorDrained_GruntF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(LakeValorDrained.MagikarpWorthless)
}

internal object LakeValorDrained_GruntM2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(LakeValorDrained.NextStopLakeVerity)
}

/** The cry is the client's; the line is the same one the decomp shows. */
internal object LakeValorDrained_Magikarp : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(LakeValorDrained.MagikarpIsFlopping)
}

/** Script ids on `MAP_HEADER_LAKE_VALOR_DRAINED`, keyed `region:bank:map:id`. */
internal val LakeValorDrainedScripts: Map<String, Script> =
    mapOf(
        "3:1:58:1" to LakeValorDrained_GruntM1,
        "3:1:58:2" to LakeValorDrained_GruntF,
        "3:1:58:3" to LakeValorDrained_GruntM2,
        "3:1:58:4" to LakeValorDrained_Magikarp,
    )
