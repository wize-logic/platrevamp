package de.fiereu.platrevamp.codegen.maps

import gg.jte.ContentType
import gg.jte.TemplateEngine
import gg.jte.output.FileOutput
import gg.jte.resolve.DirectoryCodeResolver
import java.io.File

class MapsRenderer(
    private val templatesDir: File,
    private val outputDir: File,
    private val classCacheDir: File,
    private val registryChunkSize: Int = 100,
) {

  fun render(regions: List<ParsedRegion>) {
    val maps = regions.flatMap { it.maps }
    classCacheDir.mkdirs()
    val engine =
        TemplateEngine.create(
            DirectoryCodeResolver(templatesDir.toPath()),
            classCacheDir.toPath(),
            ContentType.Plain,
        )

    val packageRoot = File(outputDir, BASE_PACKAGE.replace('.', '/'))
    if (packageRoot.exists()) packageRoot.deleteRecursively()

    regions.filter { it.terrainPackage.isNotEmpty() }.forEach(::renderTerrain)
    regions.mapNotNull { it.marts }.forEach(::renderMarts)
    regions.map { it.headbuttLuts }.filter { it.isNotEmpty() }.forEach(::renderHeadbuttLuts)
    regions.filter { it.spawnLocations.isNotEmpty() }.forEach(::renderSpawnLocations)

    val references = mutableListOf<String>()
    for (map in maps) {
      val packageName = packageFor(map)
      val objectName = identifier(map.sourceName)
      references += "$packageName.$objectName"

      val target = File(outputDir, "${packageName.replace('.', '/')}/$objectName.kt")
      target.parentFile.mkdirs()
      FileOutput(target.toPath()).use { out ->
        engine.render(
            "MapDef.jte",
            mapOf("packageName" to packageName, "objectName" to objectName, "map" to map),
            out,
        )
      }
    }

    val chunks = references.sorted().chunked(registryChunkSize)
    val registry = File(outputDir, "${BASE_PACKAGE.replace('.', '/')}/GeneratedMaps.kt")
    registry.parentFile.mkdirs()
    FileOutput(registry.toPath()).use { out ->
      engine.render("MapsRegistry.jte", mapOf("chunks" to chunks), out)
    }
  }

  /**
   * The source cartridge's shelves. Plain data, so it is written rather than templated, and public
   * because the shelf is served from another module: the bag and the money are the server's, so a
   * ported clerk's press is answered there and never by the client's own copy of these lists.
   */
  private fun renderMarts(marts: ParsedMarts) {
    val dir = File(outputDir, MARTS_PACKAGE.replace('.', '/'))
    dir.mkdirs()
    File(dir, "PortedMarts.kt")
        .writeText(
            "package $MARTS_PACKAGE\n\n" +
                "/**\n" +
                " * The mart tables of the cartridge the ported regions came out of.\n" +
                " *\n" +
                " * [COMMON] is the ordinary mart, which is one table for every town: each row is an\n" +
                " * item and the badge tier it first appears at, and the shelf is every row at or\n" +
                " * under the tier the player's badges buy. [SPECIALTIES] are the numbered shops, in\n" +
                " * the source's own order, and a [NpcDef.martShelf] of 1 or more indexes them off by\n" +
                " * one so that -1 can mean the person sells nothing.\n" +
                " */\n" +
                "object PortedMarts {\n" +
                "  val COMMON: List<Pair<Int, Int>> =\n      listOf(\n" +
                marts.commonTiers.joinToString("") { "          ${it.first} to ${it.second},\n" } +
                "      )\n\n" +
                "  val SPECIALTIES: List<List<Int>> =\n      listOf(\n" +
                marts.specialties.joinToString("") {
                  "          listOf(${it.joinToString(", ")}),\n"
                } +
                "      )\n" +
                "}\n")
  }

  /**
   * The cartridge's spawn table, in its own order, so a row's index is the engine's own warp id.
   * Plain data, written rather than templated, and public because the server reads it: a respawn
   * the client reports is this id and a respawn the server seats is looked up by its location.
   */
  private fun renderSpawnLocations(region: ParsedRegion) {
    val dir = File(outputDir, region.spawnPackage.replace('.', '/'))
    dir.mkdirs()
    File(dir, "SpawnLocations.kt")
        .writeText(
            "package ${region.spawnPackage}\n\n" +
                "import de.fiereu.platrevamp.common.HealLocation\n\n" +
                "/**\n" +
                " * The cartridge's `sSpawnLocations[]`, one row per place a white out can land, in the\n" +
                " * engine's own order: the save's black-out warp id is a 1-based index into [ROWS].\n" +
                " * [FLY] is the same table's other half, the tile Fly lands on, by the same id.\n" +
                " */\n" +
                "object SpawnLocations {\n" +
                "  val ROWS: List<HealLocation> =\n      listOf(\n" +
                region.spawnLocations.joinToString("") {
                  "          HealLocation(regionId = ${it.heal.region}.toByte(), " +
                      "bankId = ${it.heal.bank}.toByte(), mapId = ${it.heal.map}.toByte(), " +
                      "x = ${it.heal.x}.toShort(), y = ${it.heal.y}.toShort()),\n"
                } +
                "      )\n\n" +
                "  /** Fly's landing per row: header, x, z. */\n" +
                "  val FLY: List<Triple<Int, Int, Int>> =\n      listOf(\n" +
                region.spawnLocations.joinToString("") {
                  "          Triple(${it.flyHeader}, ${it.flyX}, ${it.flyZ}),\n"
                } +
                "      )\n\n" +
                "  /** Where warp id [id] lands, or null for an id off the table. */\n" +
                "  fun healLocation(id: Int): HealLocation? = ROWS.getOrNull(id - 1)\n\n" +
                "  /** The warp id whose row is [location], or null for a location that is no row. */\n" +
                "  fun idFor(location: HealLocation?): Int? =\n" +
                "      location?.let { ROWS.indexOf(it).takeIf { i -> i >= 0 }?.plus(1) }\n" +
                "}\n")
  }

  private fun renderHeadbuttLuts(luts: Map<Int, List<List<Int>>>) {
    val dir = File(outputDir, MARTS_PACKAGE.replace('.', '/'))
    dir.mkdirs()
    File(dir, "HeadbuttLuts.kt")
        .writeText(
            "package $MARTS_PACKAGE\n\n" +
                "/**\n" +
                " * Which of a map's headbutt trees are rare for a given trainer, out of the source\n" +
                " * cartridge's own lookup tables.\n" +
                " *\n" +
                " * [BY_TREE_COUNT] is keyed by how many regular trees the map has, 1 to 5 with 5\n" +
                " * standing for five or more; a row is the trainer id's last digit and a column the\n" +
                " * tree's index (wrapping at five in the last table). A cell is 0 for the common\n" +
                " * table, 1 for the rare one and -1 for a tree nothing lives in.\n" +
                " */\n" +
                "object HeadbuttLuts {\n" +
                "  val BY_TREE_COUNT: Map<Int, List<List<Int>>> =\n      mapOf(\n" +
                luts.toSortedMap().entries.joinToString("") { (count, rows) ->
                  "          $count to\n              listOf(\n" +
                      rows.joinToString("") {
                        "                  listOf(${it.joinToString(", ")}),\n"
                      } +
                      "              ),\n"
                } +
                "      )\n" +
                "}\n")
  }

  /**
   * The DS terrain, which belongs to the matrix rather than to a map. One file per land data chunk
   * so no single string constant approaches the 64 KiB the class file format allows one, and one
   * per matrix pointing at them; both are plain data, so they are written rather than templated.
   */
  private fun renderTerrain(region: ParsedRegion) {
    val dir = File(outputDir, region.terrainPackage.replace('.', '/'))
    dir.mkdirs()
    val header = "package ${region.terrainPackage}\n\n"

    File(dir, "TileBehaviors.kt")
        .writeText(
            header +
                "import de.fiereu.platrevamp.common.enums.TileBehavior\n\n" +
                "internal val TILE_BEHAVIORS: Array<TileBehavior> =\n    arrayOf(\n" +
                region.tileBehaviors.joinToString("") { "        $it,\n" } +
                "    )\n")

    for (chunk in region.terrainChunks) {
      File(dir, "${chunk.name}.kt")
          .writeText(header + "internal val ${chunk.name} = \"${chunk.encoded}\"\n")
    }

    for (matrix in region.terrainMatrices) {
      val cells =
          matrix.chunks.joinToString("") { if (it == null) "        null,\n" else "        $it,\n" }
      File(dir, "${matrix.name.uppercase()}.kt")
          .writeText(
              header +
                  "import de.fiereu.platrevamp.maps.TerrainPlane\n\n" +
                  "internal val ${matrix.name.uppercase()}: TerrainPlane =\n" +
                  "    TerrainPlane(\n" +
                  "        cols = ${matrix.cols},\n" +
                  "        rows = ${matrix.rows},\n" +
                  "        chunkSide = ${matrix.chunkSide},\n" +
                  "        chunks =\n            listOf(\n" +
                  cells.prependIndent("    ") +
                  "            ),\n" +
                  "        altitudes = listOf(${matrix.altitudes.joinToString(", ")}),\n" +
                  "        headers = listOf(${matrix.headers.joinToString(", ")}),\n" +
                  "        behaviors = TILE_BEHAVIORS,\n" +
                  "    )\n")
    }
  }

  private fun packageFor(map: ParsedMap): String =
      "$BASE_PACKAGE.${identifier(map.regionName)}.${groupSegment(map.groupName)}"

  private fun groupSegment(groupName: String): String {
    val stripped = groupName.removePrefix("gMapGroup_")
    val sanitized = stripped.filter { it.isLetterOrDigit() }.lowercase()
    return sanitized.ifEmpty { "misc" }
  }

  private fun identifier(name: String): String {
    val sanitized = name.map { if (it.isLetterOrDigit() || it == '_') it else '_' }.joinToString("")
    return if (sanitized.firstOrNull()?.isDigit() == true) "_$sanitized" else sanitized
  }

  companion object {
    private const val BASE_PACKAGE = "de.fiereu.platrevamp.maps.generated"
    private const val MARTS_PACKAGE = "$BASE_PACKAGE.ported"
  }
}
