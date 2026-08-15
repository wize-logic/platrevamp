package de.fiereu.platrevamp.common

/**
 * Where a character wakes up after their whole party faints, taken from the decomp's heal location
 * table. Entering a map that sets a respawn (the decomp `setrespawn`) stores its entry here, and
 * blacking out warps back to it.
 *
 * There is no facing: the decomp resets the avatar to face south on a white out rather than reading
 * one from the table.
 */
data class HealLocation(
    val regionId: Byte,
    val bankId: Byte,
    val mapId: Byte,
    val x: Short,
    val y: Short,
)
