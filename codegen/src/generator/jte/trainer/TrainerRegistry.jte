@import java.util.List
@import de.fiereu.platrevamp.codegen.trainer.ParsedTrainer
@import de.fiereu.platrevamp.codegen.trainer.RenderUtil

@param String pkg
@param String objectName
@param String region
@param List<List<ParsedTrainer>> chunks
package ${pkg}

import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.trainer.TrainerDef
import de.fiereu.platrevamp.trainer.TrainerMon
import de.fiereu.platrevamp.trainer.TrainerRegistry

internal object ${objectName} {
  fun loadInto(reg: TrainerRegistry) {
@for(int i = 0; i < chunks.size(); i++)
    registerChunk${i}(reg)
@endfor
  }

@for(int c = 0; c < chunks.size(); c++)
  private fun registerChunk${c}(reg: TrainerRegistry) {
@for(ParsedTrainer t : chunks.get(c))
    ${RenderUtil.INSTANCE.trainer(region, t)}
@endfor
  }

@endfor
}
