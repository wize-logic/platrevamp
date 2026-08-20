package de.fiereu.platrevamp.server.game.session

import de.fiereu.network.SessionAttribute
import de.fiereu.platrevamp.items.ItemDef
import de.fiereu.platrevamp.net.game.packets.ShopItem
import de.fiereu.platrevamp.net.game.packets.dialog.DialogActionResponsePacket
import de.fiereu.platrevamp.server.game.storage.StoredCharacter
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.CoroutineScope

val PLAYER_STATE = SessionAttribute.of<PlayerState>("playerState")

/** Completed when the player advances or closes the dialog box a script is currently waiting on. */
val PENDING_DIALOG = SessionAttribute.of<CompletableDeferred<Unit>>("pendingDialog")

/** Completes with the selected dialog value. */
val PENDING_DIALOG_RESPONSE =
    SessionAttribute.of<CompletableDeferred<DialogActionResponsePacket>>("pendingDialogResponse")

/** Completed when the client has asked for its player again, which ends a map transition. */
val PENDING_MAP_LOAD = SessionAttribute.of<CompletableDeferred<Unit>>("pendingMapLoad")

/**
 * Set when this client has said it runs the game's field scripts itself
 * ([de.fiereu.platrevamp.net.game.packets.ClientScriptOwnershipPacket]). The fused client does — it
 * carries the engine's own VM — and the server must not start the same cutscene from its ported
 * corpus on top of it. Absent means the server owns them, which is what the headless CLI needs
 * because it has no engine.
 */
val CLIENT_RUNS_SCRIPTS = SessionAttribute.of<Boolean>("clientRunsScripts")

/** Scope the connection's scripts run in. Cancelled on disconnect so a waiting script unwinds. */
val SCRIPT_SCOPE = SessionAttribute.of<CoroutineScope>("scriptScope")

/**
 * The character as it was before the running script started, so an unfinished one can be undone.
 */
val SCRIPT_SNAPSHOT = SessionAttribute.of<StoredCharacter>("scriptSnapshot")

/**
 * Nothing tells the server the mart window closed, so the map it opened on is recorded and a shelf
 * left behind stops applying once the player walks off that map.
 */
data class OpenShop(
    val regionId: Int,
    val bankId: Int,
    val mapId: Int,
    val shelf: Map<ItemDef, ShopItem>,
)

val OPEN_SHOP = SessionAttribute.of<OpenShop>("openShop")
