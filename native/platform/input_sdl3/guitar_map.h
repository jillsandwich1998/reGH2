// gh2plat guitar map: a player-made mapping from a joystick's raw controls (buttons, hats, axes) to the XInput guitar the game
// expects. For instruments SDL reads in a layout the game does not understand (a PS3 Les Paul's whammy and tilt are on other axes,
// with other ranges, than an Xbox 360 guitar's). The launcher's mapper writes the file; the input core applies it.
//
// The game's convention (FACT, the X-plorer through xpad and hooks_input.cpp): frets green A, red B, yellow Y, blue X, orange LB;
// strum = d-pad up/down; whammy = right stick X, tilt = right stick Y, both -32768 at rest and 32767 at full.
//
// Pure C++ (no SDL), so the selftest covers it. File: an INI-like text file, one section per device:
//   [<SDL GUID>]
//   name = Guitar Hero3 for PlayStation (R) 3
//   ids = 12ba:0100
//   green = b1
//   strum_up = h0.up
//   whammy = a2 -32768 32767     (axis, value at rest, value at full)
//   tilt = a3 0 12000
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "snapshot_slot.h"

namespace gh2plat {

enum class MapOutput : uint8_t {
  kGreen, kRed, kYellow, kBlue, kOrange, kStrumUp, kStrumDown, kStart, kBack, kDpadLeft, kDpadRight, kWhammy, kTilt, kCount
};
constexpr int kMapOutputs = static_cast<int>(MapOutput::kCount);

const char* MapOutputKey(MapOutput o);    // "green", "strum_up", ... (the file's keys)
const char* MapOutputLabel(MapOutput o);  // "Green fret", "Strum up", ... (for the mapper)
inline bool MapOutputIsAnalog(MapOutput o) { return o == MapOutput::kWhammy || o == MapOutput::kTilt; }

struct MapSource {
  enum Kind : uint8_t { kNone, kButton, kHat, kAxis };
  Kind kind = kNone;
  uint8_t index = 0;    // button / hat / axis number
  uint8_t hat_mask = 0; // SDL_HAT_* bits: up 1, right 2, down 4, left 8
  int32_t rest = 0;     // axis value at rest
  int32_t full = 0;     // axis value at full (may be below rest: an inverted axis)
  bool operator==(const MapSource&) const = default;
};

struct GuitarMap {
  std::string guid;   // SDL joystick GUID (the key)
  std::string name;   // for people and the fallback match
  uint16_t vendor = 0, product = 0;
  std::array<MapSource, kMapOutputs> out{};
  bool operator==(const GuitarMap&) const = default;
};

// What the joystick reports, read raw (SDL_GetJoystickButton/Hat/Axis).
struct RawJoystick {
  static constexpr int kButtons = 64, kHats = 4, kAxes = 16;
  uint64_t buttons = 0;
  uint8_t hats[kHats] = {};
  int16_t axes[kAxes] = {};
  int num_buttons = 0, num_hats = 0, num_axes = 0;
};

std::vector<GuitarMap> ParseGuitarMaps(const std::string& text);
std::string SerializeGuitarMaps(const std::vector<GuitarMap>& maps);
std::vector<GuitarMap> LoadGuitarMaps(const std::string& path);           // empty when the file is missing or empty
bool SaveGuitarMaps(const std::string& path, const std::vector<GuitarMap>& maps);

// The map of this device: same GUID, else same vendor:product and name. nullptr when none.
const GuitarMap* FindGuitarMap(const std::vector<GuitarMap>& maps, const std::string& guid, uint16_t vendor, uint16_t product, const std::string& name);

// 0..1: how far a source is from rest towards full (buttons and hats: 0 or 1).
float SourceLevel(const MapSource& s, const RawJoystick& raw);
// The XInput guitar the game sees. Unmapped analog outputs stay at rest (-32768), like an idle X-plorer.
PadState ApplyGuitarMap(const GuitarMap& map, const RawJoystick& raw);

// The mapper's detection: the control that moved between `before` (taken when the prompt appeared) and `now`. A button newly
// pressed or a hat direction newly set wins; else (axis_threshold > 0) the axis that moved farthest, if by more than axis_threshold.
// For an axis, `rest` is its value in `before` and `full` its value now. The fret / strum prompts pass 0: a tilt sensor moves
// while the player reaches for a fret.
bool DetectSource(const RawJoystick& before, const RawJoystick& now, int axis_threshold, MapSource* out);

// The mapper's second half for the whammy and the tilt: DetectSource saw an axis move; this follows every axis until the player holds still
// and then picks the one that moved farthest. The first axis to move is not always the right one: an X-plorer's trigger axes (it has no
// triggers) move with the neck too, some the other way on the path (FACT, 2026-12-02: a5 was learned as an inverted tilt).
//   kPeak: an axis counts as far as it got (the whammy). kHeld: as far as it is now (the tilt: what it swings through does not count).
class AxisCapture {
 public:
  enum Mode : uint8_t { kPeak, kHeld };
  void Start(const RawJoystick& base, Mode mode, uint32_t excluded_axes);   // excluded: bit per axis that another learned control uses
  bool Update(const RawJoystick& now);   // true: still moving (another axis leads, or kHeld and the leading one moved), so start the wait again
  bool Result(int axis_threshold, MapSource* out) const;   // false: nothing is far enough from its base any more
  int leader() const { return leader_; }

 private:
  int Distance(int axis) const;
  RawJoystick base_, now_;
  int32_t peak_[RawJoystick::kAxes] = {};
  Mode mode_ = kPeak;
  uint32_t excluded_ = 0;
  int leader_ = -1;
  int32_t anchor_ = 0;
};

std::string DescribeSource(const MapSource& s);   // "button 3", "hat 0 up", "axis 2"

// The automatic map: what the core does today for a device without a map, written as a map, so the player can check it and fix one control.
// From SDL's gamepad mapping string ("<guid>,<name>,a:b0,b:b1,...,rightx:a3,righty:a4,..."): the face buttons, shoulders and d-pad as
// ReadGamepad turns them into XInput bits (a green, b red, y yellow, x blue, leftshoulder orange), rightx -> whammy as is and righty ->
// tilt negated (ReadGamepad gives the game ~righty). Axis modifiers: "aN~" inverted, "+aN"/"-aN" half axes. False when no output is found.
bool MapFromSdlMapping(const std::string& mapping, GuitarMap* out);
// The raw standard layout of ReadRaw (no SDL mapping): button i = SDL_GamepadButton i, hat 0 = d-pad (strum), axis 2 = whammy, axis 3 =
// tilt negated. With no hat the d-pad comes from buttons 11-14.
GuitarMap MapFromRawLayout(int num_hats);

}  // namespace gh2plat
