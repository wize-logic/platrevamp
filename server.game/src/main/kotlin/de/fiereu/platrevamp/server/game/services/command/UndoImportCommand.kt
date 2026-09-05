package de.fiereu.platrevamp.server.game.services.command

import de.fiereu.platrevamp.server.game.offline.OfflineImportService
import de.fiereu.platrevamp.server.game.offline.UndoOutcome
import javax.inject.Inject
import javax.inject.Singleton

/**
 * The player's own undo of their last save import.
 *
 * Nobody has to ask a moderator to be put back. Bringing a save online replaces a whole character
 * at once and the front door asks once before it does, so the answer somebody gives to that
 * question in a hurry has to be reversible by the person who gave it.
 *
 * Open for a week and closed by the seal: once something has left the character -- a trade
 * settling, a monster going onto the shelf -- putting the old record back would make a second copy
 * of something somebody else is now holding, and that is the one thing an undo must not do. Past
 * either line a moderator can still do it, with the same command doing the same work.
 */
@Singleton
class UndoImportCommand @Inject constructor(private val service: OfflineImportService) :
    ChatCommand {
  override val name = "undo-import"
  override val usage = "/undo-import"
  override val description = "put your character back as it was before your last save import"

  override suspend fun run(ctx: CommandContext) {
    when (val outcome = service.undoLatest(ctx.characterId)) {
      is UndoOutcome.Restored -> {
        ctx.reply(
            "Put back as you were before that save landed: " +
                "${outcome.record.partyCount}+${outcome.record.boxCount} imported monsters gone," +
                " money back to ${outcome.record.moneyBefore}. Your save file is untouched.")
        // The window is still drawing the imported character. A fresh join is the only thing
        // that reads the restored one back, so the session ends and the client rejoins.
        service.endSessionOf(
            ctx.characterId,
            "Your character is back as it was. Rejoining so the game shows it.",
            "import ${outcome.record.id} undone by the player")
      }
      is UndoOutcome.Refused -> ctx.reply(outcome.why.replaceFirstChar { it.uppercase() } + ".")
    }
  }
}
