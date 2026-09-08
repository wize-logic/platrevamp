package de.fiereu.platrevamp.common

/**
 * Where Fly lands, taken from the same decomp table [HealLocation] comes from.
 *
 * A cartridge spawn row carries two destinations: the Pokemon Centre a white out drops the player
 * in, and the tile outside that a Fly drops them on. The second is this. Its coordinates are global
 * to the map's matrix, the way every other outdoor coordinate here is, and the map is named by the
 * engine's own header id rather than by a bank and a map, because that is what the client reports
 * when it lands.
 *
 * [firstArrivalFlagId] is the row's own gate: the engine sets it the first time the player stands
 * on that map (`TryUnlockFlyLocationByMap`), the town map offers a destination only once it is set
 * (`CheckFlyLocationUnlocked`), and it rides to this server with every other flag the client's VM
 * writes, so the server can ask the same question of the same fact.
 */
data class FlyLocation(
    val mapHeaderId: Int,
    val x: Int,
    val z: Int,
    val firstArrivalFlagId: Int,
)
