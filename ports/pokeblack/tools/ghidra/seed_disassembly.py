# A module imported as a raw binary has no entry point, so auto-analysis has
# nothing to follow and leaves the whole thing undefined. This starts it off at
# the module's first address; the analyzer takes it from there through calls and
# branches. The game's code is nearly all Thumb, so that is the default.
#
# Pass "arm" as the script argument for a module that starts in ARM state.
#
# @category Pokeblack
# @runtime Jython

from ghidra.app.cmd.disassemble import ArmDisassembleCommand

args = getScriptArgs()
thumb = not (len(args) > 0 and args[0] == "arm")

start = currentProgram.getMinAddress()
command = ArmDisassembleCommand(start, None, thumb)
command.applyTo(currentProgram, monitor)

# Flow only reaches what this module calls into itself, and a module full of
# handlers reached from elsewhere is mostly unreachable from its own start.
setAnalysisOption(currentProgram, "Aggressive Instruction Finder", "true")

print("seed_disassembly: %s at %s" % ("thumb" if thumb else "arm", start))
