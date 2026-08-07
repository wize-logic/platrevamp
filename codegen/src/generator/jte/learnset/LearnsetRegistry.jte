@import java.util.List
@import de.fiereu.platrevamp.codegen.learnset.ParsedLearnset
@import de.fiereu.platrevamp.codegen.learnset.RenderUtil

@param List<List<ParsedLearnset>> chunks
package de.fiereu.platrevamp.pokemon.generated

import de.fiereu.platrevamp.pokemon.LearnsetRegistry
import de.fiereu.platrevamp.pokemon.LevelUpMove

internal object GeneratedLearnsets {
  fun loadInto(reg: LearnsetRegistry) {
@for(int i = 0; i < chunks.size(); i++)
    registerChunk${i}(reg)
@endfor
  }

@for(int c = 0; c < chunks.size(); c++)
  private fun registerChunk${c}(reg: LearnsetRegistry) {
@for(ParsedLearnset l : chunks.get(c))
    ${RenderUtil.INSTANCE.learnset(l)}
@endfor
  }

@endfor
}
