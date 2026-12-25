<p align="center">
  <a href="https://github.com/BilodeauIsADev/LunaLight/actions/workflows/xbox-dev-build.yml">
    <img src=".github/assets/lunalight-banner.png" alt="Lunalight: Stream your PC games to Xbox" width="100%">
  </a>
</p>

<p align="center">
  <b>A Moonlight fork for Xbox One and Xbox Series X|S with a dark, controller-first UI.</b><br>
  Stream your PC games to the couch with Sunshine, Vibeshine, or GeForce Experience.
</p>

<p align="center">
  <a href="https://github.com/BilodeauIsADev/LunaLight/actions/workflows/xbox-dev-build.yml"><img src="https://img.shields.io/badge/Xbox%20Dev%20Builds-GitHub%20Actions-2088FF?style=for-the-badge&logo=githubactions&logoColor=white" alt="Xbox Dev Builds on GitHub Actions"></a>
  <img src="https://img.shields.io/badge/Xbox%20One%20%7C%20Series%20X%7CS-107C10?style=for-the-badge" alt="Xbox One and Xbox Series X|S">
  <img src="https://img.shields.io/badge/Built%20with-C%2B%2B%20%2F%20DirectX-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="Built with C++ and DirectX">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPL%20v3-A42E2B?style=for-the-badge&logo=gnu&logoColor=white" alt="GPL v3 License"></a>
</p>

Pair your gaming PC, wake it from sleep, and launch your library with a controller.
Lunalight forks [Moonlight UWP](https://github.com/TheElixZammuto/moonlight-xbox) with a
dark interface built around square game covers, ambient artwork, and per-host
presets. Stream over H.264, HEVC, or the PyroWave D3D12 compute decoder on Xbox Series X|S.

## Browse from the couch

- **Resume or play.** The Library opens on the running game or your most recent title. Moving across the shelf updates the game logo, wide background, and launch action. Artwork comes from [SteamGridDB](https://www.steamgriddb.com/), with the game title and host box art as fallbacks.
- **Recently played first.** The shelf shows up to six other recently played games. Select **All games** to browse the full library alphabetically, then press **B** to return to the shelf. Press **View** on long libraries to jump by letter.
- **Controller-first navigation.** Switch between **HOSTS**, **LIBRARY**, and **SETTINGS** with **LB** and **RB**, page the shelf with **LT** and **RT**, and pair or test connections without leaving the gamepad. System reduced-motion settings disable UI animations automatically.

## Wake and sign in

Focus a sleeping paired PC on **HOSTS** and press **X** to wake it over Wake-on-LAN and
enter your Windows PIN directly on Xbox.

- **Lock-screen PIN over Remote Input.** With [Vibeshine](https://github.com/Nonary/vibeshine)'s **REMOTE INPUT** service running, Lunalight waits for the host to come online, dismisses the lock screen, and submits your 4–127 digit PIN without opening the desktop stream.
- **Streamed sign-in fallback.** Choose **SIGN IN TO PC** from **Y** on a focused PC, or **VIEW PC SIGN-IN** from the prompt, to open a streamed view with the controller keyboard for passwords, account selection, or checking Windows.
- **No stored PINs.** Lunalight never saves or logs your PIN, clears the input on submit or cancel, overwrites its temporary buffer on disconnect, and never retries automatically.

See [wake and sign-in setup](docs/wake-and-sign-in.md) for Vibeshine, BIOS, and Windows Ethernet adapter configuration.

## Stream at console quality

- **Presets and per-host video.** Pick **Best quality**, **Balanced**, or **Low latency** in **SETTINGS › VIDEO**, or configure resolution (720p up to 4K), frame rate (30, 60, or 120 FPS), bitrate, 10-bit HDR, intra refresh, periodic refresh, direct decoder rendering, and **Immediate** or **Display-locked** frame pacing per PC.
- **PyroWave on Xbox Series X|S.** Includes the D3D12 compute decoder from Andy Grundman's [1.19.0-pre1](https://github.com/andygrundman/moonlight-xbox/releases/tag/1.19.0-pre1) work. When a compatible host advertises it, select **PyroWave 4:2:0** or **PyroWave 4:4:4** in **SETTINGS › VIDEO** with packet size **1392**.
- **Surround audio and Control Center.** Supports Stereo, Surround 5.1, and Surround 7.1 with an adjustable 10–50 ms audio buffer. Press **View + Menu** during a stream for mouse mode, the on-screen keyboard, sending the Xbox guide button, toggling HDR (**Win+Alt+B**), resetting the decoder, and performance stats or graphs.
- **Gamepad and keyboard input.** Passes through multiple Xbox controllers with rumble and battery reporting, supports hardware keyboards, and includes a controller-driven mouse mode with **RB** slow-aim precision.

## Install on Xbox

Lunalight is not on the Microsoft Store. Sideload it in Xbox Dev Mode:

1. [Enable Dev Mode](https://learn.microsoft.com/en-us/windows/uwp/xbox-apps/devkit-activation) on your Xbox.
2. Download a package artifact from [GitHub Actions](https://github.com/BilodeauIsADev/LunaLight/actions/workflows/xbox-dev-build.yml), or build locally on Windows.
3. In the Xbox Device Portal, install `moonlight-xbox-dx.msixbundle` and add its x64 dependencies `Microsoft.UI.Xaml.2.7.appx` and `Microsoft.VCLibs.x64.14.00.appx` from the same build.
4. Start [Sunshine](https://github.com/LizardByte/sunshine), [Vibeshine](https://github.com/Nonary/vibeshine), or GeForce Experience on your PC, open Lunalight on Xbox, pick your PC (or add it by IP), pair, and launch a game.

## Controls

| Action | Controller |
| --- | --- |
| Switch tabs (**HOSTS**, **LIBRARY**, **SETTINGS**) | LB / RB |
| Page the game shelf | LT / RT |
| Jump to letter (**LIBRARY**) | View |
| Wake and sign in (**HOSTS**) / Close running game (**LIBRARY**) | X |
| PC options (**HOSTS**) / Stream settings (**LIBRARY**) | Y |
| App settings (**HOSTS**) | Menu |
| Open Control Center (in stream) | View + Menu |
| Mouse mode: move, scroll, precision aim | Left stick, Right stick, hold RB |
| Mouse mode: left click, right click, keyboard, Xbox button | A or LT, X or RT, Y, B |
| On-screen keyboard: backspace, space, arrows, Enter, close | X, Y, LB / RB, Menu, B |

> [!NOTE]
> Lunalight is in early development. Hardware mice are not supported due to UWP limits. H.264 is capped at 1080p60 SDR, and HDR requires 4K output enabled in Xbox Video Modes. PyroWave requires an Xbox Series S or Series X, wired gigabit Ethernet, packet size **1392**, and a host that advertises PyroWave support; Xbox One consoles cannot run the compute decoder.

## Building from source

Lunalight is built with Visual Studio 2022 (v143 C++ UWP toolset, Windows 10 SDK 10.0.19041.0), vcpkg (`x64-uwp`), and CMake for the portable C++17 test suite.

```sh
git submodule update --init --recursive               # fetch third-party dependencies and compiled PyroWave shaders
./setup-dev.ps1                                       # Windows: bootstrap vcpkg, install x64-uwp libs, generate projects and dev cert
cp SteamGridDbKey.h.example SteamGridDbKey.h          # optional: add a SteamGridDB API key (gitignored; CI uses STEAMGRIDDB_API_KEY)
cmake -S tests -B tests/build                         # configure portable regression tests (no Windows or Xbox needed)
cmake --build tests/build --config Debug              # build portable tests
ctest --test-dir tests/build -C Debug --output-on-failure  # run portable tests
python3 tools/generate-brand-assets.py                # regenerate tiles, splash screens, and README banner (Pillow + Ubuntu Sans)
```

After running `./setup-dev.ps1` on Windows, open `moonlight-xbox-dx.sln` in Visual Studio 2022 and build `enet`, `moonlight-common-c`, `gamestream`, and the UWP app project.

Further documentation lives in [`docs/`](docs) and the repo root: [wake and sign-in](docs/wake-and-sign-in.md), [reconnect freeze investigation](docs/reconnect-freeze.md), [portable tests and console checks](tests/README.md), and [Tracy profiling](Tracy-Profiling.md).

## Credits

Lunalight is a fork of [Moonlight UWP](https://github.com/TheElixZammuto/moonlight-xbox) by TheElixZammuto and contributors, incorporating PyroWave D3D12 work from Andy Grundman ([1.19.0-pre1](https://github.com/andygrundman/moonlight-xbox/releases/tag/1.19.0-pre1)). Streaming and decoding rely on [moonlight-common-c](https://github.com/moonlight-stream/moonlight-common-c), [PyroWave](https://github.com/andygrundman/pyrowave), [FFmpeg](https://ffmpeg.org/), [DirectXTK](https://github.com/microsoft/DirectXTK), [Dear ImGui](https://github.com/ocornut/imgui), [Opus](https://opus-codec.org/), [OpenSSL](https://www.openssl.org/), [curl](https://curl.se/), [nlohmann/json](https://github.com/nlohmann/json), and [Tracy](https://github.com/wolfpld/tracy). Square covers, game logos, and wide artwork come from [SteamGridDB](https://www.steamgriddb.com/). Bundled fonts are Noto Sans under the SIL Open Font License 1.1 ([`Assets/Font/NotoSans-OFL.txt`](Assets/Font/NotoSans-OFL.txt)) and ModeSeven; brand assets are rendered with Ubuntu Sans via [`tools/generate-brand-assets.py`](tools/generate-brand-assets.py). Licensed under the GNU General Public License v3.0 ([`LICENSE`](LICENSE)).
