// drm: GPUs from the illumos drm framework (/dev/dri/card*, /dev/dri/renderD*).
// Reports a PCI parent with boot_vga (wlroots and Mesa pick the primary GPU by it)
// and tags card nodes master-of-seat.
// SPDX-License-Identifier: MIT
#include <cstdlib>

#include "../device.h"

namespace opensun_udev {
namespace {
void scan(std::vector<DevicePtr> &out) {
  for (const char *prefix : {"card", "renderD"}) {
    for (auto &name : list_dir("/dev/dri", prefix)) {
      int index = std::atoi(sysnum_of(name).c_str());
      if (prefix[0] == 'r') index -= 128;  // renderD128 belongs to card0
      std::string gpu = "/sys/devices/opensun/gpu" + std::to_string(index);
      auto d = make_node_device("drm", name, "/dev/dri/" + name, gpu + "/drm/" + name);
      if (!d) continue;
      d->devtype = "drm_minor";
      d->props["DEVTYPE"] = "drm_minor";
      if (prefix[0] == 'c') d->tags.push_back("master-of-seat");
      auto pci = make_plain_device("pci", "gpu" + std::to_string(index), gpu);
      pci->sysattrs["boot_vga"] = index == 0 ? "1" : "0";
      d->parent = pci;
      out.push_back(d);
    }
  }
}
}  // namespace
extern const Provider drm_provider = {"drm", "drm", scan};
}  // namespace opensun_udev
