@import java.util.List
@import de.fiereu.platrevamp.codegen.item.ParsedItem
@import de.fiereu.platrevamp.codegen.item.RenderUtil

@param List<ParsedItem> items
package de.fiereu.platrevamp.items.generated

import de.fiereu.platrevamp.items.ItemDef

/** Generated, do not edit by hand. The KDoc on an entry is the wire ids it answers to. */
object Items {
@for(ParsedItem item : items)
${RenderUtil.INSTANCE.declaration(item)}
@endfor

  private fun item(
      name: String,
      price: Int,
      holdEffect: Int,
      fieldUse: String,
      useClass: String,
      amount: Int,
  ) = ItemDef(name, price, holdEffect, fieldUse, useClass, amount)
}
