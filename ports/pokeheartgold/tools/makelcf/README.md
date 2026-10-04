The SDK's linker spec compiler, from https://github.com/ntrtwl/NitroSDK.

One change to those sources: `createlcf.c` counts `.version` as a regular
section, so an `Object` line in the spec file can carry the version block that
`asm/middleware.s` assembles here. The SDK keeps those strings in a library,
where the templates already look for them.

`specfiles/` holds the ARM9 and ARM7 templates from the same source, pointed at
this tree's crt0 and at its EXT_WRAM autoload. The response template is not in
that source; it is written against the same template language, and lists the
objects to link, opening an overlay group per overlay so that mwldarm accepts
the handful of names two overlays both export.
