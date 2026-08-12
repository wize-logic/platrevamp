package de.fiereu.platrevamp.server.game.config

data class DbConfig(
    val host: String = "localhost",
    val port: Int = 20021,
    val name: String = "platrevamp_game_db",
    val user: String = "platrevamp_game_user",
    val password: String = "changeMe!",
    val poolSize: Int = 4,
    val seedDev: Boolean = false,
) {
  val jdbcUrl: String
    get() = "jdbc:postgresql://$host:$port/$name"
}
