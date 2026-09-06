plugins {
  application
  id("buildsrc.convention.kotlin-jvm")
  id("buildsrc.convention.spotless")
  id("buildsrc.convention.sonarlint")
  id("buildsrc.common.keys")
  id("buildsrc.convention.jooq-db")
  alias(libs.plugins.ksp)
}

application { mainClass.set("de.fiereu.platrevamp.server.login.MainKt") }

jooqDb { packageName = "de.fiereu.platrevamp.db.login" }

dependencies {
  api(project(":network"))
  api(project(":protocols.login"))
  api(project(":common"))

  implementation(libs.dagger)
  ksp(libs.dagger.compiler)

  implementation(libs.typesafe.config)
  implementation(libs.kotlinx.coroutines)
  implementation(libs.kotlin.logging)
  implementation(libs.logback)

  testImplementation(project(":common.test"))
  testImplementation(libs.bundles.kotest)
  testImplementation(libs.kotlinx.coroutines.test)
}

tasks.named<JavaExec>("run") {
  listOf(
          "PLATREVAMP_SESSION_SECRET",
          // Whether the secret this repository ships with is allowed. On this list because it
          // is a setting like the rest -- .env can hold it, and .env is what this list is for;
          // the fork does also inherit an exported one through the daemon, but that is the
          // caller's shell surviving two hops rather than anything declared here.
          "PLATREVAMP_ALLOW_DEV_SECRET",
          "PLATREVAMP_ADMIN_USERNAME",
          "PLATREVAMP_ADMIN_PASSWORD",
          "LOGIN_HOST",
          "LOGIN_PORT",
          "GAME_SERVER_PUBLIC_IPV4",
          "GAME_SERVER_PUBLIC_IPV6",
          "GAME_SERVER_PORT",
          "GAME_SERVER_LOCAL_ADDRESS",
          "GAME_SERVER_LOCAL_HOSTNAME",
          "LOGIN_DB_HOST",
          "LOGIN_DB_PORT",
          "LOGIN_DB_NAME",
          "LOGIN_DB_USER",
          "LOGIN_DB_PASSWORD")
      .forEach { key -> env.fetchOrNull(key)?.let { environment(key, it) } }
  // Off unless .env asks for it, the same as the game server's. All db/dev holds now is the
  // cleanup for what older checkouts seeded.
  environment("LOGIN_DB_SEED_DEV", env.fetchOrNull("LOGIN_DB_SEED_DEV") ?: "false")

  // LISTEN ON IPv4 AS WELL, which only matters for a client on the other side of WSL.
  //
  // A JVM's wildcard bind is the IPv6 one, and Linux still accepts IPv4 through it -- so
  // everything on this side connects and the server looks right. The WSL relay does not: it
  // mirrors the family it sees, so Windows gets a listener on ::1 and nothing on 127.0.0.1,
  // while every client built from mmo/ dials the IPv4 literal. From the far end that is "the
  // target machine actively refused it", which reads exactly like the server being down.
  //
  // On `run` and not in the application config, because `run` is how a checkout is played and
  // a deployment uses the installed distribution -- where this would drop IPv6 clients for
  // real. The game server takes the same flag through JAVA_OPTS in start-server.sh.
  jvmArgs("-Djava.net.preferIPv4Stack=true")
}

listOf("classes", "processResources").forEach { taskName ->
  tasks.named(taskName) { dependsOn("copyPublicKeyGame", "copyPrivateKeyGame") }
}
