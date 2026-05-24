package de.fiereu.platrevamp.server.login

import de.fiereu.platrevamp.protocols.tls.LoginServerProtocol
import de.fiereu.platrevamp.server.ServerBuilder
import de.fiereu.platrevamp.server.config.ServerConfig
import de.fiereu.platrevamp.server.config.TlsConfig
import de.fiereu.platrevamp.server.io.resource
import de.fiereu.platrevamp.server.keys.KeyLoader
import de.fiereu.platrevamp.server.login.auth.InMemoryUserStore
import de.fiereu.platrevamp.server.login.protocol.login.LoginProtocolHandler
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob

fun main() {
  val serverConfig = ServerConfig(port = 2106)
  val tlsConfig = TlsConfig(checksumSize = 16)
  val coroutineScope = CoroutineScope(SupervisorJob() + Dispatchers.Default)
  val userService = InMemoryUserStore()
  val server =
      ServerBuilder.create()
          .withCoroutineScope(coroutineScope)
          .withConfig(serverConfig)
          .withTlsConfig(tlsConfig)
          .withPublicKey(KeyLoader.loadPemECPublicKey(resource("game.public.pem")))
          .withPrivateKey(KeyLoader.loadPemECPrivateKey(resource("game.private.pem")))
          .withChannelHandlerProvider {
            LoginProtocolHandler(LoginServerProtocol(), serverConfig, coroutineScope, userService)
          }
          .build()
  server.start()
}
