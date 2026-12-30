<h1 align="center">PolyakoffPark</h1>

<p align="center">
  <strong>Euro Truck Simulator 2</strong> &nbsp;·&nbsp; Windows x64 &nbsp;·&nbsp;
  <a href="https://github.com/GitPolyakoff/PolyakoffPark/releases/latest">Download the latest release</a>
</p>

> **Heads up:** This plugin changes game memory while ETS2 is running. I made it for fun. Please don't overdo it, especially in multiplayer, and don't use it to mess with other players.

Turn on your hazards to keep both indicators lit, or switch to strobe mode to flash them left and right. Drag the slider to change how long each side stays on.

<p align="center">
  <img src="Menu.png" alt="PolyakoffPark menu with American parking, indicator strobe and the switch interval slider" width="344">
</p>

<p align="center">
  <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>F9</kbd> &nbsp; Toggle menu
</p>

**Stock** turns both effects off. **Hide** closes the menu and leaves the lights as they are.

## Install

Close ETS2 and drop `PolyakoffPark.dll` into `bin/win_x64/plugins/` inside your game folder. Create `plugins` if it's missing. Start the game and press **Ctrl + Shift + F9** to open the panel.

## Build

Open `PolyakoffPark.sln` in Visual Studio 2022 with **Desktop development with C++** and a Windows SDK installed. Select **Release | x64** and press **Ctrl + Shift + B**.

The output is `build/x64/Release/PolyakoffPark.dll`. That's the only file you need to copy into the game.

---

<details>
<summary><strong>For developers · Memory layout and offsets</strong></summary>

Both modes use the same truck data. These are field addresses from [signals.h](signals.h), not function entry points. Start with the loaded base address of `eurotrucks2.exe`. For each pointer row, read the pointer at that address before following the next offset.

| Field | Address | Type | Access |
| --- | --- | --- | --- |
| Game manager | `base + 0x3717168` | Pointer | Read |
| Current truck | `manager + 0x31B0` | Pointer | Read |
| Blink timer | `truck + 0x20` | Pointer | Read |
| Ignition | `truck + 0x1BC` | Byte | Read |
| Indicator and hazard flags | `truck + 0x24C` | Byte | Read / write |
| Elapsed blink time | `truck + 0x25C` | Float | Write |
| Dark phase duration | `timer + 0xD0` | Float | Read |
| Lit phase duration | `timer + 0xD4` | Float | Read |

**American parking** holds the blink timer at zero while the hazard flag is set. **Indicator strobe** also alternates the two indicator bits. The slider sets the interval in the plugin and leaves the game's phase durations alone.

Offsets can change after an ETS2 update. If the startup check fails, the panel shows `LAYOUT` and the plugin skips memory updates.

</details>
