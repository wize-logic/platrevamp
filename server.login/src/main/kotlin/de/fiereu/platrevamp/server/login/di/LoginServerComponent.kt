package de.fiereu.platrevamp.server.login.di

import dagger.BindsInstance
import dagger.Component
import de.fiereu.platrevamp.server.login.LoginServer
import de.fiereu.platrevamp.server.login.auth.AdminAccountBootstrap
import de.fiereu.platrevamp.server.login.auth.UserService
import de.fiereu.platrevamp.server.login.config.LoginServerConfig
import de.fiereu.platrevamp.server.login.db.DatabaseBootstrap
import de.fiereu.platrevamp.server.login.handler.LoginAppHandler
import javax.inject.Provider
import javax.inject.Singleton

@Singleton
@Component(modules = [LoginServerModule::class])
interface LoginServerComponent {

  fun server(): LoginServer

  fun handlerProvider(): Provider<LoginAppHandler>

  fun databaseBootstrap(): DatabaseBootstrap

  fun adminAccountBootstrap(): AdminAccountBootstrap

  fun users(): UserService

  @Component.Factory
  fun interface Factory {
    fun create(@BindsInstance config: LoginServerConfig): LoginServerComponent
  }
}
