package de.fiereu.platrevamp.server.game.services.command

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.items.ItemDef

data class CheckpointMon(val dexId: Int, val level: Int, val moveIds: List<Int>)

val ALL_STORY_CHECKPOINTS: List<StoryCheckpoint> = KANTO_CHECKPOINTS + SINNOH_CHECKPOINTS

/**
 * [storyFlags] and [storyVars] replace the character's whole story state rather than merge into it.
 */
data class StoryCheckpoint(
    val name: String,
    val description: String,
    val region: Region,
    val bankId: Int,
    val mapId: Int,
    val x: Int,
    val y: Int,
    val facing: Direction,
    val storyFlags: Set<String>,
    val storyVars: Map<String, Int> = emptyMap(),
    val party: List<CheckpointMon> = emptyList(),
    val items: Map<ItemDef, Int> = emptyMap(),
)
