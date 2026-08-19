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

// Single source-of-truth decomp for the non-region-specific data (moves, species). The two
// GBA decomps agree on the national dex; where they differ (held items, safari flee rate) this
// is the canonical pick, same as byRegion is for maps.
val sourceDecompDir = rootProject.layout.projectDirectory.dir("decomp/pokeemerald")

// The DS decomp, for the species data the GBA one cannot express. Its species ids are already
// national dex numbers, so tables read from here need no remapping.
val ndsDataDir =
    rootProject.layout.projectDirectory.dir("decomp/${ndsRegionSources.getValue("sinnoh")}")

// The Gen 5 table the live client speaks, not the GBA decomps, which number the same items
// differently. Committed rather than a submodule because wize-logic/pokeblack is private, taken
// from its src/data/items.json and container 54 of its src/data/text1.json.
val itemDataDir = rootProject.layout.projectDirectory.dir("decomp/pokeblack")

// Gitignored, and only the manual refresh tasks read them.
val romsDir = rootProject.layout.projectDirectory.dir("roms")

// Committed, because a ROM is the only place these ids exist and no runner has one.
val dialogDataDir = layout.projectDirectory.dir("dialog")

jteCodegen {
  register("maps") {
    mainClass.set("de.fiereu.platrevamp.codegen.maps.Main")
    inputDirs.from(
        mapRegionSources.values.map { rootProject.layout.projectDirectory.dir("decomp/$it") })
    extraArgs.set(
        mapRegionSources.map { (region, decomp) ->
          "$region|${rootProject.layout.projectDirectory.dir("decomp/$decomp").asFile.absolutePath}"
        })
  }
  register("item") {
    mainClass.set("de.fiereu.platrevamp.codegen.item.Main")
    inputDirs.from(itemDataDir)
    extraArgs.set(listOf(itemDataDir.asFile.absolutePath))
  }
  // Moves come from the DS decomp: the GBA table stops at 354 and the game has 467.
  register("moves") {
    mainClass.set("de.fiereu.platrevamp.codegen.move.Main")
    templatesSubdir.set("move")
    inputDirs.from(ndsDataDir)
    extraArgs.set(listOf(ndsDataDir.asFile.absolutePath))
  }
  // Species come from the DS decomp for the same reason moves do: the GBA table is emerald's 386,
  // and the region this server hosts has 493. It is also a generation behind on the 386 it has,
  // with
  // none of the second abilities gen 4 handed out.
  register("pokemon") {
    mainClass.set("de.fiereu.platrevamp.codegen.pokemon.Main")
    inputDirs.from(ndsDataDir)
    extraArgs.set(listOf(ndsDataDir.asFile.absolutePath))
  }
  // Evolutions and breeding, which only the DS decomp has: the GBA table has neither the gen 4
  // methods nor the 107 species that use them, and its per species data has no offspring at all.
  register("evolution") {
    mainClass.set("de.fiereu.platrevamp.codegen.evolution.Main")
    inputDirs.from(ndsDataDir)
    extraArgs.set(listOf(ndsDataDir.asFile.absolutePath))
  }
  // Learnsets follow the species table: the GBA one covers emerald's 386, so every Sinnoh species
  // came out of a wild encounter knowing nothing and falling back to Tackle.
  register("learnset") {
    mainClass.set("de.fiereu.platrevamp.codegen.learnset.Main")
    inputDirs.from(ndsDataDir)
    extraArgs.set(listOf(ndsDataDir.asFile.absolutePath))
  }
  // Trainers differ per game, so this is by region like maps rather than from the canonical decomp.
  register("trainer") {
    mainClass.set("de.fiereu.platrevamp.codegen.trainer.Main")
    inputDirs.from(
        mapRegionSources.values.map { rootProject.layout.projectDirectory.dir("decomp/$it") })
    extraArgs.set(
        mapRegionSources.map { (region, decomp) ->
          "$region|${rootProject.layout.projectDirectory.dir("decomp/$decomp").asFile.absolutePath}"
        })
  }
  // Per region flag and var key constants for scripts. Names come from each decomp, so this is by
  // region like maps. The generic story store in server.game does not depend on these, they are the
  // adapter that gives ported scripts readable keys.
  register("story") {
    mainClass.set("de.fiereu.platrevamp.codegen.story.Main")
    inputDirs.from(
        mapRegionSources.values.map { rootProject.layout.projectDirectory.dir("decomp/$it") })
    extraArgs.set(
        mapRegionSources.map { (region, decomp) ->
          "$region|${rootProject.layout.projectDirectory.dir("decomp/$decomp").asFile.absolutePath}"
        })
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
  val fireredDir = rootProject.layout.projectDirectory.dir("decomp/pokefirered")
  classpath = sourceSets["generator"].runtimeClasspath
  mainClass.set("de.fiereu.platrevamp.codegen.dialog.RefreshMain")
  args(
      romsDir.asFile.absolutePath,
      dialogDataDir.asFile.absolutePath,
      "hoenn|BPEE|${sourceDecompDir.asFile.absolutePath}",
      "kanto|BPRE|${fireredDir.asFile.absolutePath}",
  )
}

// One shot bootstrap of the overworld script stubs into server.game. Run by hand with
// `gradlew :codegen:generateScriptStubs`. Deliberately not wired into the build, the emitted files
// are committed source so hand written ports are never overwritten on a normal build.
//
// A region named here is REGENERATED: its package is deleted and written again from the decomp, so
// every hand port in it is lost. `-PscriptRegions=sinnoh` bootstraps that region alone and leaves
// the others exactly as they are, registry included.
tasks.register<JavaExec>("generateScriptStubs") {
  group = "codegen"
  description = "Bootstrap overworld script stubs into server.game (manual, not part of the build)"
  val fireredDir = rootProject.layout.projectDirectory.dir("decomp/pokefirered")
  val serverGameSrc = rootProject.layout.projectDirectory.dir("server.game/src/main/kotlin")
  val specs =
      mapOf(
          "hoenn" to "hoenn|BPEE|${sourceDecompDir.asFile.absolutePath}",
          "kanto" to "kanto|BPRE|${fireredDir.asFile.absolutePath}",
          // The DS decomp names its own strings, so this one needs no ROM to resolve them against.
          "sinnoh" to "sinnoh|nds|${ndsDataDir.asFile.absolutePath}",
      )
  val wanted =
      (providers.gradleProperty("scriptRegions").orNull ?: specs.keys.joinToString(","))
          .split(",")
          .map(String::trim)
          .filter(String::isNotEmpty)
  classpath = sourceSets["generator"].runtimeClasspath
  mainClass.set("de.fiereu.platrevamp.codegen.script.Main")
  args(
      listOf(serverGameSrc.asFile.absolutePath, romsDir.asFile.absolutePath) +
          wanted.map { specs[it] ?: error("Unknown script region '$it', known: ${specs.keys}") })
}
