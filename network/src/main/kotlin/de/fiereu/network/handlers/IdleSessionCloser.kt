package de.fiereu.network.handlers

import io.github.oshai.kotlinlogging.KotlinLogging
import io.netty.channel.ChannelHandlerContext
import io.netty.channel.ChannelInboundHandlerAdapter
import io.netty.handler.timeout.IdleState
import io.netty.handler.timeout.IdleStateEvent

private val log = KotlinLogging.logger {}

/**
 * Closes a session that has said nothing and been told nothing for the idle window.
 *
 * [ConnectionGuard] bounds a socket up to the handshake and nothing bounded one after it. A peer
 * that finished the handshake and then went quiet held a socket, a session, a keypair and every
 * buffer behind them for as long as it liked, without ever naming an account: on the game wire it
 * never sent a Join, on the login wire it never sent a LoginRequest, and neither server had any
 * reason to hang up.
 *
 * The window is on traffic in *either* direction, so an in-game client is never near it -- it pings
 * every couple of seconds -- and neither is a player the server is still sending to. What it does
 * reach is a socket with nothing on it at all.
 *
 * Paired with [io.netty.handler.timeout.IdleStateHandler], which is what actually measures; this
 * only decides what an idle session is worth.
 */
class IdleSessionCloser : ChannelInboundHandlerAdapter() {

  override fun userEventTriggered(ctx: ChannelHandlerContext, evt: Any) {
    if (evt is IdleStateEvent && evt.state() == IdleState.ALL_IDLE) {
      log.debug { "Closing ${ctx.channel().remoteAddress()}: nothing on the session" }
      ctx.close()
      return
    }
    ctx.fireUserEventTriggered(evt)
  }
}
