@import java.util.List
@import de.fiereu.platrevamp.codegen.evolution.ParsedSpeciesEvolutions
@import de.fiereu.platrevamp.codegen.evolution.RenderUtil

@param List<List<ParsedSpeciesEvolutions>> chunks
package de.fiereu.platrevamp.pokemon.generated

import de.fiereu.platrevamp.common.enums.EvolutionMethod
import de.fiereu.platrevamp.pokemon.EvolutionDef
import de.fiereu.platrevamp.pokemon.EvolutionRegistry

internal object GeneratedEvolutions {
  fun loadInto(reg: EvolutionRegistry) {
@for(int i = 0; i < chunks.size(); i++)
    registerChunk${i}(reg)
@endfor
  }

@for(int c = 0; c < chunks.size(); c++)
  private fun registerChunk${c}(reg: EvolutionRegistry) {
@for(ParsedSpeciesEvolutions s : chunks.get(c))
    ${RenderUtil.INSTANCE.evolutions(s)}
@endfor
  }

@endfor
}
