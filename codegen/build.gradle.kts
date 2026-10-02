plugins {
  id("buildsrc.convention.kotlin-jvm")
  id("buildsrc.convention.spotless")
  id("buildsrc.convention.sonarlint")
  id("buildsrc.convention.jte-codegen")
}

dependencies {
  api(project(":common"))
  api(project(":protocols.game"))
  api(libs.dagger)
  "generatorImplementation"(project(":common"))
  "generatorImplementation"(libs.jte)
  "generatorImplementation"(libs.kotlinx.serialization.json)
  testImplementation(sourceSets["generator"].output)
  testImplementation(libs.kotlinx.serialization.json)
  testImplementation(libs.bundles.kotest)
}

// GBA regions sharing the pret map format.
val regionSources =
    mapOf(
        "hoenn" to "pokeemerald",
        "kanto" to "pokefirered",
    )

// DS regions, whose maps are matrices of land data chunks rather than pret's per map layouts, and
// whose trainers, scripts and story flags are not in the same shape either. Only the map generator
// reads these; the rest stay on the GBA sources until each grows its own reader.
val ndsRegionSources =
    mapOf(
        "sinnoh" to "pokeplatinum",
    )

val mapRegionSources = regionSources + ndsRegionSources

// Regions this game did not ship, which reached the CLIENT out of another cartridge. The maps and
// their walkable surface are generated from mmo/data/MAPS and that cartridge's own decompilation:
// without the surface every tile of a ported map is one the server has no record of and therefore
// allows, and without the maps there is no address for a player to be at.
//
// THE HEADER BASE IS HALF A RULE. A ported map answers to `base + i` over its region in source
// header order, and `mmo/tools/portmap.py --header-base` is the other half; move one and the two
// halves disagree about where every map in the region is. 594 is the first free id -- this game's
// own table is 593 entries and 593 is the authored hub's. The wire region is 3, the one the engine
// draws, because a ported map IS a Platinum header and that is the only region id the client
// resolves one through.
val portedMapSource = "pokeheartgold"
val portedRegions = listOf("johto", "kanto")
val portedHeaderBase = 594
val portedRegionId = 3

// Which checkout of a decompilation this build reads, per tree. The DS games are worked on
// outside this repo -- $DECOMP_DIR holds their maintained checkouts, and pokeplatinum's is the
// same tree the client's engine port lives in -- and every one of them is also
// vendored under decomp/pokediamond. So: the maintained checkout when there is one, the vendored
// copy when there is not. The rule
// is mmo/tools/decomp_dir.sh; it is spelled a second time here because Gradle cannot shell out at
// configuration time without losing the configuration cache. `printDecompTrees` prints what it
// picked, because an unprinted tree is how one checkout's measurement became a claim about
// another (mmo/data/DATA_SOURCES).
val decompRoot =
    providers
        .environmentVariable("DECOMP_DIR")
        .orElse(providers.systemProperty("user.home").map { "$it/decomp" })
        .get()

fun decompDir(name: String): Directory {
  val maintained = File(decompRoot, name)
  return if (File(maintained, ".git").exists()) {
    objects.directoryProperty().apply { set(maintained) }.get()
  } else {
    rootProject.layout.projectDirectory.dir("decomp/pokediamond/other_games/$name")
  }
}

// Single source-of-truth decomp for the non-region-specific data (moves, species). The two
// GBA decomps agree on the national dex; where they differ (held items, safari flee rate) this
// is the canonical pick, same as byRegion is for maps.
val sourceDecompDir = decompDir("pokeemerald")

// The DS decomp, for the species data the GBA one cannot express. Its species ids are already
// national dex numbers, so tables read from here need no remapping.
val ndsDataDir = decompDir(ndsRegionSources.getValue("sinnoh"))

// The Gen 5 table the live client speaks, not the GBA decomps, which number the same items
// differently. Committed data rather than a checkout: its source repository is private and the
// tree it came from carries commits that are on no remote, so nothing that clones this repo could
// reconstruct it. Two files, from that tree's src/data/items.json and container 54 of its
// src/data/text1.json, living beside codegen/dialog for the same reason it does.
val itemDataDir = layout.projectDirectory.dir("items")

// The species and moves Black adds that Platinum has no row for: 494..649 and 468..559. Committed
// for the same reason codegen/items is, and more so -- a Gen 5 cartridge is the only place these
// numbers exist, and pokeblack is assembly with its data still inside the image, so there is no
// decompilation to read them out of either. mmo/tools/gen5_tables.py writes these, reading the
// cartridge through the engine port's own NARC reader, and refuses to write unless the 493 species
// and 467 moves both games carry come out of it agreeing with the decomp field by field. The
// shared range keeps its Platinum values: Sinnoh is the world this server hosts.
val gen5DataDir = layout.projectDirectory.dir("gen5")

// Gitignored, and only the manual refresh tasks read them.
val romsDir = rootProject.layout.projectDirectory.dir("roms")

// Committed, because a ROM is the only place these ids exist and no runner has one.
val dialogDataDir = layout.projectDirectory.dir("dialog")

jteCodegen {
  register("maps") {
    mainClass.set("de.fiereu.platrevamp.codegen.maps.Main")
    inputDirs.from(mapRegionSources.values.map { decompDir(it) })
    if (portedRegions.isNotEmpty()) {
      inputDirs.from(decompDir(portedMapSource))
      inputFiles.from(rootProject.layout.projectDirectory.file("mmo/data/MAPS"))
      // The scripted wild fights a cook found, which the ported people are marked from.
      inputFiles.from(rootProject.layout.projectDirectory.file("mmo/data/STATIC_SITES"))
      inputFiles.from(rootProject.layout.projectDirectory.file("mmo/data/TERRAIN_MAP"))
    }
    extraArgs.set(
        mapRegionSources.map { (region, decomp) ->
          "$region|${decompDir(decomp).asFile.absolutePath}"
        } +
            listOf(
                "ported|${decompDir(portedMapSource).asFile.absolutePath}" +
                    "|${rootProject.layout.projectDirectory.dir("mmo").asFile.absolutePath}" +
                    "|${portedRegions.joinToString(",")}|$portedHeaderBase|$portedRegionId"))
  }
  register("item") {
    mainClass.set("de.fiereu.platrevamp.codegen.item.Main")
    inputDirs.from(itemDataDir)
    extraArgs.set(listOf(itemDataDir.asFile.absolutePath))
  }
  // Moves come from the DS decomp: the GBA table stops at 354 and the game has 467. Black's 92
  // more join them off the committed Gen 5 table, taking it to 559.
  register("moves") {
    mainClass.set("de.fiereu.platrevamp.codegen.move.Main")
    templatesSubdir.set("move")
    inputDirs.from(ndsDataDir, gen5DataDir)
    extraArgs.set(listOf(ndsDataDir.asFile.absolutePath, gen5DataDir.asFile.absolutePath))
  }
  // Species come from the DS decomp for the same reason moves do: the GBA table is emerald's 386,
  // and the region this server hosts has 493. It is also a generation behind on the 386 it has,
  // with none of the second abilities gen 4 handed out. Black's 156 more join them off the
  // committed Gen 5 table, taking it to 649, and the hidden ability comes from there for the whole
  // dex because gen 4 has no slot for one.
  register("pokemon") {
    mainClass.set("de.fiereu.platrevamp.codegen.pokemon.Main")
    inputDirs.from(ndsDataDir, gen5DataDir)
    extraArgs.set(listOf(ndsDataDir.asFile.absolutePath, gen5DataDir.asFile.absolutePath))
  }
  // Evolutions and breeding, which only the DS decomp has: the GBA table has neither the gen 4
  // methods nor the 107 species that use them, and its per species data has no offspring at all.
  // Black's species bring their own, with the offspring walked back through the whole graph.
  register("evolution") {
    mainClass.set("de.fiereu.platrevamp.codegen.evolution.Main")
    inputDirs.from(ndsDataDir, gen5DataDir)
    extraArgs.set(listOf(ndsDataDir.asFile.absolutePath, gen5DataDir.asFile.absolutePath))
  }
  // Learnsets follow the species table: the GBA one covers emerald's 386, so every Sinnoh species
  // came out of a wild encounter knowing nothing and falling back to Tackle. Black's species would
  // do the same, so theirs come off the Gen 5 table beside their stats.
  register("learnset") {
    mainClass.set("de.fiereu.platrevamp.codegen.learnset.Main")
    inputDirs.from(ndsDataDir, gen5DataDir)
    extraArgs.set(listOf(ndsDataDir.asFile.absolutePath, gen5DataDir.asFile.absolutePath))
  }
  // Trainers differ per game, so this is by region like maps rather than from the canonical decomp.
  register("trainer") {
    mainClass.set("de.fiereu.platrevamp.codegen.trainer.Main")
    inputDirs.from(mapRegionSources.values.map { decompDir(it) })
    inputDirs.from(decompDir(portedMapSource))
    // The ported cartridge's trainers are ONE table covering both the regions it shipped, so they
    // are keyed under johto and a ported Kanto map's people use those same ids. Which is what the
    // cartridge itself does.
    extraArgs.set(
        mapRegionSources.map { (region, decomp) ->
          "$region|${decompDir(decomp).asFile.absolutePath}"
        } + listOf("johto|${decompDir(portedMapSource).asFile.absolutePath}"))
  }
  // Per region flag and var key constants for scripts. Names come from each decomp, so this is by
  // region like maps. The generic story store in server.game does not depend on these, they are the
  // adapter that gives ported scripts readable keys.
  register("story") {
    mainClass.set("de.fiereu.platrevamp.codegen.story.Main")
    inputDirs.from(mapRegionSources.values.map { decompDir(it) })
    extraArgs.set(
        mapRegionSources.map { (region, decomp) ->
          "$region|${decompDir(decomp).asFile.absolutePath}"
        })
  }
  // What one Platinum cartridge can produce by itself, and the most money a playthrough can hold.
  // Both are the door an offline save is measured against when it comes back online, and both are
  // read out of the cartridge's own tables rather than typed: a hand written species list is the
  // one thing that could turn an honest save away.
  register("offline") {
    mainClass.set("de.fiereu.platrevamp.codegen.offline.Main")
    inputDirs.from(ndsDataDir)
    extraArgs.set(listOf(ndsDataDir.asFile.absolutePath))
  }
  register("typechart") {
    mainClass.set("de.fiereu.platrevamp.codegen.typechart.Main")
    inputDirs.from(sourceDecompDir)
    extraArgs.set(listOf(sourceDecompDir.asFile.absolutePath))
  }
  register("dialog") {
    mainClass.set("de.fiereu.platrevamp.codegen.dialog.Main")
    inputDirs.from(dialogDataDir)
    extraArgs.set(listOf(dialogDataDir.asFile.absolutePath) + regionSources.keys)
  }
  // The DS text archive, which needs no ROM: a bank's index is its line in generated/text_banks.txt
  // and a message's index is its place in that bank's JSON, so the decomp names every string on its
  // own. That is why this is a generator and the GBA table beside it is committed data.
  register("text") {
    mainClass.set("de.fiereu.platrevamp.codegen.text.Main")
    inputDirs.from(ndsDataDir)
    extraArgs.set(listOf(ndsDataDir.asFile.absolutePath, "sinnoh"))
  }
}

tasks.register<JavaExec>("refreshDialogTable") {
  group = "codegen"
  description =
      "Re-resolve codegen/dialog from the ROMs in roms/ (manual, run after a decomp bump, commit the result)"
  val fireredDir = decompDir("pokefirered")
  classpath = sourceSets["generator"].runtimeClasspath
  mainClass.set("de.fiereu.platrevamp.codegen.dialog.RefreshMain")
  args(
      romsDir.asFile.absolutePath,
      dialogDataDir.asFile.absolutePath,
      "hoenn|BPEE|${sourceDecompDir.asFile.absolutePath}",
      "kanto|BPRE|${fireredDir.asFile.absolutePath}",
  )
}

// What every generator above actually read, resolved the same way it was resolved. This exists
// because the trees are no longer all in one place: the DS ones are maintained checkouts outside
// the repo and the GBA ones are submodules inside it, and a build that does not say which is a
// build whose output cannot be accounted for.
tasks.register("printDecompTrees") {
  group = "platrevamp"
  description = "Print which checkout of each decomp this build reads"
  val root = decompRoot
  val itemTable = itemDataDir.asFile.absolutePath
  val trees =
      (mapRegionSources.values + "pokeemerald" + "pokefirered").distinct().sorted().map { name ->
        val dir = decompDir(name).asFile
        "  %-14s %s%s"
            .format(
                name,
                dir.absolutePath,
                if (dir.startsWith(rootDir)) "  (vendored)" else "  (maintained)")
      }
  doLast {
    println("decomp trees, from DECOMP_DIR=$root:")
    trees.forEach { println(it) }
    println("  %-14s %s  (committed tables, not a checkout)".format("gen 5 items", itemTable))
  }
}
