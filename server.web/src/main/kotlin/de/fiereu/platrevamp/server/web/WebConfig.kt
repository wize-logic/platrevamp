package de.fiereu.platrevamp.server.web

import de.fiereu.platrevamp.server.login.config.DbConfig
import java.nio.file.Files
import java.nio.file.Path

/**
 * Everything the website needs, taken from the same environment variables the servers already read.
 * There is no config file: the site is one process behind apache and the login database is the only
 * state it touches.
 */
data class WebConfig(
    val host: String = "127.0.0.1",
    val port: Int = 8088,
    val db: DbConfig = DbConfig(),
    /** Serves the static site itself when set. Unset in production, where apache serves it. */
    val staticRoot: Path? = null,
    /** Ports the status panel probes, on this same machine. */
    val loginPort: Int = 2106,
    val gamePort: Int = 7777,
    val registrationsPerHour: Int = 5,
) {
  companion object {
    fun fromEnvironment(env: (String) -> String? = System::getenv): WebConfig {
      fun int(key: String, fallback: Int) =
          env(key)?.trim()?.takeIf(String::isNotEmpty)?.toInt() ?: fallback
      fun string(key: String, fallback: String) =
          env(key)?.trim()?.takeIf(String::isNotEmpty) ?: fallback

      val root = env("PLATREVAMP_WEB_ROOT")?.trim()?.takeIf(String::isNotEmpty)?.let(Path::of)
      require(root == null || Files.isDirectory(root)) {
        "PLATREVAMP_WEB_ROOT is not a directory: $root"
      }

      return WebConfig(
          host = string("PLATREVAMP_WEB_HOST", "127.0.0.1"),
          port = int("PLATREVAMP_WEB_PORT", 8088),
          db =
              DbConfig(
                  host = string("LOGIN_DB_HOST", "localhost"),
                  port = int("LOGIN_DB_PORT", 20011),
                  name = string("LOGIN_DB_NAME", "platrevamp_login_db"),
                  user = string("LOGIN_DB_USER", "platrevamp_login_user"),
                  password = string("LOGIN_DB_PASSWORD", "changeMe!"),
                  poolSize = int("LOGIN_DB_POOL_SIZE", 4),
              ),
          staticRoot = root,
          loginPort = int("LOGIN_PORT", 2106),
          gamePort = int("GAME_SERVER_PORT", 7777),
          registrationsPerHour = int("PLATREVAMP_WEB_REGISTRATIONS_PER_HOUR", 5),
      )
    }
  }
}
