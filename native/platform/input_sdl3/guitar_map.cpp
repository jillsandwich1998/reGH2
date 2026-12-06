#include "guitar_map.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace gh2plat {

namespace {

// XInput button bits (XINPUT_GAMEPAD_*), as in input_core.cpp.
constexpr uint16_t kDpadUp = 0x0001, kDpadDown = 0x0002, kDpadLeft = 0x0004, kDpadRight = 0x0008, kStart = 0x0010, kBack = 0x0020,
                   kLeftShoulder = 0x0100, kA = 0x1000, kB = 0x2000, kX = 0x4000, kY = 0x8000;

struct OutputInfo {
  const char* key;
  const char* label;
  uint16_t bit;   // 0 for the analog outputs
};
constexpr OutputInfo kOutputs[kMapOutputs] = {
    {"green", "Green fret", kA},          {"red", "Red fret", kB},         {"yellow", "Yellow fret", kY},
    {"blue", "Blue fret", kX},            {"orange", "Orange fret", kLeftShoulder},
    {"strum_up", "Strum up", kDpadUp},    {"strum_down", "Strum down", kDpadDown},
    {"start", "Start", kStart},           {"back", "Select / star power", kBack},
    {"dpad_left", "D-pad left", kDpadLeft}, {"dpad_right", "D-pad right", kDpadRight},
    {"whammy", "Whammy bar", 0},          {"tilt", "Tilt (star power)", 0},
};

struct HatName {
  const char* name;
  uint8_t mask;
};
constexpr HatName kHatNames[] = {{"up", 1}, {"right", 2}, {"down", 4}, {"left", 8}};

std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
  return s.substr(a, b - a);
}

bool ParseSource(const std::string& text, MapSource* out) {
  MapSource s;
  const std::string t = Trim(text);
  if (t.empty() || t == "none") {
    *out = s;
    return true;
  }
  if (t[0] == 'b') {
    char* end = nullptr;
    const long i = std::strtol(t.c_str() + 1, &end, 10);
    if (end == t.c_str() + 1 || i < 0 || i >= RawJoystick::kButtons) return false;
    s.kind = MapSource::kButton;
    s.index = static_cast<uint8_t>(i);
  } else if (t[0] == 'h') {
    char* end = nullptr;
    const long i = std::strtol(t.c_str() + 1, &end, 10);
    if (end == t.c_str() + 1 || *end != '.' || i < 0 || i >= RawJoystick::kHats) return false;
    const std::string dir = end + 1;
    for (const HatName& h : kHatNames)
      if (dir == h.name) s.hat_mask = h.mask;
    if (!s.hat_mask) return false;
    s.kind = MapSource::kHat;
    s.index = static_cast<uint8_t>(i);
  } else if (t[0] == 'a') {
    std::istringstream in(t.substr(1));
    long i = -1, rest = 0, full = 0;
    if (!(in >> i >> rest >> full) || i < 0 || i >= RawJoystick::kAxes || rest == full) return false;
    s.kind = MapSource::kAxis;
    s.index = static_cast<uint8_t>(i);
    s.rest = static_cast<int32_t>(std::clamp<long>(rest, -32768, 32767));
    s.full = static_cast<int32_t>(std::clamp<long>(full, -32768, 32767));
    if (s.rest == s.full) return false;
  } else {
    return false;
  }
  *out = s;
  return true;
}

std::string SourceText(const MapSource& s) {
  char buf[64];
  switch (s.kind) {
    case MapSource::kButton: std::snprintf(buf, sizeof buf, "b%u", s.index); return buf;
    case MapSource::kHat:
      for (const HatName& h : kHatNames)
        if (s.hat_mask == h.mask) {
          std::snprintf(buf, sizeof buf, "h%u.%s", s.index, h.name);
          return buf;
        }
      return "none";
    case MapSource::kAxis: std::snprintf(buf, sizeof buf, "a%u %d %d", s.index, s.rest, s.full); return buf;
    default: return "none";
  }
}

}  // namespace

const char* MapOutputKey(MapOutput o) { return kOutputs[static_cast<int>(o)].key; }
const char* MapOutputLabel(MapOutput o) { return kOutputs[static_cast<int>(o)].label; }

std::vector<GuitarMap> ParseGuitarMaps(const std::string& text) {
  std::vector<GuitarMap> maps;
  std::istringstream in(text);
  GuitarMap* cur = nullptr;
  for (std::string line; std::getline(in, line);) {
    line = Trim(line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;
    if (line.front() == '[' && line.back() == ']') {
      maps.emplace_back();
      cur = &maps.back();
      cur->guid = Trim(line.substr(1, line.size() - 2));
      continue;
    }
    const size_t eq = line.find('=');
    if (!cur || eq == std::string::npos) continue;
    const std::string key = Trim(line.substr(0, eq)), value = Trim(line.substr(eq + 1));
    if (key == "name") {
      cur->name = value;
    } else if (key == "ids") {
      unsigned v = 0, p = 0;
      if (std::sscanf(value.c_str(), "%x:%x", &v, &p) == 2) cur->vendor = static_cast<uint16_t>(v), cur->product = static_cast<uint16_t>(p);
    } else {
      for (int i = 0; i < kMapOutputs; ++i)
        if (key == kOutputs[i].key) {
          MapSource s;
          if (ParseSource(value, &s)) cur->out[i] = s;
        }
    }
  }
  maps.erase(std::remove_if(maps.begin(), maps.end(), [](const GuitarMap& m) { return m.guid.empty(); }), maps.end());
  return maps;
}

std::string SerializeGuitarMaps(const std::vector<GuitarMap>& maps) {
  std::string text = "# Guitar mappings made by the reGH2 launcher (Guitar mapping). One section per controller (its SDL GUID).\n";
  for (const GuitarMap& m : maps) {
    char ids[16];
    std::snprintf(ids, sizeof ids, "%04x:%04x", m.vendor, m.product);
    text += "\n[" + m.guid + "]\nname = " + m.name + "\nids = " + ids + "\n";
    for (int i = 0; i < kMapOutputs; ++i)
      if (m.out[i].kind != MapSource::kNone) text += std::string(kOutputs[i].key) + " = " + SourceText(m.out[i]) + "\n";
  }
  return text;
}

std::vector<GuitarMap> LoadGuitarMaps(const std::string& path) {
  if (path.empty()) return {};
  std::ifstream f(path, std::ios::binary);
  if (!f) return {};
  std::stringstream s;
  s << f.rdbuf();
  return ParseGuitarMaps(s.str());
}

bool SaveGuitarMaps(const std::string& path, const std::vector<GuitarMap>& maps) {
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
  const std::string tmp = path + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << SerializeGuitarMaps(maps);
    if (!f) return false;
  }
  std::filesystem::rename(tmp, path, ec);
  return !ec;
}

const GuitarMap* FindGuitarMap(const std::vector<GuitarMap>& maps, const std::string& guid, uint16_t vendor, uint16_t product, const std::string& name) {
  for (const GuitarMap& m : maps)
    if (!guid.empty() && m.guid == guid) return &m;
  for (const GuitarMap& m : maps)
    if ((m.vendor || m.product) && m.vendor == vendor && m.product == product && m.name == name) return &m;
  return nullptr;
}

float SourceLevel(const MapSource& s, const RawJoystick& raw) {
  switch (s.kind) {
    case MapSource::kButton: return s.index < raw.num_buttons && (raw.buttons >> s.index & 1) ? 1.0f : 0.0f;
    case MapSource::kHat: return s.index < raw.num_hats && (raw.hats[s.index] & s.hat_mask) ? 1.0f : 0.0f;
    case MapSource::kAxis: {
      if (s.index >= raw.num_axes || s.full == s.rest) return 0.0f;
      const float f = float(raw.axes[s.index] - s.rest) / float(s.full - s.rest);
      return std::clamp(f, 0.0f, 1.0f);
    }
    default: return 0.0f;
  }
}

PadState ApplyGuitarMap(const GuitarMap& map, const RawJoystick& raw) {
  PadState p;
  for (int i = 0; i < kMapOutputs; ++i) {
    const MapSource& s = map.out[i];
    if (kOutputs[i].bit) {
      if (s.kind != MapSource::kNone && SourceLevel(s, raw) >= 0.5f) p.buttons |= kOutputs[i].bit;
      continue;
    }
    const int v = s.kind == MapSource::kNone ? -32768 : -32768 + static_cast<int>(SourceLevel(s, raw) * 65535.0f + 0.5f);
    const int16_t out = static_cast<int16_t>(std::clamp(v, -32768, 32767));
    if (static_cast<MapOutput>(i) == MapOutput::kWhammy) p.rx = out;
    else p.ry = out;
  }
  return p;
}

bool DetectSource(const RawJoystick& before, const RawJoystick& now, int axis_threshold, MapSource* out) {
  const uint64_t pressed = now.buttons & ~before.buttons;
  for (int b = 0; b < now.num_buttons && b < RawJoystick::kButtons; ++b)
    if (pressed >> b & 1) {
      *out = MapSource{MapSource::kButton, static_cast<uint8_t>(b), 0, 0, 0};
      return true;
    }
  for (int h = 0; h < now.num_hats && h < RawJoystick::kHats; ++h) {
    const uint8_t set = now.hats[h] & ~before.hats[h];
    for (const HatName& n : kHatNames)
      if (set & n.mask) {
        *out = MapSource{MapSource::kHat, static_cast<uint8_t>(h), n.mask, 0, 0};
        return true;
      }
  }
  if (axis_threshold <= 0) return false;
  int best = -1, best_delta = axis_threshold;
  for (int a = 0; a < now.num_axes && a < RawJoystick::kAxes; ++a) {
    const int d = std::abs(int(now.axes[a]) - int(before.axes[a]));
    if (d > best_delta) best = a, best_delta = d;
  }
  if (best < 0) return false;
  *out = MapSource{MapSource::kAxis, static_cast<uint8_t>(best), 0, before.axes[best], now.axes[best]};
  return true;
}

void AxisCapture::Start(const RawJoystick& base, Mode mode, uint32_t excluded_axes) {
  base_ = now_ = base;
  for (int a = 0; a < RawJoystick::kAxes; ++a) peak_[a] = base.axes[a];
  mode_ = mode;
  excluded_ = excluded_axes;
  leader_ = -1;
  anchor_ = 0;
}

int AxisCapture::Distance(int axis) const {
  return std::abs((mode_ == kPeak ? peak_[axis] : int32_t(now_.axes[axis])) - int32_t(base_.axes[axis]));
}

bool AxisCapture::Update(const RawJoystick& now) {
  constexpr int kNoise = 2500;   // an X-plorer held still moves its tilt by about 2000
  now_ = now;
  int best = leader_;
  for (int a = 0; a < now.num_axes && a < RawJoystick::kAxes; ++a) {
    if (excluded_ >> a & 1) continue;
    if (std::abs(int(now.axes[a]) - int(base_.axes[a])) > std::abs(peak_[a] - int(base_.axes[a]))) peak_[a] = now.axes[a];
    if (best < 0 || Distance(a) > Distance(best) + (best == leader_ ? kNoise : 0)) best = a;
  }
  if (best < 0) return false;
  const bool moved = mode_ == kHeld && std::abs(int(now.axes[best]) - anchor_) > kNoise;
  if (best == leader_ && !moved) return false;
  leader_ = best;
  anchor_ = now.axes[best];
  return true;
}

bool AxisCapture::Result(int axis_threshold, MapSource* out) const {
  if (leader_ < 0 || Distance(leader_) <= axis_threshold) return false;
  *out = MapSource{MapSource::kAxis, static_cast<uint8_t>(leader_), 0, base_.axes[leader_], mode_ == kPeak ? peak_[leader_] : int32_t(now_.axes[leader_])};
  return true;
}

bool MapFromSdlMapping(const std::string& mapping, GuitarMap* out) {
  struct Target {
    const char* sdl;
    MapOutput out;
  };
  static const Target kTargets[] = {
      {"a", MapOutput::kGreen},          {"b", MapOutput::kRed},          {"y", MapOutput::kYellow},       {"x", MapOutput::kBlue},
      {"leftshoulder", MapOutput::kOrange}, {"dpup", MapOutput::kStrumUp}, {"dpdown", MapOutput::kStrumDown}, {"start", MapOutput::kStart},
      {"back", MapOutput::kBack},        {"dpleft", MapOutput::kDpadLeft}, {"dpright", MapOutput::kDpadRight},
      {"rightx", MapOutput::kWhammy},    {"righty", MapOutput::kTilt},
  };
  std::vector<std::string> fields;
  std::istringstream in(mapping);
  for (std::string f; std::getline(in, f, ',');) fields.push_back(Trim(f));
  bool any = false;
  for (size_t i = 2; i < fields.size(); ++i) {
    const size_t colon = fields[i].find(':');
    if (colon == std::string::npos) continue;
    const std::string key = fields[i].substr(0, colon), value = fields[i].substr(colon + 1);
    const Target* t = nullptr;
    for (const Target& k : kTargets)
      if (key == k.sdl) t = &k;
    if (!t || value.empty()) continue;   // also "+rightx" style half outputs: not used by guitars
    MapSource s;
    if (value[0] == 'b') {
      const int b = std::atoi(value.c_str() + 1);
      if (b < 0 || b >= RawJoystick::kButtons) continue;
      s = {MapSource::kButton, static_cast<uint8_t>(b), 0, 0, 0};
    } else if (value[0] == 'h') {
      const size_t dot = value.find('.');
      if (dot == std::string::npos) continue;
      const int h = std::atoi(value.c_str() + 1), mask = std::atoi(value.c_str() + dot + 1);
      if (h < 0 || h >= RawJoystick::kHats || mask <= 0 || mask > 15) continue;
      s = {MapSource::kHat, static_cast<uint8_t>(h), static_cast<uint8_t>(mask), 0, 0};
    } else {
      // [+|-]aN[~]: the raw range that SDL turns into the output's full range
      size_t p = 0;
      char half = 0;
      if (value[p] == '+' || value[p] == '-') half = value[p++];
      if (p >= value.size() || value[p] != 'a') continue;
      const int a = std::atoi(value.c_str() + p + 1);
      if (a < 0 || a >= RawJoystick::kAxes) continue;
      const bool inverted = value.back() == '~';
      int32_t lo = half == '+' ? 0 : half == '-' ? 0 : -32768, hi = half == '+' ? 32767 : half == '-' ? -32768 : 32767;
      if (inverted) std::swap(lo, hi);
      if (t->out == MapOutput::kTilt) std::swap(lo, hi);   // the game gets ~righty
      s = {MapSource::kAxis, static_cast<uint8_t>(a), 0, lo, hi};
    }
    out->out[static_cast<int>(t->out)] = s;
    any = true;
  }
  return any;
}

GuitarMap MapFromRawLayout(int num_hats) {
  GuitarMap m;
  auto set = [&](MapOutput o, MapSource s) { m.out[static_cast<int>(o)] = s; };
  auto button = [](int b) { return MapSource{MapSource::kButton, static_cast<uint8_t>(b), 0, 0, 0}; };
  auto hat = [](uint8_t mask) { return MapSource{MapSource::kHat, 0, mask, 0, 0}; };
  set(MapOutput::kGreen, button(0));
  set(MapOutput::kRed, button(1));
  set(MapOutput::kBlue, button(2));
  set(MapOutput::kYellow, button(3));
  set(MapOutput::kBack, button(4));
  set(MapOutput::kStart, button(6));
  set(MapOutput::kOrange, button(9));
  set(MapOutput::kStrumUp, num_hats > 0 ? hat(1) : button(11));
  set(MapOutput::kStrumDown, num_hats > 0 ? hat(4) : button(12));
  set(MapOutput::kDpadLeft, num_hats > 0 ? hat(8) : button(13));
  set(MapOutput::kDpadRight, num_hats > 0 ? hat(2) : button(14));
  set(MapOutput::kWhammy, {MapSource::kAxis, 2, 0, -32768, 32767});
  set(MapOutput::kTilt, {MapSource::kAxis, 3, 0, 32767, -32768});
  return m;
}

std::string DescribeSource(const MapSource& s) {
  char buf[64];
  switch (s.kind) {
    case MapSource::kButton: std::snprintf(buf, sizeof buf, "button %u", s.index); return buf;
    case MapSource::kHat:
      for (const HatName& h : kHatNames)
        if (s.hat_mask == h.mask) {
          std::snprintf(buf, sizeof buf, "hat %u %s", s.index, h.name);
          return buf;
        }
      return "hat";
    case MapSource::kAxis: std::snprintf(buf, sizeof buf, "axis %u (%d to %d)", s.index, s.rest, s.full); return buf;
    default: return "not set";
  }
}

}  // namespace gh2plat
