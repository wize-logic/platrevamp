package de.fiereu.platrevamp.server.game.services

import de.fiereu.platrevamp.common.enums.ChatType
import de.fiereu.platrevamp.common.enums.Language
import de.fiereu.platrevamp.net.game.packets.ChatMessagePacket

fun notice(message: String): ChatMessagePacket =
    ChatMessagePacket(
        type = ChatType.GAME_NOTIFICATIONS,
        language = Language.EN,
        message = message,
        sender = "",
    )
