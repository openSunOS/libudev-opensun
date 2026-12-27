// block: disks and partitions from /dev/dsk (illumos cXtYdZ names).
// Whole disks are the p0 nodes (devtype "disk"); s0..s15 slices and p1..p4
// fdisk partitions are "partition" children of their disk.
// SPDX-License-Identifier: MIT
#include <map>

#include "../device.h"

namespace opensun_udev {
namespace {
void scan(std::vector<DevicePtr> &out) {
  std::map<std::string, DevicePtr> disks;
  auto names = list_dir("/dev/dsk", "c");
  for (auto &n : names) {
    if (n.size() < 3 || n.compare(n.size() - 2, 2, "p0") != 0) continue;
    std::string base = n.substr(0, n.size() - 2);
    auto d = make_node_device("block", base, "/dev/dsk/" + n, "/sys/devices/opensun/block/" + base);
    if (!d) continue;
    d->devtype = "disk";
    d->props["DEVTYPE"] = "disk";
    d->tags.clear();  // disks are not seat devices
    disks[base] = d;
    out.push_back(d);
  }
  for (auto &n : names) {
    size_t cut = n.find_last_of("ps");
    if (cut == std::string::npos || cut + 1 >= n.size() || n.compare(n.size() - 2, 2, "p0") == 0) continue;
    auto it = disks.find(n.substr(0, cut));
    if (it == disks.end()) continue;
    auto d = make_node_device("block", n, "/dev/dsk/" + n, it->second->syspath + "/" + n);
    if (!d) continue;
    d->devtype = "partition";
    d->props["DEVTYPE"] = "partition";
    d->tags.clear();
    d->parent = it->second;
    out.push_back(d);
  }
}
}  // namespace
extern const Provider block_provider = {"block", "block", scan};
}  // namespace opensun_udev
