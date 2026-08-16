package de.fiereu.platrevamp.maps

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.MovementType

data class NpcDef(
    val entityIdx: Int,
    val graphicsId: Int,
    val x: Int,
    val y: Int,
    val elevation: Int,
    val movementType: MovementType,
    val movementRangeX: Int,
    val movementRangeY: Int,
    val trainerType: Int,
    val facing: Direction,
    val script: String = "0x0",
    /** Story flag that hides this npc by default, or "" when it is always shown. */
    val hideFlag: String = "",
    /**
     * The source game's own movement id, for regions whose movement table is not the GBA one that
     * [MovementType.forRegion] maps. -1 leaves the region mapping in charge, which is what the two
     * GBA regions want; anything else is sent as it was read.
     */
    val rawMovementId: Int = -1,
)
