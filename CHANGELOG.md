# Changelog

## 0.3.0 (pre-release)

**New**
* Guitar mapping in the launcher (Linux: Settings > Guitar mapping; Windows: the Guitar mapping button), for guitars whose whammy, tilt or buttons the game does not see (a PS3
  Les Paul, for one): pick the controller, press each fret and strum when asked, push the whammy and raise the neck; try it live, save.
  The game reads that controller through the map from its next start (`guitar_maps.ini` next to `gh2.toml`). The mapper opens filled in
  with how the game reads the guitar already, so only the controls that are wrong need to be learned again (choose their row). When a
  guitar without a mapping is plugged in, the launcher's Home offers "Check your guitar" (Linux). Xbox 360 guitars need no mapping.
  On Windows the button opens the same screen in a window of its own (`gh2.exe --guitar-mapper`), once the game is built.
* Windows 11 source build (clang + lld-link, Vulkan): `scripts/windows/`, `native/platform/os` (operating-system services behind one API), a Win32 window surface, Windows guest memory (placeholders and a pagefile-backed section) and file access. It reaches the title screen at 60 fps. See *Building on Windows* in the README.
* Windows installer and launcher: `reGH2-Setup-<version>.exe` (Inno Setup, per-user, no administrator rights) installs the launcher, the game's host prebuilt (`host\`: `gh2.exe` and the DLLs it loads, made by `gh2win.py make-host`) and the tools that build the rest (llvm-mingw, Ninja, Python with Tk, the SDK's code generator, the shader tools); the launcher translates the player's own `default.xex` and compiles only the game module `gh2game.dll` (`scripts/gh2install/win.py`), with nothing downloaded and nothing from Microsoft to install; it checks for a Vulkan driver; the install shows the compile live (step, file, elapsed time, estimate, the compiler's output); and it updates itself from the release's `Setup.exe` (checked against `SHA256SUMS.txt`). Built by `packaging/windows/make-installer.ps1`. A development checkout without a prebuilt host still builds everything (`gh2win.py build --full`, CMake + Visual Studio's C++ tools).
* Windows game module: with `GH2_GAME_MODULE` (on by default on Windows) the generated game code is built as `gh2game.dll` with llvm-mingw (clang, lld, libc++ and mingw-w64, all redistributable) and loaded by `gh2.exe` at start. Only plain C crosses between the two: the runtime services, the 179 kernel imports, the 916 game functions the hooks replace and their original code, checked by a handshake (contract version, `PPCContext` layout, the hash of both lists). See `native/rt/module`, `native/tools/gen_module_stubs.py` and `native/tools/build_game_module.py`. Linux is unchanged (the option is off there).
* SDK patches 0012 (an exported setter for the runtime's current thread) and 0013 (one shared SDL3 library) for the Windows build; they apply on Linux too.
* `.gitattributes`: patches and shell scripts stay LF in Windows checkouts.
* New launcher (Linux): opening the AppImage shows a stage with a scrolling note highway and the screens Home (Play, version, saves, updates,
  problem report, rebuild), Setup (choose or drop your game copy, build), the build's progress (stages, percentage, the last log lines, Cancel)
  and Settings (resolution, anti-aliasing, start-up, fullscreen, guitars first, FPS counter; the same file as the F2 menu). It is a mode of the
  game host (`gh2 --launcher`): Vulkan through the native renderer, Dear ImGui, navigation by mouse, keyboard, gamepad or guitar (strum moves,
  green chooses, red goes back). Fonts: New Rocker and Barlow Condensed (SIL OFL 1.1). The classic Tk launcher stays: `reGH2-x86_64.AppImage tk`.
* Linux game module and prebuilt host: the AppImage ships the game host already built (`usr/host`: `gh2`, its GPU plugin and the runtime;
  `packaging/make-host.sh`), and the player's PC only translates `default.xex` and compiles the game code as `libgh2game.so` (the same
  handshake as `gh2game.dll` on Windows; `native/tools/build_game_module.py --os linux`, no CMake). Measured on the development PC: install
  113 s -> 78 s, 192 -> 109 compile steps; AppImage 231 -> 183 MB (CMake and most of the SDK left out). Games installed by an older version
  are rebuilt once (Rebuild the game). `install --full` keeps the whole CMake build (development, packaging).
* Faster texture checks on Linux (contributed by luisboch, PR #1): the guest's writes to texture pages are tracked, so textures are no longer hashed every
  frame (a song on an i5-1235U with Iris Xe went from 49-56 to 59-60 fps). `GH2_TEX_WATCH=0` turns it off. Linux x86-64 only; Windows keeps hashing as before.

**Fixed**
* Guitar mapping: the tilt could be learned from the wrong axis, and reversed (raising the neck turned star power off). The mapper took the first axis
  that moved and kept the farthest point it swung through; it now waits for you to hold still and takes the axis that moved most. It also gives you 4 s to
  take the guitar as you play before it asks you to raise the neck. A map saved before this: learn "Tilt" again, or remove it.
* Windows: motion was uneven at 60 fps on monitors with variable refresh (FreeSync, G-Sync), which show each frame the moment it is delivered. The game's 60 Hz
  vertical-blank clock polled with 1 ms sleeps that Windows ends 1 to 2 ms late, so frames went out up to 2 ms early or late. The clock now sleeps to each tick's own time
  (high-resolution timer and a short spin, raised priority; `GH2_VBLANK_PRECISE=0` restores the old polling). Measured on the monitor itself during a song (180 Hz FreeSync):
  the spread of the time between frames went from 1.3-2.0 ms to 0.95 ms, and frames shorter than 14 ms or longer than 19.5 ms from 10-36 per 10 s to none. The rest comes
  from the time each frame takes to draw; pacing the presentation itself is left for a later version.
  The same clock now runs on Linux, where the 1 ms polling alone made each tick up to 1 ms late (the sleeps themselves are accurate there). Measured during a song
  (autostart Quick Play, three runs each way): the spread of the time between presented frames went from 0.43 ms to 0.11 ms (99% of them within 16.45-16.85 ms instead
  of 15.67-17.08 ms). On a fixed-refresh monitor (180 Hz here, no VRR) that means far fewer frames held for 2 or 4 refreshes instead of 3 (estimated from the timings:
  82-88 -> 24-26 per 25 s). Cost: about 3% of one core for the short spin. `GH2_PRESENT_DUMP=<file>` writes the time and interval of every presented frame.
* Windows: uneven motion in the installed game that the development build did not have. The installer turns the guest's spin-wait hint (`db16cyc`) into a call
  that, after a while of spinning, sleeps 30 us per hint; Windows' shortest sleep lasts about 0.5 ms (measured: 513 us median), so a thread waiting on a lock
  answered late and frames came out unevenly. On Windows the hint now only pauses and yields (`GH2_SPIN_SLEEP_US` still sets a sleep). Found by blind A/B runs
  on the 180 Hz FreeSync monitor: the installed game was picked as the uneven one every time, and with the sleep off it could not be told apart. Linux is unchanged.
* Windows: every controller was read twice (our reader and the SDK's XInput driver), so one guitar was player 1 and player 2 at the same time.
* Linux: stutter when a menu screen loads (frames of up to 0.15 s). Every guest allocation that committed memory inside an existing reservation made the runtime read and parse all of /proc/self/maps to check the range; SDK patch 0014 checks it one mapping at a time with the PROCMAP_QUERY lookup (or the protection table on kernels older than 6.11). Measured on the autostart run: longest menu frame 151-159 ms -> 46-56 ms, the 61 ms frame at the start of the song is gone. Windows was never affected.
* Stutter the first time a scene is shown (the first song in a venue: frames of up to 0.8 s while the driver compiled hundreds of new pipelines one by one inside the frame). New pipelines are now compiled by a pool of threads, side by side; a frame waits for them 8 ms at most and draws the objects whose pipeline is not ready yet from the next frames on (`native/gfx/render/pipelines.cpp`; `GH2_PIPELINE_ASYNC=0` restores the old behaviour, `GH2_PIPELINE_WAIT_MS` sets the wait). The same renderer runs on Linux and Windows. Measured on Linux (autostart Quick Play, first start with empty pipeline and driver caches): longest frame 385 ms -> 47 ms (the 47 ms is the song's textures loading), and the 7 frames of 21-42 ms after the song loaded are gone; 60 fps from 10 s on. The price: some objects are drawn one frame late the first time (5337 draws in that run).
* No sound device (none plugged in, or only a monitor's that went to sleep): the game crashed a second after starting, because the audio output failed to open and the game does not survive a failed audio driver. The sink now consumes the frames with its software clock (silent, at the right speed) and looks for a device every 2 s: plugging one in (or waking the monitor) brings the sound in without a restart. A device lost while playing was already handled by SDL3 (the stream keeps time silently and follows the new default device). `GH2_TEST_AUDIO_LATE=N` pretends there is no device for N seconds (`native/platform/audio_sdl3/audio_sink.cpp`).

## 0.2.1 (pre-release)

**Fixed**
* The application-menu entry and the desktop icon started the downloaded AppImage, so deleting it (or moving it away) stopped the game from opening. The installer now keeps a copy of the AppImage in the install folder (`~/.local/share/gh2-recomp/reGH2-x86_64.AppImage`, 231 MB) and the shortcuts start that copy. It is refreshed when a newer AppImage is run and removed by the uninstaller. To get this on an existing install, open the new AppImage once.

## 0.2.0 (pre-release)

The game now runs on this project's own runtime and renderer instead of the emulation layers of the ReXGlue SDK.
The SDK stays as the code generator and the application shell (window, menus, saves, achievements, DLC).

**New**
* Native runtime: kernel services, memory, threads, file access and synchronisation (`native/kernel`, `native/rt`).
* Native Vulkan renderer with the game's shaders translated from your copy (XenosRecomp): internal resolution 720p to 4K, MSAA, anisotropic filtering, vertical sync, screenshots (F9).
* Native audio and controllers on SDL3, with small adaptive audio buffers.
* Guitar and gamepad navigation of the in-game options (hold START + BACK).
* The shader cache is made automatically on the first start (about 15 s, with a progress window); the AppImage carries every tool it needs.
* Fixes found by testing: broken crowd and notes with some MSAA/resolution settings, a blur artefact at 4K, star-power sparkle squares, the sun of one stage's intro drawn over the curtain, helper processes left running when the game is closed during the first-start build.

**Known limits**: see the README (one test machine; Quick Play tested most).

## 0.1.2

First pre-release, on the ReXGlue SDK's emulation runtime.
