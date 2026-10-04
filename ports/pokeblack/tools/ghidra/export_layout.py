# Write out what Ghidra decided about a module: which bytes are code, and in
# which instruction set. Everything it did not reach is data, which the caller
# works out from the gaps.
#
# Run through analyzeHeadless with the output path as the script argument:
#   analyzeHeadless <proj> <name> -import overlay.sbin -processor ARM:LE:32:v5t \
#       -loader BinaryLoader -loader-baseAddr 0x021F8480 \
#       -scriptPath tools/ghidra -postScript export_layout.py out.layout
#
# @category Pokeblack
# @runtime Jython

args = getScriptArgs()
if len(args) < 1:
    raise Exception("export_layout.py needs an output path")

listing = currentProgram.getListing()
context = currentProgram.getProgramContext()
tmode = currentProgram.getRegister("TMode")

runs = []
for instruction in listing.getInstructions(True):
    address = instruction.getAddress()
    start = address.getOffset()
    end = start + instruction.getLength()

    mode = "arm"
    if tmode is not None:
        value = context.getRegisterValue(tmode, address)
        if value is not None and value.hasValue() and int(value.getUnsignedValue()) == 1:
            mode = "thumb"

    if runs and runs[-1][1] == start and runs[-1][2] == mode:
        runs[-1][1] = end
    else:
        runs.append([start, end, mode])

# Function starts and branch targets are worth keeping: they become the labels.
labels = []
for function in currentProgram.getFunctionManager().getFunctions(True):
    labels.append(function.getEntryPoint().getOffset())
for symbol in currentProgram.getSymbolTable().getAllSymbols(True):
    labels.append(symbol.getAddress().getOffset())

out = open(args[0], "w")
for start, end, mode in runs:
    out.write("code 0x%08X 0x%08X %s\n" % (start, end, mode))
for offset in sorted(set(labels)):
    out.write("label 0x%08X\n" % offset)
out.close()

print("export_layout: %d code runs, %d labels -> %s" % (len(runs), len(set(labels)), args[0]))
