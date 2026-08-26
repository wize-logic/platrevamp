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
        // The Cherish Ball is here for a reason the other four are not: it is
        // the item mmo/mods/imports lands a foreign icon on, and a mart is the
        // only way a bag gets one without a story that hands it over. A
        // developer command is where a thing exists so it can be looked at.
        shelf =
            listOf(
                Items.POKE_BALL,
                Items.POTION,
                Items.ANTIDOTE,
                Items.PARLYZ_HEAL,
                Items.CHERISH_BALL,
                // The Poffin Case and one berry of each flavour. A Poffin is the only thing in
                // this game that raises a contest condition, cooking one needs a berry in the bag
                // and the case to put it in, and nothing on this server yet plants, grows or sells
                // a berry -- so without these the contest hall is reachable and unwinnable above
                // Normal rank. The five are one per contest type by flavour: spicy raises Cool,
                // dry Beauty, sweet Cute, bitter Smart, sour Tough. This is a stopgap standing in
                // for berry growing, and it lives on a developer command for the same reason the
                // Cherish Ball above does.
                Items.POFFIN_CASE,
                Items.CHERI_BERRY,
                Items.CHESTO_BERRY,
                Items.PECHA_BERRY,
                Items.RAWST_BERRY,
                Items.ASPEAR_BERRY,
            ),
    )
  }
}
