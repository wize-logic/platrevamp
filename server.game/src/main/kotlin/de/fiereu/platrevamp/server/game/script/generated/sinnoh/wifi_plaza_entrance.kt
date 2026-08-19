package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `WifiPlazaEntrance_OnFrame`:
 * ```
 * LockAll
 * GetRandom VAR_0x8000, 5
 * SetVar VAR_0x8008, VAR_0x8000
 * GoToIfEq VAR_0x8008, 0, WifiPlazaEntrance_WalkToWarpPanel5
 * GoToIfEq VAR_0x8008, 1, WifiPlazaEntrance_WalkToWarpPanel4
 * GoToIfEq VAR_0x8008, 2, WifiPlazaEntrance_WalkToWarpPanel3
 * GoToIfEq VAR_0x8008, 3, WifiPlazaEntrance_WalkToWarpPanel2
 * GoToIfEq VAR_0x8008, 4, WifiPlazaEntrance_WalkToWarpPanel1
 * End
 * ```
 */
internal object WifiPlazaEntrance_OnFrame : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port WifiPlazaEntrance_OnFrame")
}

/** Script ids on `MAP_HEADER_WIFI_PLAZA_ENTRANCE`, keyed `region:bank:map:id`. */
internal val WifiPlazaEntranceScripts: Map<String, Script> =
    mapOf(
        "3:2:74:1" to WifiPlazaEntrance_OnFrame,
    )
