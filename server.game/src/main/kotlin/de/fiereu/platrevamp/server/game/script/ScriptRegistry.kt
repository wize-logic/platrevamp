package de.fiereu.platrevamp.server.game.script

/** Finds the [Script] for a decomp script label, or null when nothing is wired for it. */
class ScriptRegistry(private val byLabel: Map<String, Script>) {
  fun forLabel(scriptLabel: String): Script? = byLabel[scriptLabel]

  /**
   * Sinnoh events carry a numeric script id, not a unique decomp label. Those are stored as
   * `region:bank:map:id` so "1" on two maps cannot collide. A GBA string label still matches
   * itself.
   */
  fun forMap(regionId: Int, bankId: Int, mapId: Int, scriptLabel: String): Script? {
    if (scriptLabel.isEmpty() || scriptLabel == "0" || scriptLabel == "0x0") return null
    val r = regionId and 0xFF
    val b = bankId and 0xFF
    val m = mapId and 0xFF
    return byLabel["$r:$b:$m:$scriptLabel"] ?: byLabel[scriptLabel]
  }

  companion object {
    /**
     * Empty since 2026-08-20.
     *
     * This used to be `GeneratedScripts.byLabel` — 1,262 files and 6,075 `Script` objects rewriting
     * the games' own scripts in Kotlin, so that a server could run a cutscene for a client with no
     * game code in it. The client carries the engine's own script VM and the region's own bytecode
     * now (`mmo/docs/DIVERGENCE.md`, "who runs a cutscene"), so nothing in a played session reaches
     * this registry: the two callers left, [MapEntryScripts] and `InteractionService`, are both
     * dead for a client that runs its own scripts.
     *
     * The corpus is archived, not deleted — `server.game/archive/`, with the restore in its README.
     * The class stays because the shape it answers in is still how a map's events name a script,
     * and because an empty registry is the honest answer rather than a missing one.
     */
    fun generated(): ScriptRegistry = ScriptRegistry(emptyMap())
  }
}
