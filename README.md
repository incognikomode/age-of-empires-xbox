# Age of Empires: The Rise of Rome, 64-bit port code

Code and tools that turn the 32-bit source of [aoe1-decomp](https://github.com/dcostap/aoe1-decomp) into a native 64-bit program, for Windows and as an app for an **Xbox One in Dev Mode**. **You need your own copy of the game.**

![The main menu](screenshots/menu.jpg)

## Read this first

**The game's CD check is left in place.** The port has no access to disc drives yet, so single-player and the scenario editor stop at "You must insert a game CD". At the moment this is a technical project, not a way to play the game. Please don't open requests to remove the check.

Multiplayer and the intro movies are not supported.

## How it works

The game is 32-bit code, which an Xbox doesn't run. Its source is compiled to 32-bit WebAssembly, which `wasm2c` turns into C, and that is built as a normal 64-bit program. The game keeps its 32-bit world inside; outside it are Direct3D 11, XAudio2 and the file system.

- `port/guest`: the small stand-in for Windows that the game sees
- `port/host`: the real program around it, for the PC and the Xbox
- `port/tools`: the build steps, including a converter from x86 assembly to C

This repository has **no game files, no game code and no ready-made app**. `setup.sh` downloads the decompiled source, the compilers, [TinySoundFont](https://github.com/schellingb/TinySoundFont) and the [GeneralUser GS](https://github.com/mrbumpy409/GeneralUser-GS) sound bank from their own authors.

## Build

You need Windows, Git Bash, Python 3, PowerShell 7, the Visual Studio C++ build tools and Windows SDK 10.0.26100.

```bash
bash setup.sh     # once: downloads about 700 MB
bash build.sh     # makes build/pc/aoe.exe and build/Aoe.msix
build/pc/aoe.exe -root "C:/path/to/Age of Empires" -save save
```

## Licence and credits

The code written for this port is under the [MIT License](LICENSE). That doesn't cover what `setup.sh` downloads. aoe1-decomp is a reconstruction of Microsoft's game, and the rights to the game itself stay with Microsoft.

Unofficial fan project, not affiliated with or endorsed by Microsoft. Age of Empires is a trademark of Microsoft. The screenshot shows the original game's artwork, which belongs to its owner.
