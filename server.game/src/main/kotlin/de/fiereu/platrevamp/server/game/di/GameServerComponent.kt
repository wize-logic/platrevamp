package de.fiereu.platrevamp.server.game.di

import dagger.BindsInstance
import dagger.Component
import de.fiereu.platrevamp.server.game.GameServer
import de.fiereu.platrevamp.server.game.config.GameServerConfig
import de.fiereu.platrevamp.server.game.db.DatabaseBootstrap
import de.fiereu.platrevamp.server.game.handler.GameAppHandler
import de.fiereu.platrevamp.server.game.offline.verify.ReplayRunner
import de.fiereu.platrevamp.server.game.offline.verify.ReplayWorker
import de.fiereu.platrevamp.server.game.session.SessionRegistry
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.GuildStore
import javax.inject.Provider
import javax.inject.Singleton

@Singleton
@Component(modules = [GameServerModule::class, ChatCommandModule::class])
interface GameServerComponent {

  fun server(): GameServer

  fun handlerProvider(): Provider<GameAppHandler>

  fun sessionRegistry(): SessionRegistry

  fun databaseBootstrap(): DatabaseBootstrap

  fun characterStore(): CharacterStore

  fun guildStore(): GuildStore

  fun replayRunner(): ReplayRunner

  fun replayWorker(): ReplayWorker

  @Component.Factory
  fun interface Factory {
    fun create(@BindsInstance config: GameServerConfig): GameServerComponent
  }
}
