package de.fiereu.network

import kotlin.time.Duration
import kotlin.time.Duration.Companion.minutes
import kotlin.time.Duration.Companion.seconds

data class PipelineOptions(
    val checksumSize: Int = 16,
    val writeTimeout: Duration = 25.minutes,
    val maxFrameLength: Int = 0xFFFF,
    val compressionThreshold: Int = 256,
    val maxHelloSkew: Duration = 10.seconds,
    val frameLogging: Boolean = false,
    /**
     * Inbound frames one session may have read at once, and the rate it is topped back up at. See
     * [de.fiereu.network.handlers.InboundRateLimiter]: past these the channel stops reading rather
     * than dropping anything, so they are set far above what play reaches and cost a flood its
     * speed rather than costing anyone their session. Zero for either turns the limiter off.
     */
    val inboundBurst: Int = 512,
    val inboundPerSecond: Int = 256,
    /**
     * How long a session may go with no traffic in either direction before it is closed. See
     * [de.fiereu.network.handlers.IdleSessionCloser]: it is well above any pause a player takes on
     * a screen and well below forever, which is what a handshaked-but-silent socket used to get.
     * Zero turns it off.
     */
    val idleTimeout: Duration = 10.minutes,
)

/**
 * Ceilings on connections themselves, for the one [de.fiereu.network.handlers.ConnectionGuard] a
 * server builds and shares across every channel it accepts.
 *
 * The total is set for a server whose player count is in the hundreds and can be raised; the point
 * of it is that there is one at all. The per address count is generous because a shared address is
 * a household or a campus, and the handshake deadline is generous because the two messages behind
 * it take milliseconds.
 */
data class ConnectionLimits(
    val maxTotal: Int = 2_000,
    val maxPerAddress: Int = 24,
    val handshakeTimeoutSeconds: Long = 20,
)
