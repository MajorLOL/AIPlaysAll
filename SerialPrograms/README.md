# Serial Programs

Source code for the "Computer Control" programs.

[Join the AIPlaysAll Discord server](https://discord.gg/Nph2NBR4cr)

## How to Build

Currently, we build with Qt 6.12.1.

Qt versions newer than 6.8.3 have a thread bug on Windows that the code works around. See: https://github.com/PokemonAutomation/Arduino-Source/issues/570

### Windows:

- [How to Build (Qt 6.10.0) - Windows](BuildInstructions/Build-Windows-Qt6.10.0.md) (incomplete)
- [How to Build (Qt 6.8.3) - Windows](BuildInstructions/Build-Windows-Qt6.8.3.md)


### Ubuntu Linux:

AIPlaysAll's workflow builds a Linux version with every change (experimental: [docs/LINUX-MAC.md](../docs/LINUX-MAC.md)); its steps are in [aiplaysall-linux-mac.yml](../.github/workflows/aiplaysall-linux-mac.yml). Pokémon Automation's own instructions, with its remark that the video display flickers:

- [How to Build (Qt 6.8.2) - Ubuntu](BuildInstructions/Build-Ubuntu-Qt6.8.2.md)

### Mac:

- [Compiling for Mac](BuildInstructions/CompilingForMac.md). AIPlaysAll's own Mac build comes from the same workflow, for each beta and stable build.

## Developer guide

https://github.com/PokemonAutomation/ComputerControl/blob/master/Wiki/Developer/README.md

