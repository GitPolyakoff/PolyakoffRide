<h1 align="center">PolyakoffRide</h1>

<p align="center">
  <strong>Euro Truck Simulator 2</strong> &nbsp;·&nbsp; Windows x64 &nbsp;·&nbsp;
  <a href="https://github.com/GitPolyakoff/PolyakoffRide/releases/latest">Download the latest release</a>
</p>

> **Heads up:** I don't recommend using PolyakoffRide in multiplayer. It changes game memory, can disrupt other players' sessions, and server moderators may consider it cheating. If you use it in multiplayer, you do so at your own risk.

<p align="center">
  <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>F9</kbd> &nbsp; Toggle menu
</p>

## In game

| Truck & trailer | American parking |
| :---: | :---: |
| [![Scania and trailer with the PolyakoffRide panel open](screenshots/InGame.png)](screenshots/InGame.png) | [![Front view of the Scania with both indicators lit](screenshots/AmericanParking.png)](screenshots/AmericanParking.png) |
| **Lowered** | **Raised** |
| [![Side view with the truck and trailer lowered](screenshots/Lowered.png)](screenshots/Lowered.png) | [![Side view with the truck and trailer raised](screenshots/Raised.png)](screenshots/Raised.png) |

**Indicators & hazards** lets you keep both indicators lit with the hazards on or alternate between left and right. Drag the slider to set the time per side.

**Suspension** lets you adjust the front and rear of the truck and the rear of the trailer. Tap or hold the arrows to go from **0.20x to 10.00x**. Blue values show your adjustments. Actual ground clearance depends on the chassis.

<details>
<summary><strong>Menu &amp; console</strong></summary>

| Controls | Game console |
| :---: | :---: |
| [![PolyakoffRide controls and default settings](screenshots/Menu.png)](screenshots/Menu.png) | [![Console showing light switches and suspension adjustments](screenshots/Console.png)](screenshots/Console.png) |

**Reset height** tries to restore the previous heights. **Stock** also turns off both lighting effects. **Hide** closes the panel and keeps your settings.

Look for `[PolyakoffRide]` in the console to see each adjustment.

</details>

## Install

Close ETS2. If you have `PolyakoffPark.dll`, move it out of the plugins folder first. Drop `PolyakoffRide.dll` into `bin/win_x64/plugins/` inside your game folder. Create `plugins` if it's missing. Start the game and press **Ctrl + Shift + F9** to open the panel.

## Build

Open `PolyakoffRide.sln` in Visual Studio 2022 with **Desktop development with C++** and a Windows SDK installed. Select **Release | x64** and press **Ctrl + Shift + B**.

The output is `build/x64/Release/PolyakoffRide.dll`. That's the only file you need to copy into the game.

---

<details>
<summary><strong>For developers · Memory layout and offsets</strong></summary>

See [signals.h](signals.h) for the indicators and [suspension.h](suspension.h) for ride height. Start with the loaded base address of `eurotrucks2.exe`. For each pointer row, read the pointer at that address before following the next offset.

| Field | Address | Type | Access |
| --- | --- | --- | --- |
| Game manager | `base + 0x3717168` | Pointer | Read |
| Player controller | `manager + 0x31B0` | Pointer | Read |
| Blink timer | `controller + 0x20` | Pointer | Read |
| Ignition | `controller + 0x1BC` | Byte | Read |
| Indicator and hazard flags | `controller + 0x24C` | Byte | Read / write |
| Elapsed blink time | `controller + 0x25C` | Float | Write |
| Dark phase duration | `timer + 0xD0` | Float | Read |
| Lit phase duration | `timer + 0xD4` | Float | Read |
| Truck | `controller + 0x18` | Pointer | Read |
| Attached trailer | `truck + 0x1580` | Pointer | Read |
| Trailer cross-check | `controller + 0xC8` | Pointer | Read |
| Chassis | `vehicle + 0x1F8` | Pointer | Read |
| Front height | `truck + 0x4D0` | Float | Read / write |
| Rear height | `vehicle + 0x4D4` | Float | Read / write |
| Height update flag | `vehicle + 0x258` | Byte | Write |

Here `vehicle` means the truck or attached trailer. The height numbers are game coefficients, not measurements of ground clearance.

**American parking** holds the blink timer at zero while the hazard flag is set. **Indicator strobe** also alternates the two indicator bits. The slider sets the interval in the plugin and leaves the game's phase durations alone.

Offsets can change after an ETS2 update. If the startup check fails, the panel shows `LAYOUT` and the plugin skips memory updates.

</details>
