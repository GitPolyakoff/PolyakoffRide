![PolyakoffPark panel](Menu.png)

# PolyakoffPark

A small C++ plugin for Euro Truck Simulator 2 on Windows x64.

## Install

Close ETS2 and drop `PolyakoffPark.dll` into `bin/win_x64/plugins/` inside your game folder. Create `plugins` if it's missing. Start the game and press **Ctrl + Shift + F9** to open the panel.

## Build

Open `PolyakoffPark.sln` in Visual Studio 2022 with **Desktop development with C++** and a Windows SDK installed. Select **Release | x64** and press **Ctrl + Shift + B**.

The output is `build/x64/Release/PolyakoffPark.dll`. That's the only file you need to copy into the game.

## How it works

### Where the DLL runs

ETS2 loads the DLL into its own process and calls `scs_telemetry_init` in [plugin.cpp](plugin.cpp). It registers four callbacks through the SCS Telemetry SDK for start, pause, frame start and frame end. They all go through `tick()`. While the simulation is running, both frame events call `park::frame()`.

The SDK provides the callbacks and the game log. The actual light changes come from direct writes to the truck's live data. The DLL shares the game's address space, so it can read and write those fields through C++ pointers. It doesn't edit the executable on disk.

### What gets read and written

[signals.h](signals.h) holds the memory layouts and update logic. There's no list of supported game versions. At startup the plugin checks that it's running inside the x64 game executable, that the manager pointer fits inside the image and that a short block of code matches what it expects. If that check fails, the panel shows **LAYOUT** and the plugin skips memory updates.

Each frame, the plugin follows the manager pointer to the current truck. It checks the truck and timer type pointers and reads the blink durations before applying an effect. The offsets are still fixed. An update can move a field even if the manager pointer stays the same, so the checks can't guarantee compatibility with every build.

| Field | What the plugin does |
| --- | --- |
| `Truck::powered` | Reads the ignition state before starting the strobe. |
| `Timer::lit` and `Timer::dark` | Reads the game's blink durations and checks their range. |
| `Truck::flags` | Reads the hazard bit. Strobe mode changes only the three indicator and hazard bits, preserving the rest of the byte. |
| `Truck::elapsed` | Resets the blink timer to zero while an effect is active, keeping the selected lights in the lit phase. |

The strobe uses elapsed time from `GetTickCount64()` to pick a side. When it stops, `Session::release()` restores the saved bits only if the same truck still has the last value the plugin wrote. If the truck changes, the old session is discarded. The game advances the blink timer again once the plugin stops resetting it.

### Panel and dependencies

The panel runs on a separate thread. It shares settings and status with the frame callbacks through atomics. [software.h](software.h) draws Dear ImGui triangles into a CPU pixel buffer and displays it in a Win32 window through GDI. Closing the panel leaves the frame callbacks running. On shutdown the DLL stops the UI thread and requests one last update with both effects off.

The [vendor](vendor) folder includes the SCS Telemetry SDK headers (API 1.01) and Dear ImGui. The project uses C++17 and links the MSVC runtime statically. [notices.rc](notices.rc) embeds the [third-party notices](THIRD-PARTY.txt) in the DLL.

### Multiplayer

I tested this with a friend on TrucklineMP. They could see all the lighting changes I tried, including the steady indicators and the alternating strobe.

The DLL only writes to my copy of the game. It doesn't send packets or talk to the server directly. My guess is that TrucklineMP already syncs some of the truck's light state, so changes to that state can show up on another player's screen.

### What about anti-cheat?

I didn't get a warning or a kick during that test. That's all I could verify from my side. The plugin runs inside ETS2 and writes to game memory directly. The SDK gives it frame callbacks, but it doesn't tell me how TrucklineMP treats those writes.

Seeing the lights on another client tells us something about sync. It doesn't tell us what the anti-cheat noticed, logged or decided to act on. I have no evidence that it only checks external programs, and I wouldn't take one session as proof that the plugin is approved.
