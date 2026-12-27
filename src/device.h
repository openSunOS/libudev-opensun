// libudev-opensun internals: the device model and the provider interface.
//
// A provider turns one illumos device class into udev devices. To support a
// new subsystem, add src/providers/<name>.cc with a Provider and list it in
// src/registry.cc. Providers must be cheap to scan (they run on every
// enumeration) and must not fail hard: a missing /dev directory means "no
// devices of this kind".
// SPDX-License-Identifier: MIT
#pragma once

#include <map>
#include <memory>
#include <string>
#include <sys/types.h>
#include <vector>

namespace opensun_udev {

struct Device {
  std::string syspath;    // stable id, "/sys/..." form expected by consumers
  std::string sysname;    // last path component, e.g. "card0"
  std::string subsystem;  // "drm", "input", "sound", "block", "net", ...
  std::string devtype;    // "drm_minor", "disk", "partition", ... (optional)
  std::string devnode;    // "/dev/..." or empty (net devices have none)
  std::string driver;     // illumos driver name when known
  dev_t devnum = 0;
  std::map<std::string, std::string> props;     // udev properties (ID_*, DEVNAME, ...)
  std::map<std::string, std::string> sysattrs;  // sysfs-style attributes
  std::vector<std::string> tags;                // "seat", "uaccess", ...
  std::shared_ptr<Device> parent;
};
using DevicePtr = std::shared_ptr<Device>;

// illumos-evdev clone minors (CLONE_BIT | node << 16 | id) to the event node's
// devnum; other devnums are returned unchanged. (providers/input.cc)
dev_t evdev_canonical_devnum(dev_t devnum);

struct Provider {
  const char *name;       // for OPENSUN_UDEV_DEBUG output
  const char *subsystem;  // the udev subsystem it reports
  void (*scan)(std::vector<DevicePtr> &out);
};

// Helpers for providers.
// A character/block device node: fills devnode, devnum, DEVNAME, MAJOR,
// MINOR, SUBSYSTEM, DEVPATH and the seat tags. Returns null if the node is
// missing or not a device.
DevicePtr make_node_device(const std::string &subsystem, const std::string &sysname,
                           const std::string &devnode, const std::string &syspath);
// A device without a node (net links, PCI parents).
DevicePtr make_plain_device(const std::string &subsystem, const std::string &sysname,
                            const std::string &syspath);
// Directory entries of dir whose names start with prefix, sorted naturally.
std::vector<std::string> list_dir(const std::string &dir, const std::string &prefix);
// Trailing decimal digits of name ("card12" -> "12"), or "".
std::string sysnum_of(const std::string &name);

// All devices from all providers (src/registry.cc).
std::vector<DevicePtr> scan_all();

}  // namespace opensun_udev
