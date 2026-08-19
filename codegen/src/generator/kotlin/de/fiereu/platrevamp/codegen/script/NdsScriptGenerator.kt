package de.fiereu.platrevamp.codegen.script

import de.fiereu.platrevamp.codegen.maps.PlatinumHeaders
import java.io.File

/**
 * Emits one Kotlin file per Sinnoh map holding that map's
 * [de.fiereu.platrevamp.server.game.script .Script] objects, and returns the per map map values so the
 * caller can build the registry.
 *
 * The DS half differs from the GBA half in one thing that changes everything else: an event carries
 * a *number*, not a label. That number is a position in the archive its map header names, so a key
 * here is `region:bank:map:index` and the decomp label survives only as the Kotlin object's name.
 * Several headers share an archive, so the same body is emitted once per map that references it,
 * under keys that differ.
 */
class NdsScriptGenerator(
    private val region: String,
    private val regionId: Int,
    private val outputDir: File,
) {
  private val basePackage = "de.fiereu.platrevamp.server.game.script.generated.$region"
  private val dialogPackage = "de.fiereu.platrevamp.dialog.generated.$region"

  fun generate(decompDir: File): List<String> {
    val archives = NdsScriptIndex.build(decompDir)
    val dialogRefs = NdsDialogRefIndex.build(decompDir)
    val ids = PlatinumHeaders.ids(decompDir)
    val fields = PlatinumHeaders.fields(decompDir)

    val packageDir = File(outputDir, basePackage.replace('.', '/'))
    if (packageDir.exists()) packageDir.deleteRecursively()
    packageDir.mkdirs()

    val mapValues = mutableListOf<String>()
    val taken = mutableSetOf<String>()
    var filled = 0
    var todo = 0
    for ((header, id) in ids) {
      val archiveName = fields[header]?.get("scriptsArchiveID") ?: continue
      val archive = archives[archiveName] ?: continue
      if (archive.entries.isEmpty()) continue
      val mapName = header.removePrefix("MAP_HEADER_").lowercase()
      val objectPrefix =
          mapName.split('_').joinToString("") { it.replaceFirstChar(Char::uppercase) }
      // A table can point at one body twice, and two headers can share a whole archive, so an
      // object is emitted once per name and the keys that share it point at the same object.
      val names = mutableMapOf<String, String>()
      val emitted = mutableSetOf<String>()
      val stubs =
          archive.entries.mapIndexed { index, label ->
            val objectName =
                names.getOrPut(label) {
                  if (taken.add(label)) label else "${objectPrefix}_$label".also { taken.add(it) }
                }
            NdsStub(
                key = "$regionId:${id shr 8}:${id and 0xFF}:${index + 1}",
                objectName = objectName,
                first = emitted.add(objectName),
                stub = toStub(label, archive, dialogRefs),
            )
          }
      File(packageDir, "$mapName.kt").writeText(renderMapFile(objectPrefix, header, stubs))
      mapValues.add("$basePackage.${objectPrefix}Scripts")
      filled += stubs.count { it.first && it.stub.kind != ScriptKind.TODO }
      todo += stubs.count { it.first && it.stub.kind == ScriptKind.TODO }
    }
    println("[script] $region: ${mapValues.size} maps, $filled filled, $todo todo stubs")
    return mapValues
  }

  /** One entry row: the key it answers to, the object it becomes, and what that object does. */
  private data class NdsStub(
      val key: String,
      val objectName: String,
      /** False for a second key onto an object an earlier row already emitted. */
      val first: Boolean,
      val stub: ScriptStub,
  )

  private fun toStub(
      label: String,
      archive: NdsScriptArchive,
      dialogRefs: Map<String, DialogRef>,
  ): ScriptStub {
    val commands =
        archive.commandsFor(label)
            ?: return ScriptStub(label, ScriptKind.TODO, null, listOf("script body not found"))
    val message =
        singleMessage(commands) ?: return ScriptStub(label, ScriptKind.TODO, null, commands)
    val ref =
        dialogRefs[message.textLabel] ?: return ScriptStub(label, ScriptKind.TODO, null, commands)
    return ScriptStub(label, message.kind, ref, emptyList())
  }

  private data class Line(val textLabel: String, val kind: ScriptKind)

  /**
   * The one thing this script does is show a line. `EventMessage` is the sign box the engine draws
   * for scenery; `NPCMessage` is the same one-liner addressed to the object the player is facing;
   * the long form spells the wait and the close out around a `Message`, which is framing rather
   * than a second thing happening.
   */
  private fun singleMessage(commands: List<String>): Line? {
    val meaningful = commands.filter { opcode(it) !in FRAMING }
    if (meaningful.size != 1) return null
    val cmd = meaningful.single()
    val kind =
        when (opcode(cmd)) {
          "EventMessage" -> ScriptKind.SIGN
          "NPCMessage",
          "Message" -> ScriptKind.SAY
          else -> return null
        }
    val textLabel = cmd.substringAfter(' ').trim().substringBefore(',')
    if (textLabel.isEmpty() || !textLabel.first().isLetter()) return null
    return Line(textLabel, kind)
  }

  private fun opcode(command: String): String =
      command.substringBefore(' ').substringBefore('\t').trim()

  private fun renderMapFile(valuePrefix: String, header: String, stubs: List<NdsStub>): String {
    val imports = sortedSetOf<String>()
    stubs.forEach {
      it.stub.dialogRef?.let { ref -> imports.add("$dialogPackage.${ref.className}") }
    }

    val sb = StringBuilder()
    sb.append("package ").append(basePackage).append("\n\n")
    imports.forEach { sb.append("import ").append(it).append('\n') }
    sb.append("import de.fiereu.platrevamp.server.game.script.Script\n")
    sb.append("import de.fiereu.platrevamp.server.game.script.ScriptContext\n\n")

    for (entry in stubs) if (entry.first) renderStub(sb, entry)

    sb.append("/** Script ids on `").append(header).append("`, keyed `region:bank:map:id`. */\n")
    sb.append("internal val ").append(valuePrefix).append("Scripts: Map<String, Script> =\n")
    sb.append("    mapOf(\n")
    for (entry in stubs) {
      sb.append("        \"")
          .append(entry.key)
          .append("\" to ")
          .append(entry.objectName)
          .append(",\n")
    }
    sb.append("    )\n")
    return sb.toString()
  }

  private fun renderStub(sb: StringBuilder, entry: NdsStub) {
    val stub = entry.stub
    when (stub.kind) {
      ScriptKind.SIGN -> renderBody(sb, entry.objectName, "ctx.sign(${stub.dialogRef!!.reference})")
      ScriptKind.SAY -> renderBody(sb, entry.objectName, "ctx.say(${stub.dialogRef!!.reference})")
      ScriptKind.TODO -> {
        sb.append("/**\n * Not ported yet. Decomp `").append(stub.label).append("`:\n * ```\n")
        for (line in stub.decompLines.take(MAX_COMMENT_LINES)) {
          // A decomp comment inside the body would open or close this one: KDoc nests, so a bare
          // /* eats the rest of the file and the error lands hundreds of lines away.
          sb.append(" * ").append(line.replace("*/", "* /").replace("/*", "/ *")).append('\n')
        }
        if (stub.decompLines.size > MAX_COMMENT_LINES) {
          sb.append(" * … ").append(stub.decompLines.size - MAX_COMMENT_LINES).append(" more\n")
        }
        sb.append(" * ```\n */\n")
        renderBody(sb, entry.objectName, "TODO(\"port ${stub.label}\")")
      }
    }
  }

  private fun renderBody(sb: StringBuilder, objectName: String, body: String) {
    sb.append("internal object ").append(objectName).append(" : Script {\n")
    sb.append("  override suspend fun run(ctx: ScriptContext) = ").append(body).append("\n")
    sb.append("}\n\n")
  }

  private companion object {
    const val MAX_COMMENT_LINES = 60

    /** Commands that wrap a line without changing what is shown. */
    val FRAMING =
        setOf(
            "LockAll",
            "ReleaseAll",
            "FacePlayer",
            "CloseMessage",
            "WaitButton",
            "WaitMessage",
            "End",
            "Return",
        )
  }
}
