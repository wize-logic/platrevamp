# Platinum Revamped

Pokemon Platinum, rebuilt to run natively on Linux, Windows and Android. It
is not an emulator: the game runs on its own engine, decompiled and ported to
the PC, with its own maps, scripts, battles and music. It plays offline from a
save on your machine, and online play is there if you want company.

> platrevamp is in development. Expect rough edges and breaking changes.

## What it adds

- **The whole single-player game, offline.** Wild encounters, trainers, gyms,
  the Pokedex, PC boxes, HMs and the Poketch all run on the cartridge's own
  scripts, from a save that lives on your machine.
- **More of the world.** Johto and Kanto are reachable by sea from Canalave,
  with their own maps, people, trainers, marts and healing scenes, read from
  your HeartGold cartridge.
- **Gen 5 Pokemon.** Black's species and moves join the game with their
  animated sprites, cries and Pokedex entries, read from your Black cartridge.
- **Followers.** Your lead Pokemon walks behind you and answers when you talk
  to it.
- **A lit world.** Per-pixel lighting with a sun that follows the clock, lamps
  at night, seasons, weather on the ground, wind in the trees and water that
  catches the light.
- **Soundtracks.** Switch between Platinum's, HeartGold's and Black and
  White's music.
- **Optional online play.** A shared overworld with chat, face-to-face trades,
  a global market, PvP battles and link contests. Your offline save can be
  taken online and back.

## Playing

The game needs legal backups of three cartridges you own:

- **Platinum**, which it runs on
- **HeartGold** (or SoulSilver), for Johto, Kanto and their content
- **Black** (or White), for the Gen 5 Pokemon

This repository ships no game data. Everything taken from a cartridge is read
from your own copy, on your machine.

Build it (below), then start it:

```bash
./play.sh --menu    # open the launcher and pick your cartridges
./play.sh           # after that, straight into the game
```

## Building

Clone with the submodules, which bring in the decompilation projects the game
data is generated from:

```bash
git clone --recurse-submodules https://github.com/wize-logic/platrevamp
# or, for an existing clone:
git submodule update --init --recursive
```

`./play.sh` builds whatever is missing for the desktop game. To build a
release instead:

```bash
mmo/dist.sh                   # Linux and Windows zips, checked after packaging
mmo/dist.sh --host android    # the Android APK
mmo/anbernic/build.sh         # the Anbernic RG DS Plus, a zip for its card
```

The servers are a Kotlin/Gradle project and need JDK 25 and Docker.
`./setup.sh` stages a fresh machine for them, and `./start-server.sh` builds
and runs both.

## Hosting a server

Running the login and game servers, the account website and the container
images is covered in
[the hosting guide](docs/src/content/docs/guides/hosting.md).

## Documentation

- [`docs/`](docs/src/content/docs/index.md): how the servers, data generation
  and scripts work
- [`mmo/docs/`](mmo/docs): the client, engine, Android, Anbernic and Windows builds,
  the packaging rules and how ported content works

## Credits

platrevamp grew out of the OpenMMO server project and builds on the pret
decompilations. See [CREDITS.md](CREDITS.md).

## License

[GNU Affero General Public License v3.0](LICENSE).

## Disclaimer

Pokemon and all related names are trademarks of Nintendo, Creatures Inc. and
GAME FREAK inc. This project is not affiliated with or endorsed by them, or
by [PokeMMO](https://pokemmo.eu/). Hosting or using a private server may be
against the [PokeMMO ToS](https://pokemmo.com/tos/).
