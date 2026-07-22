package buildsrc.common

val KEYS_RESOURCE_LOCATION = "src/main/resources"

tasks.register<Copy>("copyPublicKeyChat") {
  group = "platrevamp"
  description = "Copy chat keys from \":keys\" to the current projects resources directory"
  from(project(":keys").tasks.getByName("generateChat").outputs.files) {
    include("*.public.pem")
  }
  into(project.layout.projectDirectory.dir(KEYS_RESOURCE_LOCATION))
}

tasks.register<Copy>("copyPrivateKeyChat") {
  group = "platrevamp"
  description = "Copy chat keys from \":keys\" to the current projects resources directory"
  from(project(":keys").tasks.getByName("generateChat").outputs.files) {
    include("*.public.pem")
  }
  into(project.layout.projectDirectory.dir(KEYS_RESOURCE_LOCATION))
}

tasks.register("copyKeysChat") {
  group = "platrevamp"
  description = "Copies all chat keys from \":keys\" to the current projects resources directory"
  dependsOn("copyPublicKeyChat", "copyPrivateKeyChat")
}

tasks.register<Copy>("copyPublicKeyGame") {
  group = "platrevamp"
  description = "Copy game keys from \":keys\" to the current projects resources directory"
  from(project(":keys").tasks.getByName("generateGame").outputs.files) {
    include("*.public.pem")
  }
  into(project.layout.projectDirectory.dir(KEYS_RESOURCE_LOCATION))
}

tasks.register<Copy>("copyPrivateKeyGame") {
  group = "platrevamp"
  description = "Copy game keys from \":keys\" to the current projects resources directory"
  from(project(":keys").tasks.getByName("generateGame").outputs.files) {
    include("*.private.pem")
  }
  into(project.layout.projectDirectory.dir(KEYS_RESOURCE_LOCATION))
}

tasks.register("copyKeysGame") {
  group = "platrevamp"
  description = "Copies all game keys from \":keys\" to the current projects resources directory"
  dependsOn("copyPublicKeyGame", "copyPrivateKeyGame")
}

tasks.register("copyPublicKeys") {
  group = "platrevamp"
  description = "Copies all public keys from \":keys\" to the current projects resources directory"
  dependsOn("copyPublicKeyChat", "copyPublicKeyGame")
}

tasks.register("copyKeys") {
  group = "platrevamp"
  description = "Copies all keys from \":keys\" to the current projects resources directory"
  dependsOn("copyKeysChat", "copyKeysGame")
}

val keyCopyTasks =
    listOf("copyPublicKeyChat", "copyPrivateKeyChat", "copyPublicKeyGame", "copyPrivateKeyGame")

tasks.matching {
      it.name.startsWith("spotless") || it.name.startsWith("sonarlint") || it.name == "jooqCodegen"
    }
    .configureEach { mustRunAfter(keyCopyTasks) }