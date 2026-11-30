// The "native" controller reader: the SDK's InputSystem keeps the policy (which device plays which player, merging, dead zones, the
// UI blockers of guest dialogs, the logo-skip watcher), but the devices are read by gh2plat's dedicated SDL3 thread
// (native/platform/input_sdl3) instead of the SDK's SDL driver, whose state is refreshed by the UI thread on every guest poll.
// `native` is the default (approved after the physical X-plorer test, 2026-10-24); `--input_reader=sdk` (REX_INPUT_READER=sdk, or input_reader = "sdk"
// in the config file) brings the SDK's SDL driver back.
#pragma once

#include <string>

namespace rex {
struct RuntimeConfig;
}

bool Gh2NativeInputSelected();
// Call from OnPreSetup: the input system the runtime creates gets the native driver and no SDK SDL driver.
void Gh2InstallNativeInput(rex::RuntimeConfig& config);
// Where the guitar maps live (the launcher's mapper writes them, the native reader applies them): GH2_GUITAR_MAPS if set, else
// guitar_maps.ini in `config_dir` (the directory of gh2.toml).
std::string Gh2GuitarMapPath(const std::string& config_dir);
// Call from OnConfigurePaths: the directory of the config file, for the native reader's guitar maps.
void Gh2NativeInputConfigDir(const std::string& config_dir);
