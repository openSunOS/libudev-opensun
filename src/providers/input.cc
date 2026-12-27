// input: evdev-style event devices (/dev/input/event*), for libinput.
// illumos does not have these yet; this provider reports them as soon as an
// OpenSun input driver creates the nodes (docs/wayland-plan.md, phase 3).
// SPDX-License-Identifier: MIT
#include "../device.h"

namespace opensun_udev {
namespace {
void scan(std::vector<DevicePtr> &out) {
  for (auto &name : list_dir("/dev/input", "event")) {
    auto d = make_node_device("input", name, "/dev/input/" + name, "/sys/devices/opensun/input/" + name);
    if (!d) continue;
    d->props["ID_INPUT"] = "1";
    out.push_back(d);
  }
}
}  // namespace
extern const Provider input_provider = {"input", "input", scan};
}  // namespace opensun_udev
