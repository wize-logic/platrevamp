package de.fiereu.platrevamp.codegen.maps

import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Base64
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.intOrNull
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive

/**
 * A whole region that reached the client out of another cartridge, as the server has to know it.
 *
 * The client already has these maps: `mmo/tools/portmap.py --region johto` converts them into the
 * engine's own field archives out of the player's image, and the engine draws them and stops the
 * player at their walls. The server had no record of any of that — a [ParsedRegion] is built from a
 * decompilation, and Johto is not one of the regions this repository generates maps for — so every
 * tile of a ported map was a tile `MovementService` had to allow, because `tileAt` returning null
 * means "no record, let it through".
 *
 * This closes that, and it reads the same three things the porter reads, from the HeartGold decomp
 * rather than from a cartridge:
 * - `mmo/MAPS`, generated from that decomp's own map headers, which says which region each map is
 *   in, which matrix it sits on and what kind of place it is.
 * - the matrices under `files/fielddata/mapmatrix/map_matrix`, one file each, which say which cells
 *   a map header owns and which land data sits in each.
 * - `files/a/0/6/5`, the land data archive, whose members carry the 32x32 attribute plane.
 *
 * All three are committed in that decomp and byte-identical to the cartridge's — checked against an
 * image before this was written — so a server built from a clean checkout knows the same geometry
 * the player's client draws, and no ripped byte has to live in this repository.
 *
 * ## Two halves of one rule
 *
 * A ported map's wire address is the header id the port gave it, and the server has to know that
 * number without ever seeing the package. So it is not a table the porter writes: it is
 * `headerBase + i` over the region's maps in source header order, computed here out of `mmo/MAPS`
 * and computed identically by `portmap.py`'s `region_run`. `mmo/tests/mapformat_test.sh` is what
 * keeps the two implementations of that one sentence honest.
 *
 * ## Why the overworld is one plane and not fifty-three
 *
 * HeartGold draws Johto the way this game draws Sinnoh: every outdoor map is a stretch of one
 * shared matrix, their event coordinates are global to it, and the header under the player is read
 * out of the matrix's own header grid as they walk. The porter cuts the rectangle the region's maps
 * sit in once, and this cuts the same rectangle: the same origin, the same cells, the same
 * translation, so a coordinate the server checks lands on the tile the client drew. The header grid
 * carries the ids THIS PORT handed out, which is what `MovementService.changedZone` reads to move a
 * player from Goldenrod onto Route 34 without a warp.
 *
 * A map with a matrix to itself needs no cut: every cell is already its, and a Pokemon Center's is
 * one 32x32.
 *
 * ## What makes the two halves agree about a tile
 *
 * The translation is `mmo/TERRAIN_MAP`, the same table the porter uses, and the arithmetic on
 * either side is one line: take the row's byte, keep bit 15, drop the seven bits HeartGold uses and
 * this game does not read. If that table changes, both halves change with it; if this file and the
 * porter ever disagree about anything else, the server would be lenient rather than wrong, which is
 * the safe direction for a check that only ever refuses.
 */
class PortedTerrainParser(
    private val decompDir: File,
    private val mmoDir: File,
    private val regions: List<String>,
    private val headerBase: Int,
    private val regionId: Int,
    private val tileBehaviors: List<String>,
) {

  private val cutOrigins = mutableMapOf<String, Pair<Int, Int>>()

  fun parse(): ParsedRegion {
    val translation = readTranslation()
    val encounters = readEncounters()
    val rows = readMapRows().filter { it.region in regions && it.kind in PORTED_KINDS }
    if (rows.isEmpty()) {
      error("no map in ${File(mmoDir, MAPS).path} is in ${regions.joinToString(" or ")}")
    }
    val ordered = rows.sortedBy { it.header }
    // A map's address is `base + its own source header`, not its position in
    // this run: an index would have moved every Johto map the day Kanto was
    // ported beside it, and a saved position would name somewhere else.
    val headers = ordered.associate { it.header to headerBase + it.header }

    val byHeader = ordered.associateBy { it.header }
    val warpSources = readSourceWarps(ordered)

    val land = Narc.members(File(decompDir, LAND_DATA).readBytes())
    val chunks = mutableMapOf<String, ParsedTerrainChunk>()
    val matrices = mutableListOf<ParsedTerrainMatrix>()
    val refs = mutableMapOf<String, ParsedTerrainMatrix>()

    // One plane per region, for the reason the porter cuts one per region: the
    // two together span 45 columns of the shared overworld against the
    // engine's 30, so they are one package and two matrices.
    val outdoor = ordered.filter { it.matrix == SHARED_MATRIX }
    if (outdoor.isNotEmpty()) {
      val shared = readMatrix(matrixFile(SHARED_MATRIX))
      for (region in outdoor.map { it.region }.distinct().sorted()) {
        val mine = outdoor.filter { it.region == region }
        val matrix = cutRegion(region, shared, mine, headers, land, translation, chunks)
        matrices += matrix
        mine.forEach { refs[it.name] = matrix }
      }
    }
    // A matrix that belongs to one map is carried whole, and two maps naming the same one share it
    // — HeartGold gives every Pokemon Center of a size the same 1x1, and generating a copy per map
    // would be the same bytes under 180 names.
    val own = mutableMapOf<Int, ParsedTerrainMatrix>()
    for (row in ordered.filter { it.matrix != SHARED_MATRIX }) {
      refs[row.name] =
          own.getOrPut(row.matrix) {
            val matrix =
                carryWhole(
                    "matrix_${row.matrix}",
                    readMatrix(matrixFile(row.matrix)),
                    land,
                    translation,
                    chunks,
                )
            matrices += matrix
            matrix
          }
    }

    // After the cuts: a shared-matrix map's people are placed in its region's frame, and that
    // frame is not known until the region has been cut out of the overworld.
    val npcSources = readSourceTrainers(ordered, readMartScripts())
    val maps =
        ordered.map { row ->
          val matrix = refs.getValue(row.name)
          val header = headers.getValue(row.header)
          buildMap(
              row,
              header,
              matrix,
              encounters[row.enc].orEmpty(),
              portWarps(row, warpSources, byHeader),
              npcSources[row.header].orEmpty())
        }
    println(
        "[maps] ported: ${maps.size} map(s) of ${regions.joinToString(", ")} " +
            "from ${decompDir.name}, ${matrices.size} matrices, " +
            "${chunks.size} land data chunks, headers " +
            "${headers.values.min()}..${headers.values.max()}")
    return ParsedRegion(
        maps = maps,
        terrainChunks = chunks.values.sortedBy { it.name },
        terrainMatrices = matrices,
        tileBehaviors = tileBehaviors,
        terrainPackage = "$GENERATED_PACKAGE.$PORTED_PACKAGE.terrain",
        marts = readMarts(),
    )
  }

  /**
   * Both of the source cartridge's mart tables, out of its own `scrcmd_mart.c`.
   *
   * The ordinary mart is not a per-shop list in either game: `ScrCmd_MartBuy` throws its operand
   * away, counts the badges and walks one nineteen-row table, keeping every row at or under the
   * tier that count buys. This game's `ScrCmd_PokeMartCommon` is the same routine over its own copy
   * of the same table. The numbered shops are an array of plain lists, and those two games' arrays
   * are different shops at the same indices, which is why the source's has to be carried.
   *
   * Read as text because that is what the decomp is: three declarations whose shapes are fixed by
   * the assembler that wrote them.
   */
  private fun readMarts(): ParsedMarts {
    val src = File(decompDir, MART_SOURCE).readText()
    val items =
        Regex("""#define\s+(ITEM_\w+)\s+(\d+)""")
            .findAll(File(decompDir, ITEM_IDS).readText())
            .associate { it.groupValues[1] to it.groupValues[2].toInt() }
    fun itemOf(name: String): Int =
        items[name] ?: error("$MART_SOURCE names $name, which $ITEM_IDS does not define")

    val commonBody =
        Regex(
                """BadgeMartItems\s+$MART_COMMON_TABLE\[\]\s*=\s*\{(.*?)}\s*;""",
                RegexOption.DOT_MATCHES_ALL)
            .find(src)
            ?.groupValues
            ?.get(1) ?: error("$MART_SOURCE has no $MART_COMMON_TABLE")
    val commonTiers =
        Regex("""\{\s*(ITEM_\w+)\s*,\s*(\d+)\s*}""").findAll(commonBody).map {
          itemOf(it.groupValues[1]) to it.groupValues[2].toInt()
        }
    // Every `const u16 name[] = { ITEM_..., 0xFFFF };` in the file, so the pointer array below can
    // be resolved by name. The terminator is the list's end and not one of its rows.
    val lists =
        Regex("""const\s+u16\s+(\w+)\[\]\s*=\s*\{(.*?)}\s*;""", RegexOption.DOT_MATCHES_ALL)
            .findAll(src)
            .associate { m ->
              m.groupValues[1] to
                  Regex("""ITEM_\w+""").findAll(m.groupValues[2]).map { itemOf(it.value) }.toList()
            }
    val order =
        Regex(
                """const\s+u16\s+\*$MART_SPECIAL_TABLE\[\]\s*=\s*\{(.*?)}\s*;""",
                RegexOption.DOT_MATCHES_ALL)
            .find(src)
            ?.groupValues
            ?.get(1) ?: error("$MART_SOURCE has no $MART_SPECIAL_TABLE")
    val specialties =
        Regex("""\b(_\w+)\b""").findAll(order).map { m ->
          lists[m.groupValues[1]]
              ?: error("$MART_SPECIAL_TABLE names ${m.groupValues[1]}, which is not a list here")
        }
    return ParsedMarts(commonTiers.toList(), specialties.toList())
  }

  /**
   * Which script label puts a shelf up, and which shelf.
   *
   * A clerk is a script that reaches `std_pokemart` or `std_special_mart`, with the shop it wants
   * in VAR_SPECIAL_x8004 a line earlier. Forty-six of the forty-seven in the cartridge reach it
   * straight down their own entry; the last (Goldenrod's basement) is behind one jump, so the walk
   * follows a label it is sent to rather than stopping at the end of a block.
   *
   * The answer is the shelf index [NpcDef.martShelf] uses: 0 for the ordinary mart, the numbered
   * shop plus one for the rest.
   */
  private fun readMartScripts(): Map<String, Int> {
    val dir = File(decompDir, FIELD_SCRIPTS)
    if (!dir.isDirectory) return emptyMap()
    val out = mutableMapOf<String, Int>()
    for (file in dir.listFiles().orEmpty().filter { it.name.endsWith(".s") }) {
      val blocks = mutableMapOf<String, MutableList<String>>()
      var current: MutableList<String>? = null
      for (raw in file.readLines()) {
        val line = raw.trim()
        val label = LABEL.matchEntire(line)
        if (label != null) {
          current = blocks.getOrPut(label.groupValues[1]) { mutableListOf() }
        } else if (line.isNotEmpty()) {
          current?.add(line)
        }
      }
      for (entry in blocks.keys.filter { it.startsWith("scr_seq") }) {
        walkForMart(entry, blocks)?.let { out[entry] = it }
      }
    }
    return out
  }

  private fun walkForMart(entry: String, blocks: Map<String, List<String>>): Int? {
    val seen = mutableSetOf<String>()
    var shop = 0
    var at: String? = entry
    while (at != null && seen.add(at) && seen.size <= MART_WALK_CAP) {
      var next: String? = null
      for (line in blocks[at].orEmpty()) {
        SHOP_VAR.matchEntire(line)?.let { shop = it.groupValues[1].toInt() }
        when {
          line == "CallStd std_pokemart" -> return 0
          line == "CallStd std_special_mart" -> return shop + 1
        }
        if (next == null) next = JUMP.matchEntire(line)?.groupValues?.get(1)
      }
      at = next
    }
    return null
  }

  /**
   * The region's outdoor maps as one plane, cut out of the matrix they share.
   *
   * The rectangle is measured over the maps this region carries and NOT over `everywhere`, the sea
   * that fills the gaps between them: its cells run the whole width of both regions, so counting
   * them would take in Kanto as well. Its cells inside the rectangle still cross, which is what
   * makes the water between two roads water rather than a hole — and a hole is what a cell owned by
   * a map outside the region becomes, deliberately: there is nothing behind it to stand on.
   */
  private fun cutRegion(
      region: String,
      matrix: Matrix,
      outdoor: List<MapRow>,
      headers: Map<Int, Int>,
      land: List<ByteArray>,
      translation: IntArray,
      chunks: MutableMap<String, ParsedTerrainChunk>,
  ): ParsedTerrainMatrix {
    val owners = outdoor.map { it.header }.toSet()
    val edge = owners - HEADER_EVERYWHERE
    val grid = requireNotNull(matrix.headers) { "the shared matrix carries no header grid" }
    val cells =
        (0 until matrix.cols * matrix.rows).filter {
          grid[it] in edge && matrix.land[it] != EMPTY_CELL
        }
    require(cells.isNotEmpty()) { "no map of $region owns a cell of the shared matrix" }
    val x0 = cells.minOf { it % matrix.cols }
    val x1 = cells.maxOf { it % matrix.cols }
    val y0 = cells.minOf { it / matrix.cols }
    val y1 = cells.maxOf { it / matrix.cols }
    // The porter subtracts this same origin from every event coordinate, so a
    // door's tile is spoken in the cut's frame on both sides of the wire.
    cutOrigins[region] = (x0 * CHUNK_SIDE) to (y0 * CHUNK_SIDE)

    val names = mutableListOf<String?>()
    val altitudes = mutableListOf<Int>()
    val owned = mutableListOf<Int>()
    for (y in y0..y1) {
      for (x in x0..x1) {
        val i = y * matrix.cols + x
        val landId = matrix.land[i]
        if (landId == EMPTY_CELL || grid[i] !in owners) {
          names += null
          altitudes += 0
          owned += 0
          continue
        }
        names += chunkFor(landId, land, translation, chunks)
        altitudes += matrix.altitudes[i]
        owned += headers.getValue(grid[i])
      }
    }
    return ParsedTerrainMatrix(
        name = region.uppercase(),
        cols = x1 - x0 + 1,
        rows = y1 - y0 + 1,
        chunkSide = CHUNK_SIDE,
        chunks = names,
        altitudes = altitudes,
        headers = owned,
        hasGrass = names.any { it != null && chunks[it]?.hasGrass == true },
    )
  }

  /** A matrix that belongs to one map: every cell is its, and there is nothing to cut. */
  private fun carryWhole(
      name: String,
      matrix: Matrix,
      land: List<ByteArray>,
      translation: IntArray,
      chunks: MutableMap<String, ParsedTerrainChunk>,
  ): ParsedTerrainMatrix {
    val cells =
        (0 until matrix.cols * matrix.rows).map {
          if (matrix.land[it] == EMPTY_CELL) null
          else chunkFor(matrix.land[it], land, translation, chunks)
        }
    return ParsedTerrainMatrix(
        name = name.uppercase(),
        cols = matrix.cols,
        rows = matrix.rows,
        chunkSide = CHUNK_SIDE,
        chunks = cells,
        altitudes = (0 until matrix.cols * matrix.rows).map { matrix.altitudes[it] },
        // NO header grid, and that is what a matrix of one map means. On the shared one the grid
        // is what `MovementService.changedZone` reads to swap the map under a player who walks
        // from one onto the next; a room has nothing to walk onto.
        headers = emptyList(),
        hasGrass = cells.any { it != null && chunks[it]?.hasGrass == true },
    )
  }

  /** The plane of one land data member, named for the member so two maps sharing it share one. */
  private fun chunkFor(
      landId: Int,
      land: List<ByteArray>,
      translation: IntArray,
      chunks: MutableMap<String, ParsedTerrainChunk>,
  ): String {
    val name = "LAND_$landId"
    chunks.getOrPut(name) {
      ParsedTerrainChunk(
          name, encodePlane(land[landId], translation), planeHasGrass(land[landId], translation))
    }
    return name
  }

  /**
   * One ported map, as the wire addresses it.
   *
   * A ported map answers on the region the ENGINE draws rather than the one it came from: the
   * header id is a Platinum header, the client resolves it through `mmo_id_map_header_from_server`,
   * and region 3 is the only one that reaches that path. What the server needs beyond the address
   * is the walkable surface; the geometry, the textures and the collision are already in the
   * client's own archives, and the scripts crossed with neither.
   */
  private fun buildMap(
      row: MapRow,
      header: Int,
      matrix: ParsedTerrainMatrix,
      encounters: List<ParsedEncounterTable>,
      warps: List<ParsedWarp>,
      npcs: List<ParsedNpc>,
  ): ParsedMap =
      ParsedMap(
          // Only a cave map is asked, and a cave map never shares its matrix with anything but
          // another floor of the same cave -- so the matrix's answer is this map's.
          hasGrass = matrix.hasGrass,
          regionName = row.region,
          sourceName = row.name,
          groupName = "bank${header shr 8}",
          mapId = row.name.uppercase(),
          region = regionId,
          bank = header shr 8,
          index = header and 0xFF,
          width = matrix.cols * matrix.chunkSide,
          height = matrix.rows * matrix.chunkSide,
          paletteIdx1 = 0,
          paletteIdx2 = 0,
          musicId = 0,
          mapsecId = 0,
          borderTiles = emptyList(),
          blockData = "",
          behaviorData = "",
          encounters = encounters,
          encounterForms = null,
          lighting = "Lighting.REGULAR",
          weather = "Weather.REGULAR_WEATHER",
          mapType = MAP_TYPES.getValue(row.kind),
          encounterType = "EncounterType.RANDOM",
          connections = emptyList(),
          warps = warps,
          visibleNpcs = npcs,
          bgEvents = emptyList(),
          onTransitionScript = "",
          healLocation = null,
          onFrameScripts = emptyList(),
          coordScripts = emptyList(),
          terrainRef = "$GENERATED_PACKAGE.$PORTED_PACKAGE.terrain.${matrix.name.uppercase()}",
      )

  /**
   * One land data member's attribute plane, as the destination game would store it.
   *
   * HeartGold's header carries one more word than this game's, and behind it sits a fifth section
   * the destination has no place for — so the plane begins at 0x14 plus that section's size, not at
   * 0x14. A word is a behaviour byte, seven bits nothing in the destination reads, and the
   * collision bit.
   */
  /**
   * Whether this plane holds a tall-grass tile, which is how a cave that is really a forest is told
   * from a cave.
   *
   * A cave rolls its land table on every walkable tile. The source cartridge marks Viridian Forest,
   * all twelve Safari Zone areas and Mount Silver's upper mountainside as caves, and they are full
   * of grass -- so rolling everywhere on those meets a Pokemon on the path. Measured over the 116
   * ported cave maps: 101 hold no grass tile at all, 15 do, and not one true cave has a stray one.
   * The four matrices shared by more than one cave map are shared only with other cave maps, so
   * asking this of a whole matrix is exact.
   */
  private fun planeHasGrass(member: ByteArray, translation: IntArray): Boolean {
    val src = ByteBuffer.wrap(member).order(ByteOrder.LITTLE_ENDIAN)
    val plane = HG_LAND_HEADER + (src.getShort(HG_FIFTH_SIZE).toInt() and 0xFFFF)
    for (i in 0 until TERRAIN_SIZE step 2) {
      val behavior = translation[src.getShort(plane + i).toInt() and 0xFF]
      if (behavior < 0) continue
      val name = tileBehaviors.getOrNull(behavior) ?: continue
      if (name.endsWith("TALL_GRASS") || name.endsWith("LONG_GRASS")) {
        return true
      }
    }
    return false
  }

  private fun encodePlane(member: ByteArray, translation: IntArray): String {
    val src = ByteBuffer.wrap(member).order(ByteOrder.LITTLE_ENDIAN)
    require(src.getInt(0) == TERRAIN_SIZE) {
      "a land data member's attribute plane is ${src.getInt(0)} bytes, not $TERRAIN_SIZE"
    }
    // The fifth section comes FIRST, so the plane begins behind it. On the 446 of
    // 676 members with no fifth section that is 0x14 and this is the same read;
    // on the other 230 it is what the map's own events say — see the two counts
    // in mmo/MAPFORMATS.md.
    val plane = HG_LAND_HEADER + (src.getShort(HG_FIFTH_SIZE).toInt() and 0xFFFF)
    val out = ByteArray(TERRAIN_SIZE)
    for (i in 0 until TERRAIN_SIZE step 2) {
      val raw = src.getShort(plane + i).toInt() and 0xFFFF
      val behavior = translation[raw and 0xFF]
      require(behavior >= 0) {
        "terrain byte 0x${(raw and 0xFF).toString(16)} has no row in ${File(mmoDir, TERRAIN_MAP)}"
      }
      val word = ((raw and COLLISION_BIT) or behavior) and CARRIED_BITS
      out[i] = word.toByte()
      out[i + 1] = (word shr 8).toByte()
    }
    return Base64.getEncoder().encodeToString(out)
  }

  private class Matrix(
      val cols: Int,
      val rows: Int,
      /** Null on a matrix that belongs to one map, where every cell is that map's. */
      val headers: IntArray?,
      val altitudes: IntArray,
      val land: IntArray,
  )

  /**
   * One matrix. Both games read this container with the same routine: two byte counts, two flags
   * saying whether the header and altitude grids are present, a name, then the grids.
   *
   * The header grid is optional and its absence is the difference between the two kinds of map. The
   * overworld carries one because eighty-odd maps share it and a cell has to say whose it is; a
   * matrix that belongs to one map carries none, and every cell of it is that map's.
   */
  private fun readMatrix(file: File): Matrix {
    require(file.isFile) { "no ${file.path} — the ported map's cells cannot be found without it" }
    val b = ByteBuffer.wrap(file.readBytes()).order(ByteOrder.LITTLE_ENDIAN)
    val cols = b[0].toInt() and 0xFF
    val rows = b[1].toInt() and 0xFF
    val hasHeaders = b[2].toInt() != 0
    val hasAltitudes = b[3].toInt() != 0
    var p = 5 + (b[4].toInt() and 0xFF)
    val n = cols * rows
    val headers = IntArray(n)
    if (hasHeaders) {
      for (i in 0 until n) headers[i] = b.getShort(p + i * 2).toInt() and 0xFFFF
      p += n * 2
    }
    val altitudes = IntArray(n)
    if (hasAltitudes) {
      for (i in 0 until n) altitudes[i] = b[p + i].toInt() and 0xFF
      p += n
    }
    val land = IntArray(n) { b.getShort(p + it * 2).toInt() and 0xFFFF }
    return Matrix(cols, rows, if (hasHeaders) headers else null, altitudes, land)
  }

  /** The file one of HeartGold's matrices is committed under, by its number. */
  private fun matrixFile(id: Int): File {
    val dir = File(decompDir, MAP_MATRIX_DIR)
    val prefix = "map_matrix_%04d".format(id)
    val hit =
        dir.listFiles()?.firstOrNull { it.name.startsWith(prefix) && it.name.endsWith(".bin") }
    require(hit != null) { "no $prefix*.bin under ${dir.path}" }
    return hit
  }

  /** One mmo/MAPS row, in the columns a region port reads. */
  private class MapRow(
      val name: String,
      val header: Int,
      val matrix: Int,
      /** The map's zone_event member, which is where its doors are written. */
      val events: Int,
      /** The map's entry in the source game's encounter data, or null for none. */
      val enc: String?,
      val kind: String,
      val region: String,
  )

  /** One door of the source's own events, still in source-global coordinates. */
  private class SourceWarp(val x: Int, val z: Int, val destId: Int, val anchor: Int)

  /**
   * Every ported map's doors, off the decomp's zone_event JSON. The events member number is a
   * column of mmo/MAPS; the file that holds it is `NNN_<name>.json` in the decomp. A door whose
   * destination is not in the ported set stays unspoken -- the porter parks the same doors.
   */
  private fun readSourceWarps(rows: List<MapRow>): Map<Int, List<SourceWarp>> {
    val dir = File(decompDir, ZONE_EVENTS)
    if (!dir.isDirectory) {
      println("[maps] ported: no ${dir.path}, so no door is spoken server-side")
      return emptyMap()
    }
    val mapIds =
        Regex("""#define\s+MAP_(\w+)\s+(\d+)""")
            .findAll(File(decompDir, MAP_IDS).readText())
            .associate { it.groupValues[1] to it.groupValues[2].toInt() }
    val files =
        dir.listFiles()
            .orEmpty()
            .filter { it.name.endsWith(".json") }
            .associateBy { it.name.substringBefore('_') }
    val out = mutableMapOf<Int, List<SourceWarp>>()
    for (row in rows) {
      val file = files["%03d".format(row.events)] ?: continue
      val root = Json.parseToJsonElement(file.readText()).jsonObject
      out[row.header] =
          root["warps"]?.jsonArray.orEmpty().mapNotNull { element ->
            val warp = element.jsonObject
            val dest = warp["header"]?.jsonPrimitive?.contentOrNull ?: return@mapNotNull null
            val id = mapIds[dest.removePrefix("MAP_")] ?: return@mapNotNull null
            SourceWarp(
                x = warp["x"]?.jsonPrimitive?.intOrNull ?: return@mapNotNull null,
                z = warp["z"]?.jsonPrimitive?.intOrNull ?: return@mapNotNull null,
                destId = id,
                anchor = warp["anchor"]?.jsonPrimitive?.intOrNull ?: 0,
            )
          }
    }
    return out
  }

  /**
   * Every ported map's TRAINERS, off the same zone_event json the doors come from.
   *
   * A person's script is written as text there, and a trainer's says so by name:
   * `std_trainer(TRAINER_BUG_CATCHER_ROB)` is the shared routine every sight battle calls and the
   * constant inside it is the id in the cartridge's own trainer table -- which is the id the
   * registry keys under [Region.JOHTO], because both regions this cartridge shipped are one table
   * in it.
   *
   * Only trainers cross. An ordinary person on a ported map is drawn and spoken to by the CLIENT,
   * out of the map's own carried events and its own folded script, and a second copy of them here
   * would be a person the server thinks is somewhere the client never drew. A trainer is different
   * because the client cannot fight one: those scripts land in this game's battle banks and are
   * refused (`platrevamp_boot.c`), so the fight is the server's or it is nobody's.
   *
   * A person the source's own story hides is left out for the same reason the porter leaves them
   * out: their scene is not one a visitor arrives in the middle of.
   */
  private fun readSourceTrainers(
      rows: List<MapRow>,
      marts: Map<String, Int>,
  ): Map<Int, List<ParsedNpc>> {
    val dir = File(decompDir, ZONE_EVENTS)
    if (!dir.isDirectory) return emptyMap()
    val trainerIds =
        Regex("""#define\s+(TRAINER_\w+)\s+(\d+)""")
            .findAll(File(decompDir, TRAINER_IDS).readText())
            .associate { it.groupValues[1] to it.groupValues[2].toInt() }
    val files =
        dir.listFiles()
            .orEmpty()
            .filter { it.name.endsWith(".json") }
            .associateBy { it.name.substringBefore('_') }
    val out = mutableMapOf<Int, List<ParsedNpc>>()
    for (row in rows) {
      val file = files["%03d".format(row.events)] ?: continue
      val root = Json.parseToJsonElement(file.readText()).jsonObject
      val (ox, oy) = originOf(row)
      out[row.header] =
          root["objects"]?.jsonArray.orEmpty().mapIndexedNotNull { index, element ->
            val obj = element.jsonObject
            val script = obj["scriptId"]?.jsonPrimitive?.contentOrNull.orEmpty()
            val trainer = TRAINER_SCRIPT.find(script)?.groupValues?.get(1)
            val id = trainer?.let { trainerIds[it] } ?: 0
            // The two kinds of person the server has to know about on a ported map: one it fights
            // for, and one it sells for. Everybody else is the client's, drawn and spoken by the
            // package, and putting them here would be a row that answers nothing.
            // An object names its script as the assembler wrote it: `_EV_<label> + 1`, the
            // entry's address in the table plus the one-based numbering scripts are called by.
            val label = SCRIPT_LABEL.find(script)?.groupValues?.get(1)
            val shelf = if (id == 0) label?.let { marts[it] } ?: -1 else -1
            if (id == 0 && shelf < 0) return@mapIndexedNotNull null
            val flag = obj["eventFlag"]?.jsonPrimitive?.contentOrNull.orEmpty()
            if (flag.isNotEmpty() && flag != "FLAG_NOTHING") return@mapIndexedNotNull null
            ParsedNpc(
                entityIdx = index,
                // NOT a sprite of this game's. The client draws a ported map's people from the
                // package's own carried art, and the source's sprite ids are its own namespace, so
                // putting one here would be a foreign number in a field that means something else.
                // -1 says the server draws nobody, which is what it does on these maps.
                graphicsId = -1,
                x = (obj["x"]?.jsonPrimitive?.intOrNull ?: return@mapIndexedNotNull null) - ox,
                y = (obj["z"]?.jsonPrimitive?.intOrNull ?: return@mapIndexedNotNull null) - oy,
                elevation = 0,
                // The source's own movement id rides in `rawMovementId`; what a trainer DOES
                // before the fight is the client's business, and the server only needs to know
                // where they stand and how far they see.
                movementType = "MovementType.NONE",
                movementRangeX = 0,
                movementRangeY = 0,
                trainerType = obj["type"]?.jsonPrimitive?.intOrNull ?: 0,
                facing =
                    FACING.getOrElse(obj["facingDirection"]?.jsonPrimitive?.intOrNull ?: 0) {
                      "Direction.DOWN"
                    },
                script = "",
                hideFlag = "",
                // A trainer's first data word is how far they see. A clerk's is not, so nobody
                // is challenged from behind a counter.
                sightRange = if (id == 0) 0 else obj["param0"]?.jsonPrimitive?.intOrNull ?: 0,
                trainerId = id,
                martShelf = shelf,
            )
          }
    }
    return out
  }

  /** A map's frame: the shared cut subtracts its region's origin, an interior is its own. */
  private fun originOf(row: MapRow): Pair<Int, Int> =
      if (row.matrix == SHARED_MATRIX) cutOrigins.getValue(row.region) else 0 to 0

  /**
   * A row's doors in the destination's own terms: the tile in the cut's frame, the target as the
   * ported header's wire address, and the landing as the destination's anchored door -- the same
   * resolution the engine makes when it takes the door client-side, so the server's record of a
   * local warp and the client's landing agree tile for tile.
   */
  private fun portWarps(
      row: MapRow,
      sources: Map<Int, List<SourceWarp>>,
      byHeader: Map<Int, MapRow>,
  ): List<ParsedWarp> {
    val (ox, oy) = originOf(row)
    return sources[row.header].orEmpty().mapNotNull { warp ->
      val destRow = byHeader[warp.destId] ?: return@mapNotNull null
      val destWarps = sources[warp.destId].orEmpty()
      if (destWarps.isEmpty()) return@mapNotNull null
      val anchor = destWarps.getOrElse(warp.anchor) { destWarps[0] }
      val (dx, dy) = originOf(destRow)
      val target = headerBase + warp.destId
      ParsedWarp(
          x = warp.x - ox,
          y = warp.z - oy,
          elevation = 0,
          targetRegion = regionId,
          targetBank = target shr 8,
          targetMap = target and 0xFF,
          targetX = anchor.x - dx,
          targetY = anchor.z - dy,
          targetElevation = 0,
      )
    }
  }

  /** Every row of mmo/MAPS, which is generated from the same decomp. */
  private fun readMapRows(): List<MapRow> {
    val file = File(mmoDir, MAPS)
    require(file.isFile) { "no ${file.path}; run mmo/tools/gen_maps.py" }
    // Split rather than matched: a row is fourteen fields and a place name with
    // spaces in it, and a regular expression for that is one somebody has to
    // recount every time a column is added.
    val rows =
        file
            .readLines()
            .map { it.trim().split(SPACES, limit = COLUMNS + 1) }
            .filter { it.size > COLUMNS && it[0] == "hg" }
            .map {
              MapRow(
                  name = it[1],
                  header = it[2].toInt(),
                  matrix = it[4].toInt(),
                  events = it[5].toInt(),
                  enc = it[8].takeIf { e -> e != "-" },
                  kind = it[9],
                  region = it[10],
              )
            }
    require(rows.isNotEmpty()) {
      "${file.path} has no rows in the fourteen-column shape; run mmo/tools/gen_maps.py"
    }
    return rows
  }

  /**
   * The wild monsters of every map that meets any, out of the source game's own encounter data.
   *
   * `files/fielddata/encountdata/gs_enc_data.json` is committed in that decompilation as TEXT
   * rather than as an archive, so this needs no cartridge and no reader: it is the same file the
   * source game's own build assembles its `g_enc_data.narc` from. A map joins to an entry by the
   * code its header names (`.wildEncounterBank = ENCDATA_R29` -> `"map": "R29"`), which `mmo/MAPS`
   * carries; the 405 headers that say `ENCDATA_NA` meet nothing and have no entry.
   *
   * THE ENCOUNTER IS THE SERVER'S, which is why this is here and not in the porter.
   * `EncounterService.onStep` rolls it against these tables and the ported map header keeps
   * `wildEncountersArchiveID = 0xFFFF`, so the engine never rolls one of its own -- two opinions
   * about what a step met is worse than either.
   *
   * WHAT CROSSES. Grass, with its morning table as authored and the day and night species carried
   * as the swaps this model already has for Sinnoh's; surfing; Rock Smash; and the three rods, each
   * with its own slot weights, which are the same fixed Gen 4 weights in both games.
   *
   * WHAT DOES NOT. The swarm and the second-cartridge pairs. Both are single species or pairs in
   * this file with nothing here saying WHICH SLOTS the source game writes them over -- Platinum's
   * are read out of its own `WildEncounters_TryWildEncounter`, and the equivalent has not been read
   * here. They are also variants the server applies to nobody: they need per-day and per-player
   * state that lives nowhere yet. Left out and said so rather than written into a slot somebody
   * guessed.
   */
  private fun readEncounters(): Map<String?, List<ParsedEncounterTable>> {
    val file = File(decompDir, ENCOUNTERS)
    if (!file.isFile) {
      println("[maps] ported: no ${file.path}, so nothing is met in either region")
      return emptyMap()
    }
    val species = readSpecies()
    val out = mutableMapOf<String?, List<ParsedEncounterTable>>()
    val root = Json.parseToJsonElement(file.readText()).jsonObject
    for (element in root["encounters"]?.jsonArray.orEmpty()) {
      val obj = element.jsonObject
      val code = obj["map"]?.jsonPrimitive?.contentOrNull ?: continue
      val tables = mutableListOf<ParsedEncounterTable>()
      landTable(obj, species)?.let { tables += it }
      rangeTable(obj["surf"], species, "EncounterMethod.WATER", WATER_WEIGHTS)?.let { tables += it }
      rangeTable(obj["rock_smash"], species, "EncounterMethod.ROCK_SMASH", ROD_WEIGHTS)?.let {
        tables += it
      }
      val fishing = obj["fishing"]?.jsonObject
      rangeTable(fishing?.get("old_rod"), species, "EncounterMethod.OLD_ROD", WATER_WEIGHTS)?.let {
        tables += it
      }
      rangeTable(fishing?.get("good_rod"), species, "EncounterMethod.GOOD_ROD", ROD_WEIGHTS)?.let {
        tables += it
      }
      rangeTable(fishing?.get("super_rod"), species, "EncounterMethod.SUPER_ROD", ROD_WEIGHTS)
          ?.let { tables += it }
      if (tables.isNotEmpty()) out[code] = tables
    }
    println("[maps] ported: ${out.size} encounter entries, ${out.values.sumOf { it.size }} tables")
    return out
  }

  /**
   * Grass, and the two swaps that make it a different table after dawn.
   *
   * Every slot of this file carries three species -- morning, day and night -- where Platinum's
   * carries one and a pair of overrides. So the morning species are the table and the other two are
   * swaps over whichever slots actually differ, which is the same model arriving from the other
   * side.
   */
  /**
   * One side of a version-exclusive slot.
   *
   * Some slots carry `{"HEARTGOLD": ..., "SOULSILVER": ...}` where the two cartridges differ, for
   * the species and for the level alike. A server holds ONE table for everyone and cannot hold
   * both, and the package it describes may have been filled from either image -- so this takes
   * HeartGold's and that is a substitution rather than a port, recorded in mmo/MAPFORMATS.md beside
   * the lighting one. Anything without the split is returned untouched.
   */
  private fun oneVersion(element: kotlinx.serialization.json.JsonElement?) =
      if (element is JsonObject && VERSION in element) element[VERSION] else element

  private fun landTable(obj: JsonObject, species: Map<String, Int>): ParsedEncounterTable? {
    val land = obj["land"]?.jsonObject ?: return null
    val rate = land["rate"]?.jsonPrimitive?.intOrNull ?: 0
    if (rate == 0) return null
    val mons = land["mons"]?.jsonArray.orEmpty().map { it.jsonObject }
    // A slot's species is three names -- morning, day, night -- on a map whose
    // grass changes with the hour, and ONE name on a map whose does not. Both
    // shapes are in this file and the one-name form is the same species at
    // every hour rather than a slot with no night.
    fun speciesAt(index: Int, whenOf: String): Int? {
      val at = oneVersion(mons.getOrNull(index)?.get("species")) ?: return null
      val name =
          when (at) {
            is JsonObject -> oneVersion(at[whenOf])?.jsonPrimitive?.contentOrNull
            is JsonPrimitive -> at.contentOrNull
            else -> null
          } ?: return null
      return species[name] ?: error("unknown species $name in ${obj["map"]}")
    }
    // A level is one number on most slots and a {min, max} on some. Both are
    // in this file and the one-number form is a slot whose range is a point.
    fun levelsAt(index: Int): Pair<Int, Int>? {
      val at = oneVersion(mons.getOrNull(index)?.get("level")) ?: return null
      return when (at) {
        is JsonPrimitive -> at.intOrNull?.let { it to it }
        is JsonObject ->
            (oneVersion(at["min"])?.jsonPrimitive?.intOrNull ?: 0) to
                (oneVersion(at["max"])?.jsonPrimitive?.intOrNull ?: 0)
        else -> null
      }
    }
    val slots =
        mons.indices.mapNotNull { i ->
          val id = speciesAt(i, "morn") ?: return@mapNotNull null
          val (lo, hi) = levelsAt(i) ?: return@mapNotNull null
          val weight = LAND_WEIGHTS.getOrNull(i) ?: return@mapNotNull null
          if (id == 0) null else ParsedEncounterSlot(id, lo, hi, weight)
        }
    if (slots.isEmpty()) return null
    val overrides =
        listOf("day" to "EncounterVariant.DAY", "nite" to "EncounterVariant.NIGHT").mapNotNull {
            (key, variant) ->
          val moved =
              mons.indices.filter { i ->
                val a = speciesAt(i, "morn")
                val b = speciesAt(i, key)
                a != null && b != null && a != b
              }
          if (moved.isEmpty()) null
          else ParsedEncounterOverride(variant, moved, moved.map { i -> speciesAt(i, key) ?: 0 })
        }
    return ParsedEncounterTable("EncounterMethod.LAND", rate, slots, overrides)
  }

  /** Surf, Rock Smash and a rod: a rate, and slots that name a level range. */
  private fun rangeTable(
      element: kotlinx.serialization.json.JsonElement?,
      species: Map<String, Int>,
      method: String,
      weights: List<Int>,
  ): ParsedEncounterTable? {
    val obj = element?.jsonObject ?: return null
    val rate = obj["rate"]?.jsonPrimitive?.intOrNull ?: 0
    if (rate == 0) return null
    val slots =
        obj["mons"]?.jsonArray.orEmpty().mapIndexedNotNull { index, mon ->
          val entry = mon.jsonObject
          // Surfing carries the same two shapes grass does: one species, or
          // three that change with the hour. A rod's table has no hour, and
          // where one of these does the morning name is the table's -- the
          // swaps this model has are the grass table's own.
          val at = oneVersion(entry["species"]) ?: return@mapIndexedNotNull null
          val name =
              when (at) {
                is JsonObject -> oneVersion(at["morn"])?.jsonPrimitive?.contentOrNull
                is JsonPrimitive -> at.contentOrNull
                else -> null
              } ?: return@mapIndexedNotNull null
          val id = species[name] ?: error("unknown species $name")
          val level = oneVersion(entry["level"])
          val weight = weights.getOrNull(index) ?: return@mapIndexedNotNull null
          val lo: Int
          val hi: Int
          when (level) {
            is JsonPrimitive -> {
              lo = level.intOrNull ?: 0
              hi = lo
            }
            is JsonObject -> {
              lo = oneVersion(level["min"])?.jsonPrimitive?.intOrNull ?: 0
              hi = oneVersion(level["max"])?.jsonPrimitive?.intOrNull ?: 0
            }
            else -> return@mapIndexedNotNull null
          }
          if (id == 0) null
          else ParsedEncounterSlot(speciesId = id, minLevel = lo, maxLevel = hi, weight = weight)
        }
    return if (slots.isEmpty()) null else ParsedEncounterTable(method, rate, slots)
  }

  /**
   * `SPECIES_PIDGEY -> 16`, out of the source game's own constants.
   *
   * The source game's names are read against the source game's numbers, which is right by
   * construction for reading its data; that the destination agrees about them is a separate claim
   * and `mmo/tests/mapformat_test.sh` is where it is checked, over both trees' headers.
   */
  private fun readSpecies(): Map<String, Int> {
    val file = File(decompDir, SPECIES)
    require(file.isFile) { "no ${file.path}; the encounter species have no numbers without it" }
    return SPECIES_ROW.findAll(file.readText()).associate {
      it.groupValues[1] to it.groupValues[2].toInt()
    }
  }

  /** `<source byte> -> <byte to write>`, or -1 where the table has no row. */
  private fun readTranslation(): IntArray {
    val file = File(mmoDir, TERRAIN_MAP)
    require(file.isFile) { "no ${file.path}; run mmo/tools/gen_terrain_map.py" }
    val out = IntArray(256) { -1 }
    var rows = 0
    for (line in file.readLines()) {
      val m = TERRAIN_ROW.find(line) ?: continue
      out[m.groupValues[1].toInt(16)] = m.groupValues[2].toInt(16)
      rows++
    }
    require(rows >= 200) { "${file.path} has only $rows rows; it is not the generated table" }
    return out
  }

  /**
   * Just enough of a NARC to take the members out of one.
   *
   * `BTAF` is a count and a start/end pair per member, both relative to the byte after the `GMIF`
   * block header. The name table between them is what a build tool needs and a reader does not.
   */
  private object Narc {
    fun members(b: ByteArray): List<ByteArray> {
      val buf = ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN)
      require(String(b, 0, 4, Charsets.US_ASCII) == "NARC") { "not a NARC" }
      val headerSize = buf.getShort(12).toInt() and 0xFFFF
      var at = headerSize
      var btaf = -1
      var gmif = -1
      repeat(buf.getShort(14).toInt() and 0xFFFF) {
        when (String(b, at, 4, Charsets.US_ASCII)) {
          "BTAF" -> btaf = at
          "GMIF" -> gmif = at
        }
        at += buf.getInt(at + 4)
      }
      require(btaf >= 0 && gmif >= 0) { "NARC has no BTAF or no GMIF block" }
      val data = gmif + 8
      val count = buf.getShort(btaf + 8).toInt() and 0xFFFF
      return (0 until count).map {
        val start = data + buf.getInt(btaf + 12 + it * 8)
        val end = data + buf.getInt(btaf + 16 + it * 8)
        b.copyOfRange(start, end)
      }
    }
  }

  companion object {
    private const val GENERATED_PACKAGE = "de.fiereu.platrevamp.maps.generated"

    /**
     * One terrain package for every ported region, because the planes are one parse and
     * `MapsRenderer` writes a region's terrain once. The MAPS themselves keep their own region's
     * package, which is what a name in /handbook and /warp is looked up under.
     */
    private const val PORTED_PACKAGE = "ported"

    private const val LAND_DATA = "files/a/0/6/5"
    private const val ENCOUNTERS = "files/fielddata/encountdata/gs_enc_data.json"
    private const val SPECIES = "include/constants/species.h"
    private const val MAP_MATRIX_DIR = "files/fielddata/mapmatrix/map_matrix"
    private const val MAPS = "MAPS"
    private const val TERRAIN_MAP = "TERRAIN_MAP"

    /** Matrix 0 is the one every outdoor map of both regions shares. */
    private const val SHARED_MATRIX = 0

    /** `MAP_HEADER_EVERYWHERE`: the sea between the places, on both sides. */
    private const val HEADER_EVERYWHERE = 0

    /**
     * Which of mmo/MAPS's kind column a port carries, and what this game calls it. The two the
     * porter leaves out — `invalid` and `underground` — are two rows across the whole game and
     * neither is a place; a kind absent here and present there would be a map with a wire address
     * and no walkable surface, which is worse than not carrying it.
     */
    private val MAP_TYPES =
        mapOf(
            "city_town" to "MapType.CITY",
            "route" to "MapType.ROUTE",
            "cave" to "MapType.UNDERGROUND",
            "interior" to "MapType.INSIDE",
        )

    private val PORTED_KINDS = MAP_TYPES.keys

    private const val CHUNK_SIDE = 32
    private const val TERRAIN_SIZE = 0x800
    private const val ZONE_EVENTS = "files/fielddata/eventdata/zone_event"
    private const val MAP_IDS = "include/constants/maps.h"
    private const val TRAINER_IDS = "include/constants/trainers.h"
    private const val ITEM_IDS = "include/constants/items.h"
    private const val MART_SOURCE = "src/scrcmd_mart.c"
    private const val MART_COMMON_TABLE = "_020FBF22"
    private const val MART_SPECIAL_TABLE = "_0210FA3C"
    private const val FIELD_SCRIPTS = "files/fielddata/script/scr_seq"
    private const val MART_WALK_CAP = 64
    private val LABEL = Regex("""(\w+):""")
    private val SCRIPT_LABEL = Regex("""_EV_(scr_seq_\w+)""")
    private val SHOP_VAR = Regex("""SetVar VAR_SPECIAL_x8004, *(\d+)""")
    private val JUMP = Regex("""(?:GoTo|GoToIf\w*|Call|CallIf\w*) +(?:\w+, *)?(_\w+)""")
    private val TRAINER_SCRIPT = Regex("""std_trainer\w*\((TRAINER_\w+)""")
    // The source's facing numbering, which is its movement table's first four: up, down, left,
    // right. A person whose facing is anything else looks down, as this game's own default does.
    private val FACING =
        listOf("Direction.UP", "Direction.DOWN", "Direction.LEFT", "Direction.RIGHT")
    private const val HG_LAND_HEADER = 0x14
    private const val HG_FIFTH_SIZE = 0x12
    private const val COLLISION_BIT = 0x8000
    private const val CARRIED_BITS = 0x80FF
    private const val EMPTY_CELL = 0xFFFF

    /**
     * How many fields a row has before the place name, which has spaces in it: the `hg` tag, name,
     * header, area bank, matrix, events, scripts, msg, enc, kind, region, bgm, battle background.
     */
    private const val COLUMNS = 14
    private val SPACES = Regex("""\s+""")
    private val TERRAIN_ROW = Regex("""^0x([0-9A-F]{2})\s+0x([0-9A-F]{2})\s+(\S+)""")
    private val SPECIES_ROW = Regex("""#define\s+(SPECIES_\w+)\s+(\d+)""")

    /** Which side of a version-exclusive slot a server holds. */
    private const val VERSION = "HEARTGOLD"

    /**
     * The fixed Gen 4 slot weights, the same in both games: a grass table is twelve slots, water
     * and the old rod five, and the other two rods five of their own. They are the game's, not this
     * file's -- a table with more slots than weights loses the tail rather than inventing one.
     */
    private val LAND_WEIGHTS = listOf(20, 20, 10, 10, 10, 10, 5, 5, 4, 4, 1, 1)
    private val WATER_WEIGHTS = listOf(60, 30, 5, 4, 1)
    private val ROD_WEIGHTS = listOf(40, 40, 15, 4, 1)
  }
}
