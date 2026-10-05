package de.fiereu.platrevamp.server.game.config

import com.typesafe.config.Config
import com.typesafe.config.ConfigFactory
import io.github.oshai.kotlinlogging.KotlinLogging

private val log = KotlinLogging.logger {}

/**
 * The secret both servers ship with, which is the one value here that is a key rather than a
 * setting.
 *
 * The login server signs a join ticket with it and the game server verifies with it, so anybody who
 * knows it can mint a ticket for any account and join as them: the check in
 * `LoginService.onJoinGame` asks the token, and the token would be a real one. It is a default so a
 * checkout runs, and it is in a file anyone can read, so a deployment that never set
 * `PLATREVAMP_SESSION_SECRET` has no authentication at all. Said out loud at every start rather than
 * left to be noticed.
 */
private const val DEV_SESSION_SECRET = "dev-only-secret-do-not-use-in-production"

/**
 * The one way to run with the shipped secret, for a checkout on a desk.
 *
 * Warning about it was not enough. A warning is a line in a log that scrolls past at start, and the
 * failure it warns about is silent: everything works, and anyone who has read this repository can
 * mint a ticket for any account, with any role, and hand it to the game port. So the default is now
 * a refusal, and development says so out loud instead. `start-server.sh` sets this when no real
 * secret is in the environment, which is what keeps a fresh clone one command from playing.
 */
private const val ALLOW_DEV_SECRET_ENV = "PLATREVAMP_ALLOW_DEV_SECRET"

private fun devSecretAllowed(): Boolean =
    System.getenv(ALLOW_DEV_SECRET_ENV)?.lowercase() in setOf("1", "true", "yes")

private fun Config.stringOrNull(path: String): String? =
    if (hasPath(path)) getString(path) else null

object ConfigLoader {
  /**
   * [allowDevSecret] is the seam the environment variable feeds, and the one a test names directly:
   * a test that wants to read the shipped config is not a deployment facing a network.
   */
  fun load(allowDevSecret: Boolean = devSecretAllowed()): GameServerConfig {
    val config = ConfigFactory.load()
    val secret = config.getString("server.sessionSecret")
    require(secret.isNotEmpty()) { "server.sessionSecret must not be empty" }
    if (secret == DEV_SESSION_SECRET) {
      require(allowDevSecret) {
        "server.sessionSecret is the one this repository ships with, so any join ticket signed" +
            " with it is valid here and anyone holding it can join as any account, with any role." +
            " Set PLATREVAMP_SESSION_SECRET, or $ALLOW_DEV_SECRET_ENV=1 to run anyway."
      }
      log.warn {
        "Running with the session secret this repository ships with, because" +
            " $ALLOW_DEV_SECRET_ENV is set. Anyone holding it can join as any account."
      }
    }
    val seedDev = config.getBoolean("db.seedDev")
    val tokenMaxAge = config.getDuration("server.sessionTokenMaxAge")
    require(!tokenMaxAge.isNegative && !tokenMaxAge.isZero) {
      "server.sessionTokenMaxAge must be positive"
    }
    return GameServerConfig(
        host = config.getString("server.host"),
        port = config.getInt("server.port"),
        statusHost = config.getString("server.statusHost"),
        statusPort = config.getInt("server.statusPort"),
        maxConnectionsPerAddress =
            config.getInt("server.maxConnectionsPerAddress").also {
              require(it > 0) { "server.maxConnectionsPerAddress must be positive" }
            },
        checksumSize = config.getInt("server.checksumSize"),
        rootKeyResource = config.getString("server.rootKeyResource"),
        rootKey = config.stringOrNull("server.rootKey"),
        rootKeyFile = config.stringOrNull("server.rootKeyFile"),
        sessionSecret = secret.toByteArray(Charsets.UTF_8),
        sessionTokenMaxAge = tokenMaxAge,
        db =
            DbConfig(
                host = config.getString("db.host"),
                port = config.getInt("db.port"),
                name = config.getString("db.name"),
                user = config.getString("db.user"),
                password = config.getString("db.password"),
                poolSize = config.getInt("db.poolSize"),
                seedDev = seedDev,
            ),
    )
  }
}
