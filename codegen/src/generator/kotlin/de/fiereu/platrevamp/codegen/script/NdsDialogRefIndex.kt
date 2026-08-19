package de.fiereu.platrevamp.codegen.script

import de.fiereu.platrevamp.codegen.text.TextBankReader
import de.fiereu.platrevamp.codegen.text.TextNames
import java.io.File

/**
 * Where a DS script's text label lives in the generated dialog enums.
 *
 * The GBA index has to go through a ROM to find out which strings are real; the DS decomp names
 * every message itself, so this is the same table the text generator emitted, read back by label. A
 * label two banks both use is dropped rather than guessed at — there is no way to tell from the
 * script which of them it meant.
 */
object NdsDialogRefIndex {
  fun build(decompDir: File): Map<String, DialogRef> {
    val refs = HashMap<String, DialogRef>()
    val ambiguous = HashSet<String>()
    for (bank in TextBankReader.read(decompDir)) {
      val className = TextNames.className(bank.name)
      for (message in bank.messages) {
        val ref = DialogRef(className, TextNames.entryName(className, message.label))
        val existing = refs.put(message.label, ref)
        if (existing != null && existing != ref) ambiguous.add(message.label)
      }
    }
    ambiguous.forEach(refs::remove)
    if (ambiguous.isNotEmpty()) {
      println("[script] ${ambiguous.size} text label(s) name more than one bank and were skipped")
    }
    return refs
  }
}
