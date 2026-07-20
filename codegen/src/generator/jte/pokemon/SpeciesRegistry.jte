@import java.util.List
@import de.fiereu.platrevamp.codegen.pokemon.ParsedSpecies
@import de.fiereu.platrevamp.codegen.pokemon.RenderUtil

@param List<List<ParsedSpecies>> chunks
package de.fiereu.platrevamp.pokemon.generated

import de.fiereu.platrevamp.common.enums.Ability
import de.fiereu.platrevamp.common.enums.BodyColor
import de.fiereu.platrevamp.common.enums.EggGroup
import de.fiereu.platrevamp.common.enums.GrowthRate
import de.fiereu.platrevamp.common.enums.PokemonType
import de.fiereu.platrevamp.pokemon.SpeciesDef
import de.fiereu.platrevamp.pokemon.SpeciesRegistry

internal object GeneratedSpecies {
  fun loadInto(reg: SpeciesRegistry) {
@for(int i = 0; i < chunks.size(); i++)
    registerChunk${i}(reg)
@endfor
  }

@for(int c = 0; c < chunks.size(); c++)
  private fun registerChunk${c}(reg: SpeciesRegistry) {
@for(ParsedSpecies s : chunks.get(c))
    reg.register(${RenderUtil.INSTANCE.species(s)})
@endfor
  }

@endfor
}
