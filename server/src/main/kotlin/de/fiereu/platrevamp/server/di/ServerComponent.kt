package de.fiereu.platrevamp.server.di

import dagger.Component
import de.fiereu.platrevamp.server.Server
import de.fiereu.platrevamp.server.config.ServerConfig
import de.fiereu.platrevamp.server.netty.NettyServer
import javax.inject.Singleton

@Singleton
@Component(modules = [ServerModule::class])
interface ServerComponent {
    fun server(): Server
    fun nettyServer(): NettyServer
    fun serverConfig(): ServerConfig

    @Component.Builder
    interface Builder {
        fun serverModule(module: ServerModule): Builder
        fun build(): ServerComponent
    }
}