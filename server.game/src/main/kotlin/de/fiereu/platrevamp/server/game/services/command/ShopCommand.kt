package de.fiereu.platrevamp.server.game.services.command

import de.fiereu.platrevamp.common.CharacterPermissions
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.services.ShopService
import javax.inject.Inject
import javax.inject.Singleton

@Singleton
class ShopCommand @Inject constructor(private val shopService: ShopService) : ChatCommand {
  override val name = "shop"
  override val usage = "/shop"
  override val description = "opens a mart on this tile"
  override val permission = CharacterPermissions.DEVELOPER

  override suspend fun run(ctx: CommandContext) {
    shopService.open(
        ctx.session,
        npcEntityId = 0L,
        shelf = listOf(Items.POKE_BALL, Items.POTION, Items.ANTIDOTE, Items.PARLYZ_HEAL),
    )
  }
}
