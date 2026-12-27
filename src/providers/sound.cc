// sound: illumos audio (OSS-compatible /dev/sound/N plus /dev/dsp*, /dev/mixer*).
// Each /dev/sound/N controller becomes a "cardN"; its dsp and mixer nodes are
// children, as udev reports ALSA cards and their PCM/control nodes.
// SPDX-License-Identifier: MIT
#include "../device.h"

namespace opensun_udev {
namespace {
void scan(std::vector<DevicePtr> &out) {
  for (auto &n : list_dir("/dev/sound", "")) {
    if (n.find_first_not_of("0123456789") != std::string::npos) continue;
    std::string card = "card" + n, path = "/sys/devices/opensun/sound/" + card;
    auto c = make_plain_device("sound", card, path);
    c->props["ID_SEAT"] = "seat0";
    c->tags = {"seat", "uaccess"};
    out.push_back(c);
    for (const char *kind : {"dsp", "mixer"}) {
      std::string node = std::string("/dev/") + kind + (n == "0" ? "" : n);
      if (auto d = make_node_device("sound", kind + n, node, path + "/" + kind + n)) {
        d->parent = c;
        out.push_back(d);
      }
    }
  }
}
}  // namespace
extern const Provider sound_provider = {"sound", "sound", scan};
}  // namespace opensun_udev
