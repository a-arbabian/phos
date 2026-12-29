#pragma once
#include <QSettings>
#include <algorithm>
#include <array>

struct Preset {
  const char *name;
  int tone, ink, gray;
};
constexpr std::array<Preset, 5> presets{{{"Paper", 25, 25, 100},
                                         {"Color", 20, 30, 55},
                                         {"Sunset", 50, 20, 100},
                                         {"Amber", 85, 15, 100},
                                         {"Ember", 100, 45, 100}}};
struct Slider {
  const char *key;
  const char *label;
  int initial;
};
constexpr std::array<Slider, 5> sliders{{{"tone", "Tone", 25},
                                         {"ink", "Ink", 25},
                                         {"gray", "Grayscale", 100},
                                         {"grain", "Grain", 50},
                                         {"dim", "Dim", 0}}};
inline int readSlider(QSettings &prefs, const Slider &s) {
  return std::clamp(prefs.value(s.key, s.initial).toInt(), 0, 100);
}
