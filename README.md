# vertnes-ironsword

Turns *Ironsword: Wizards & Warriors II* (NES, USA) into a game for upright screens, such as an arcade cabinet.

![Three places in the game: the original picture next to the taller upright one](docs/images/original-and-upright.png)

## Features

- **See much more of the level.** The view of the level is more than half again as tall. You can see the ledge you're about to jump to and what is under you before you drop.
- **Spot enemies and treasure earlier.** Monsters, chests and gems above and below the old picture now show up, right where the game has them.
- **Enemies still come from off screen.** The original creates them just outside its own, smaller picture. Here they start farther out, so they don't pop up in front of you, and just as many reach you.
- **It's the real level.** The added parts come from the game's own maps, with nothing stretched, repeated or made up. Only small rooms such as shops, which are too short for the tall screen, get a little extra ground under the floor.
- **The view stops where the level ends.** At the very top or bottom you never look past the edge of the world.
- **The same game.** Controls, bosses, spells, treasures and secret codes are the original's. You just see more of it.
- **The whole game.** Every area, from the first screen to the credits.
- **Score, life and magic stay in view** at the bottom of the screen, also while you choose a spell or read a message.
- **A spell screen made for the tall view.** Banner, swords, spells and secret code use the whole height.
- **Compare with the original.** Select + Up switches between the tall and the original view while you play. You can turn that off.

![A dragon, a cloud world, a fire cave and the spell screen, all upright](docs/images/gameplay.png)

The picture isn't turned, zoomed or squeezed. The title screen and the map keep their original size, in the middle of the screen.

This repo holds a small program that changes **your own** copy of the game. No game file is included.

## What you need

- Your Ironsword game file: USA version, unmodified, `.nes`, unzipped
- [RetroArch](https://www.retroarch.com) or RetroPie
- The **nes_vert core** for RetroArch, from [vertnes-libretro](https://github.com/michaeljdietz/vertnes-libretro). Take the newest version. Ordinary NES emulators can't show the taller picture.

## 1. Make the upright game

Download the program. There is nothing to install or build.

| System | Download |
|---|---|
| Windows | [vertnes-ironsword-windows.zip](downloads/vertnes-ironsword-windows.zip?raw=true) |
| Mac (Apple chip or Intel, macOS 11 or newer) | [vertnes-ironsword-mac.zip](downloads/vertnes-ironsword-mac.zip?raw=true) |
| RetroPie, 32-bit Raspberry Pi | [vertnes-ironsword-retropie.tar.gz](downloads/vertnes-ironsword-retropie.tar.gz?raw=true) |
| Linux PC | [vertnes-ironsword-linux-pc.tar.gz](downloads/vertnes-ironsword-linux-pc.tar.gz?raw=true) |
| 64-bit ARM Linux | [vertnes-ironsword-linux-arm64.tar.gz](downloads/vertnes-ironsword-linux-arm64.tar.gz?raw=true) |

**Windows**

1. Unzip it and put your `.nes` file in the same folder.
2. Double-click `vertnes-ironsword.exe`. If Windows warns about an unknown publisher: *More info*, then *Run anyway*.

**Mac**

1. Unzip it and put your `.nes` file in the same folder.
2. The program isn't signed by a registered developer, so macOS blocks it at first. Open Terminal, type `xattr -c` and a space, drag the program into the window and press Enter.
3. Double-click the program.

**Linux and RetroPie**

    tar xzf vertnes-ironsword-*.tar.gz
    ./vertnes-ironsword "Ironsword (U).nes"

The new file appears next to the original, with `(Vert)` added to its name. The original stays as it is. If the program says it isn't the right game file, yours is another version or has been changed.

## 2. Play it

In RetroArch, load the core *NES Vertical v3 (Game-Agnostic)*, then the `(Vert)` file.

- The picture is 256 x 344. It fills an upright screen; on a normal one it is a tall picture in the middle.
- **Select** opens the spell screen, as in the original. Give it a button on your cabinet.
- **Select + Up** switches between the tall and the original view. To stop that, set the core option `nesvert_view_flip` to `disabled` (core 3.0.3 or newer).
- The core has no save states. Use the passwords the game gives you.

## Good to know

- A few enemies still appear in the middle of the picture, such as ones that burst out of something. The original does that too.
- In the original view (Select + Up), the spell screen lacks its banner and secret code.
- Tested by program from the title screen to the credits. It hasn't been played through by hand yet.

## For developers

| | |
|---|---|
| `runtime.s` | the code added to the game: works out the tall view and draws what is above and below |
| `spawns.s` | where enemies and items appear |
| `screens.s` | places of the choices on the spell screen |
| `vertnes_ironsword.c` | the program, and the extra ground under small rooms |
| `kit/` | the parts any such program needs: 6502 assembler, file handling, building the downloads |
| `tests/` | `rooms.c` checks every room, `screens.c` the other screens, `playthrough.c` plays from the title to the credits |
| `tools/disassemble.py` | reads the game's own code |
| [docs/how-it-works.md](docs/how-it-works.md) | the ideas, the game's data, what the tests check |

It is plain C without libraries. `make` builds the program, `make downloads` all the downloads. The tests need the [core's source](https://github.com/michaeljdietz/vertnes-libretro) and your game file:

    make test        CORE=../vertnes-libretro ROM="Ironsword (U).nes"
    make playthrough CORE=../vertnes-libretro ROM="Ironsword (U).nes"

Changes are listed in [CHANGELOG.md](CHANGELOG.md).

## Not official

This is a fan project. It isn't connected with or approved by the makers or owners of *Ironsword: Wizards & Warriors II*. All names belong to their owners. Please don't ask for the game file.

## License

[MIT](LICENSE) for everything in this repo. The game itself isn't part of it.
