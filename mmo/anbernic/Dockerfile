# The compilers for Anbernic's Linux handhelds: 32-bit ARM for the game, which
# is linked whole, and 64-bit ARM for the window and the menu, which use the
# firmware's SDL2. mmo/anbernic/build.sh builds and runs this image itself.
#
# Debian 12 on purpose. Its glibc (2.36) is older than the handheld firmwares',
# and a program runs on a newer glibc than it was linked with but never an
# older one; its SDL2 (2.26) stands in the same place. Its gcc 12 also still
# compiles the engine's pc/ sources, which gcc 14 and later refuse
# (Makefile.arm says which).
FROM debian:bookworm-slim
ENV DEBIAN_FRONTEND=noninteractive
RUN dpkg --add-architecture arm64 && apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates curl git make patch python3 zip gcc libc6-dev \
    gcc-arm-linux-gnueabihf libc6-dev-armhf-cross \
    gcc-aarch64-linux-gnu libc6-dev-arm64-cross libsdl2-dev:arm64 \
 && rm -rf /var/lib/apt/lists/*
