package de.fiereu.platrevamp.server.game

import de.fiereu.platrevamp.server.game.config.ConfigLoader
import de.fiereu.platrevamp.server.game.di.DaggerGameServerComponent

fun main() {
  val config = ConfigLoader.load()
  val component = DaggerGameServerComponent.factory().create(config)
  component.server().start()
}
