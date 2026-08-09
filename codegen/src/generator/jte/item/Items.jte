@import java.util.List
@import de.fiereu.platrevamp.codegen.item.ParsedItem

@param List<ParsedItem> items
package de.fiereu.platrevamp.items.generated

/**
 * Item ids the client uses, already carrying the region prefix of the decomp they were read from.
 * Generated from the GBA decomp item header, do not edit by hand.
 */
object Items {
@for(ParsedItem item : items)
  const val ${item.getName()} = ${item.getId()}
@endfor
}
