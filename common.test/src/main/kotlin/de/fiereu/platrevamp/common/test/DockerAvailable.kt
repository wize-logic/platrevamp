package de.fiereu.platrevamp.common.test

import io.kotest.core.annotation.Condition
import io.kotest.core.spec.Spec
import kotlin.reflect.KClass
import org.testcontainers.DockerClientFactory

/**
 * Gates Testcontainers specs so machines without Docker skip them instead of failing.
 *
 * A spec a condition turns off leaves nothing in the report, not even a skip, so this says which
 * one did not run. On CI, where Docker is part of the runner, the spec stays on and fails: a green
 * run there has to mean the database was tested.
 */
class DockerAvailable : Condition {
  override fun evaluate(kclass: KClass<out Spec>): Boolean {
    if (System.getenv("CI") == "true" || dockerIsUp) return true
    System.err.println("SKIPPED ${kclass.simpleName}: Docker is not reachable from this account")
    return false
  }

  private companion object {
    val dockerIsUp: Boolean by lazy {
      runCatching { DockerClientFactory.instance().isDockerAvailable() }.getOrDefault(false)
    }
  }
}
