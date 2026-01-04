package de.fiereu.platrevamp.server.game

import de.fiereu.platrevamp.protocols.game.GameServerProtocol
import de.fiereu.platrevamp.server.ServerBuilder
import de.fiereu.platrevamp.server.config.ServerConfig
import de.fiereu.platrevamp.server.config.TlsConfig
import de.fiereu.platrevamp.server.game.protocol.game.GameProtocolHandler
import de.fiereu.platrevamp.server.io.resource
import de.fiereu.platrevamp.server.keys.KeyLoader
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob

fun main() {
  val serverConfig = ServerConfig(port = 7777)
  val tlsConfig = TlsConfig(checksumSize = 2)
  val coroutineScope = CoroutineScope(SupervisorJob() + Dispatchers.Default)
  val server =
      ServerBuilder.create()
          .withCoroutineScope(coroutineScope)
          .withConfig(serverConfig)
          .withTlsConfig(tlsConfig)
          .withPublicKey(KeyLoader.loadPemECPublicKey(resource("game.public.pem")))
          .withPrivateKey(KeyLoader.loadPemECPrivateKey(resource("game.private.pem")))
          .withChannelHandlerProvider {
            GameProtocolHandler(GameServerProtocol(), serverConfig, coroutineScope)
          }
          .build()
  server.start()
}
