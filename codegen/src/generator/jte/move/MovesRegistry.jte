@import java.util.List
@import de.fiereu.platrevamp.codegen.move.ParsedMove
@import de.fiereu.platrevamp.codegen.move.RenderUtil

@param List<List<ParsedMove>> chunks
package de.fiereu.platrevamp.moves.generated

import de.fiereu.platrevamp.common.enums.MoveEffect
import de.fiereu.platrevamp.common.enums.MoveFlag
import de.fiereu.platrevamp.common.enums.MoveTarget
import de.fiereu.platrevamp.common.enums.PokemonType
import de.fiereu.platrevamp.moves.MoveDef
import de.fiereu.platrevamp.moves.MoveRegistry

internal object GeneratedMoves {
  fun loadInto(reg: MoveRegistry) {
@for(int i = 0; i < chunks.size(); i++)
    registerChunk${i}(reg)
@endfor
  }

@for(int c = 0; c < chunks.size(); c++)
  private fun registerChunk${c}(reg: MoveRegistry) {
@for(ParsedMove m : chunks.get(c))
    reg.register(${RenderUtil.INSTANCE.move(m)})
@endfor
  }

@endfor
}
