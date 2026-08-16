package de.fiereu.platrevamp.server.game.storage

import de.fiereu.platrevamp.common.CharacterPermissions
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.server.game.config.GameServerConfig
import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

private const val DEV_USER_ID = 1

/**
 * A dev character in every region a character can be made in, built through
 * [CharacterStore.createCharacter] so their start state cannot drift from what a real new character
 * gets. That is one character today: seeding the regions no client can draw only made which
 * character a session picked up a coin toss.
 */
@Singleton
class DevCharacterSeeder
@Inject
constructor(
    private val characterStore: CharacterStore,
    private val config: GameServerConfig,
) {

  suspend fun seed() {
    if (!config.db.seedDev) return
    val existing = characterStore.getCharactersByUser(DEV_USER_ID)
    for (region in Region.entries.filter { it.creatable }) {
      val name = region.name.lowercase().replaceFirstChar { it.uppercase() }
      if (existing.any { it.info.name == name }) continue
      val created = characterStore.createCharacter(DEV_USER_ID, name, CharacterGender.MALE, region)
      characterStore.updateCharacter(
          created.info.copy(
              permissions = created.info.permissions or CharacterPermissions.DEVELOPER))
      characterStore.flushCharacterAsync(created.info.id)
      log.info { "Seeded dev character '$name' for $region" }
    }
  }
}
