# Packets nothing speaks yet

Every type in `de.fiereu.platrevamp.net.game.packets` is on the wire: `GameProtocol`
gives it an opcode and a direction, and something on one side or the other sends
or handles it. The types in **this** package are not. They are shapes read out of
the retail client and its captures, written down before there was anything to say
them to, and no opcode has been established for them.

They live apart because the difference matters when you are reading the protocol.
A class sitting beside the live ones looks like part of the conversation, and a
reader has no way to tell that nothing ever constructs it. Two of these had
grown handlers on the server for packets that could not arrive.

They are still compiled, so they cannot rot into something that no longer builds,
and they are still the record of what the retail bytes looked like, which is the
reason not to delete them.

**Promoting one.** When the opcode and the direction are established — from a
capture or from the decompiled client, not from what our server happens to
accept — move the file up into `packets/` (or `packets/battle/`), change its
package line, and register it in `GameProtocol`. The test in `GameProtocolTest`
that counts unregistered types in the live package is what holds that order:
a packet in `packets/` with no registration fails it.
