@import java.util.List
@import de.fiereu.platrevamp.codegen.typechart.ParsedMatchup

@param List<ParsedMatchup> matchups
package de.fiereu.platrevamp.typechart.generated

import de.fiereu.platrevamp.common.enums.PokemonType
import de.fiereu.platrevamp.typechart.TypeChart

internal object GeneratedTypeChart {
  fun loadInto(chart: TypeChart) {
@for(ParsedMatchup m : matchups)
    chart.register(${m.getAttacker()}, ${m.getDefender()}, ${m.getMultiplier()})
@endfor
  }
}
