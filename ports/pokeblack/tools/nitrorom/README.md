`nitrorom`
==========

A packer implementation for Nintendo DS ROM images, from
https://github.com/lhearachel/nitrorom.

Three changes for Black, which is a DSi-enhanced title:

- `[banner] template` loads a banner whole from a file. Black's banner carries a
  DSi animated icon, which the icon and title keys cannot describe. A banner
  given this way keeps its own checksums.
- `[rom] twl-area` and `twl-offset` place the region past the filesystem that
  holds the TWL binaries and the hash tables over the rest of the card. When one
  is given, the used-size and footer fields are left as the header template has
  them, since both stop short of that region.
- The banner version `0x0103` is recognized, so `nitrorom list` reads these ROMs.

Usage
-----

The command-line tool provides help-text (`nitrorom --help`) containing a list
of available options, a summary of each option's functionality, and examples
illustrating rudimentary invocation. [A program manual](./doc/nitrorom.1.adoc)
provides detailed information on the various execution modes.

Contributing
------------

Please report bugs and submit patches to [the upstream repository](https://github.com/lhearachel/nitrorom).
