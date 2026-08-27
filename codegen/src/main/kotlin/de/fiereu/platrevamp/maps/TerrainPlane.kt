package de.fiereu.platrevamp.maps

import de.fiereu.platrevamp.common.Tile2D
import de.fiereu.platrevamp.common.enums.TileBehavior
import java.util.Base64
import java.util.concurrent.ConcurrentHashMap

/**
 * The walkable surface of one Sinnoh map matrix.
 *
 * A DS map is a grid of fixed size chunks rather than one rectangle of metatiles, and a matrix is
 * shared by every map header placed on it: the 84 headers of the overworld all sit on the same
 * 960x960 tile plane and their event coordinates are global to it. So the plane belongs to the
 * matrix, the maps reference it, and [tileAt] takes those same global coordinates.
 *
 * Each chunk is the 2048 byte terrain attribute plane of a land data file, base64 encoded, one
 * little endian u16 per tile. Chunks are decoded on first use and cached, because the overworld is
 * 900 of them and a session walks a handful.
 */
class TerrainPlane(
    val cols: Int,
    val rows: Int,
    private val chunkSide: Int,
    /** One chunk per cell in row major order, null where the matrix leaves the cell empty. */
    private val chunks: List<String?>,
    /** The matrix's own per cell altitude, carried as it is stored; nothing here interprets it. */
    private val altitudes: List<Int>,
    private val behaviors: Array<TileBehavior>,
    /**
     * The map header id that owns each cell. An overworld map is a stretch of this plane rather
     * than a rectangle with edges, so this grid is the only thing that says which map a tile
     * belongs to — it is what `FieldMap_ChangeZone` reads to know the player has walked from
     * Twinleaf Town onto Route 201. Empty on a matrix generated before it was carried.
     */
    private val headers: List<Int> = emptyList(),
) {

  val width: Int = cols * chunkSide
  val height: Int = rows * chunkSide

  private val decoded = ConcurrentHashMap<Int, IntArray>()

  fun tileAt(x: Int, y: Int): Tile2D? {
    val plane = planeAt(x, y) ?: return null
    val raw = plane[(y % chunkSide) * chunkSide + (x % chunkSide)]
    return Tile2D(
        // No metatile id exists on a DS map, the scene is a model. The attribute word is carried
        // whole so nothing is lost to a field that means something else here.
        material = raw.toShort(),
        // Bit 15 set is impassable: TerrainCollisionManager_CheckCollision reads exactly this bit.
        collision = if ((raw and 0x8000) != 0) 1 else 0,
        behavior = behaviors[raw and 0xFF],
    )
  }

  /**
   * The matrix cell altitude under a tile, or null outside the matrix or on a plane without them.
   *
   * Empty on 268 of Sinnoh's 937 matrices, the same way [headers] is empty on a matrix generated
   * before they were carried. Without this guard the bounds check passes and the index throws, so
   * every caller of a map on one of those matrices died rather than falling back: `/warp` to any of
   * them answered only "/warp failed".
   */
  fun altitudeAt(x: Int, y: Int): Int? {
    if (altitudes.isEmpty() || x < 0 || y < 0 || x >= width || y >= height) return null
    return altitudes[(y / chunkSide) * cols + (x / chunkSide)]
  }

  /** The map header id that owns a tile, or null outside the matrix or on a plane without them. */
  fun headerAt(x: Int, y: Int): Int? {
    if (headers.isEmpty() || x < 0 || y < 0 || x >= width || y >= height) return null
    return headers[(y / chunkSide) * cols + (x / chunkSide)]
  }

  private fun planeAt(x: Int, y: Int): IntArray? {
    if (x < 0 || y < 0 || x >= width || y >= height) return null
    val cell = (y / chunkSide) * cols + (x / chunkSide)
    decoded[cell]?.let {
      return it
    }
    val encoded = chunks[cell] ?: return null
    val bytes = Base64.getDecoder().decode(encoded)
    val plane =
        IntArray(bytes.size / 2) {
          (bytes[it * 2].toInt() and 0xFF) or ((bytes[it * 2 + 1].toInt() and 0xFF) shl 8)
        }
    decoded[cell] = plane
    return plane
  }
}
