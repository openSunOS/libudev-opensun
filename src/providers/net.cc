// net: datalinks from /dev/net (illumos GLDv3 link names, e.g. net0, e1000g0).
// Like udev, net devices have no device node; INTERFACE carries the name.
// SPDX-License-Identifier: MIT
#include "../device.h"

namespace opensun_udev {
namespace {
void scan(std::vector<DevicePtr> &out) {
  for (auto &n : list_dir("/dev/net", "")) {
    auto d = make_plain_device("net", n, "/sys/devices/opensun/net/" + n);
    d->props["INTERFACE"] = n;
    d->sysattrs["ifindex"] = "0";
    out.push_back(d);
  }
}
}  // namespace
extern const Provider net_provider = {"net", "net", scan};
}  // namespace opensun_udev
