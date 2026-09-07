package de.fiereu.platrevamp.server.game.services

import de.fiereu.platrevamp.common.Pokemon
import de.fiereu.platrevamp.common.enums.PokemonContainer

/**
 * The one question five doors ask, and the sentences they answer it with.
 *
 * A monster carrying [Pokemon.offlineOrigin] came out of a save file. It was checked against
 * everything the cartridge can produce before it landed, so it is not illegal -- but a file the
 * player owns cannot be told apart from one they edited to obey the same rules, and the answer to
 * that is not to refuse the player their own progress. It is to keep what came out of a file inside
 * the game it came from. The market and the ladder are where one player's file would otherwise be
 * spent on somebody else's game, so those are the doors that ask.
 *
 * The mark is deliberately not on the wire. Retail's monster record has no field for it and the
 * codec stays retail's, so a player learns about it from these sentences and from nothing else.
 */

/** How a monster is named in a sentence a player reads back. */
fun Pokemon.nick(): String = nickname.ifEmpty { "No. $dexId" }

/** Whether this character's fighting party holds anything that came out of a save file. */
fun List<Pokemon>.partyHoldsOfflineOrigin(): Boolean = any {
  it.container == PokemonContainer.PARTY && it.offlineOrigin
}

/** The refusal a door gives back, naming the monster that earned it. */
fun refusedForOfflineOrigin(mon: Pokemon): String =
    "${mon.nick()} was brought in from an offline save, so it cannot change hands."

/**
 * What the player is told at the moment a catch of theirs earns the mark, so the trade window is
 * never where they find out.
 *
 * It says what happened and what lifts it, and it does not accuse: the honest player who came
 * online from their own offline game reads this too, and for them it is a queue rather than a
 * verdict.
 */
fun staticSiteMarkedNotice(mon: Pokemon): String =
    "${mon.nick()} was caught with progress brought in from an offline save, so it carries the" +
        " same mark that save's Pokemon do: it plays and battles, and it cannot change hands" +
        " until the play behind that save has been checked."

/** What the other player is told before they answer a challenge. */
fun offlineOriginNotice(trainerName: String): String =
    "$trainerName's team includes Pokemon brought in from an offline save."
