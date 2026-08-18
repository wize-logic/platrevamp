package de.fiereu.platrevamp.server.game.services.command

import de.fiereu.platrevamp.common.CharacterPermissions
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.services.StoryPlayerService
import javax.inject.Inject
import javax.inject.Singleton

@Singleton
class GiftCommand
@Inject
constructor(private val storyPlayer: StoryPlayerService) : ChatCommand {
  override val name = "gift"
  override val usage = "/gift"
  override val description = "gives a Potion"
  override val permission = CharacterPermissions.DEVELOPER

  override suspend fun run(ctx: CommandContext) {
    if (!storyPlayer.giveItem(ctx.session, ctx.state, Items.POTION, 1)) {
      ctx.reply("Could not give a Potion.")
      return
    }
    ctx.reply("Gave a Potion.")
  }
}
