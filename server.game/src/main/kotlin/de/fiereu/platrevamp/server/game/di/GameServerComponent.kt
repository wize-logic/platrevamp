package de.fiereu.platrevamp.server.game.di

import dagger.BindsInstance
import dagger.Component
import de.fiereu.platrevamp.server.game.GameServer
import de.fiereu.platrevamp.server.game.config.GameServerConfig
import de.fiereu.platrevamp.server.game.handler.GameAppHandler
import de.fiereu.platrevamp.server.game.session.SessionRegistry
import javax.inject.Provider
import javax.inject.Singleton

@Singleton
@Component(modules = [GameServerModule::class])
interface GameServerComponent {

  fun server(): GameServer

  fun handlerProvider(): Provider<GameAppHandler>

  fun sessionRegistry(): SessionRegistry

  @Component.Factory
  fun interface Factory {
    fun create(@BindsInstance config: GameServerConfig): GameServerComponent
  }
}
