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
    /**
     * How far this npc can see along the direction it faces, the decomp's own sight range: a DS
     * object's first data word, a GBA object's `trainer_sight_or_berry_tree_id`. 0 for anyone who
     * is not a trainer.
     */
    val sightRange: Int = 0,
    /**
     * The trainer this npc *is*, or 0. A DS object carries the trainer id in the place a script id
     * would go — the build turns `TRAINER_X` into `SCRIPT_ID_OFFSET_SINGLE_BATTLES + id - 1` — so
     * for those there is nothing to port and the fight is the table's. A GBA object carries a
     * script label whose body runs the battle, so it keeps 0 and answers through [script].
     */
    val trainerId: Int = 0,
    /**
     * Which shelf this person sells, or -1 for the overwhelming majority who sell nothing. 0 is the
     * ordinary mart, whose stock is not a list at all but a nineteen-row table widened by the
     * player's badge count; 1 and up are the source cartridge's numbered shops, offset by one so
     * that -1 can mean "no". [PortedMarts] holds both.
     *
     * A clerk is not a kind of person in either game, it is a script that reaches one of two shared
     * routines, so this is read out of the script the object points at rather than off the object.
     */
    val martShelf: Int = -1,
)
