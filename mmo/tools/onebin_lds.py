#!/usr/bin/env python3
"""onebin_lds.py -- the one program's Windows linker script.

Reads the PE linker's own default script (`ld --verbose`) on stdin and writes
it back with one section put in front of everything else: .platrevamp_guest,
which holds the console's fixed addresses inside the program's own image
(launcher/onebin.c says why). Everything else is the linker's default,
unchanged, starting on the next section boundary after it -- so the script
follows whatever binutils this is rather than freezing one version's copy.

    i686-w64-mingw32-ld --verbose | python3 tools/onebin_lds.py > onebin.ld
"""
import sys

text = sys.stdin.read()
# --verbose prints the script between two lines of '=' signs.
parts = text.split("==================================================")
script = parts[1] if len(parts) >= 3 else text

head = ("  .text  __image_base__ + ( __section_alignment__ < 0x1000 ? . "
        ": __section_alignment__ ) :")
if head not in script:
    sys.exit("onebin_lds: the linker's default script has no .text line in the"
             " shape this expects; read `ld --verbose` and update this script")

guest = ("  .platrevamp_guest __image_base__ + __section_alignment__ :\n"
         "  {\n"
         "    KEEP (*(.platrevamp_guest))\n"
         "  }\n"
         "  .text BLOCK(__section_alignment__) :")
sys.stdout.write(script.replace(head, guest, 1))
