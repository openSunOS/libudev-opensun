// Provider registry and shared helpers.
// SPDX-License-Identifier: MIT
#include <algorithm>
#include <chrono>
#include <mutex>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <sys/mkdev.h>
#include <sys/stat.h>

#include "device.h"

namespace opensun_udev {

extern const Provider drm_provider, input_provider, sound_provider, block_provider, net_provider, dmi_provider;

namespace {
const Provider *const providers[] = {&drm_provider, &input_provider, &sound_provider, &block_provider,
                                     &net_provider, &dmi_provider};

bool natural_less(const std::string &a, const std::string &b) {
  size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    if (isdigit((unsigned char)a[i]) && isdigit((unsigned char)b[j])) {
      unsigned long x = std::strtoul(a.c_str() + i, nullptr, 10), y = std::strtoul(b.c_str() + j, nullptr, 10);
      if (x != y) return x < y;
      while (i < a.size() && isdigit((unsigned char)a[i])) i++;
      while (j < b.size() && isdigit((unsigned char)b[j])) j++;
    } else {
      if (a[i] != b[j]) return a[i] < b[j];
      i++, j++;
    }
  }
  return a.size() - i < b.size() - j;
}
}  // namespace

std::string sysnum_of(const std::string &name) {
  size_t i = name.size();
  while (i > 0 && isdigit((unsigned char)name[i - 1])) i--;
  return name.substr(i);
}

std::vector<std::string> list_dir(const std::string &dir, const std::string &prefix) {
  std::vector<std::string> names;
  if (DIR *dp = opendir(dir.c_str())) {
    while (dirent *e = readdir(dp)) {
      if (e->d_name[0] == '.') continue;
      if (std::strncmp(e->d_name, prefix.c_str(), prefix.size()) == 0) names.push_back(e->d_name);
    }
    closedir(dp);
  }
  std::sort(names.begin(), names.end(), natural_less);
  return names;
}

DevicePtr make_plain_device(const std::string &subsystem, const std::string &sysname, const std::string &syspath) {
  auto d = std::make_shared<Device>();
  d->subsystem = subsystem;
  d->sysname = sysname;
  d->syspath = syspath;
  d->props["SUBSYSTEM"] = subsystem;
  d->props["DEVPATH"] = syspath.compare(0, 4, "/sys") == 0 ? syspath.substr(4) : syspath;
  return d;
}

DevicePtr make_node_device(const std::string &subsystem, const std::string &sysname, const std::string &devnode,
                           const std::string &syspath) {
  struct stat st;
  if (stat(devnode.c_str(), &st) != 0 || !(S_ISCHR(st.st_mode) || S_ISBLK(st.st_mode))) return nullptr;
  auto d = make_plain_device(subsystem, sysname, syspath);
  d->devnode = devnode;
  d->devnum = st.st_rdev;
  d->props["DEVNAME"] = devnode;
  d->props["MAJOR"] = std::to_string(major(st.st_rdev));
  d->props["MINOR"] = std::to_string(minor(st.st_rdev));
  d->props["ID_SEAT"] = "seat0";
  d->tags = {"seat", "uaccess"};
  return d;
}

// Lookups (new_from_syspath, new_from_devnum, ...) each need the device list,
// so one scan is reused for a short time instead of walking /dev every call.
// Without hotplug events this also bounds how stale the view can be.
std::vector<DevicePtr> scan_all() {
  static const bool debug = std::getenv("OPENSUN_UDEV_DEBUG") != nullptr;
  static std::mutex lock;
  static std::vector<DevicePtr> cached;
  static std::chrono::steady_clock::time_point when;
  std::lock_guard<std::mutex> guard(lock);
  auto now = std::chrono::steady_clock::now();
  if (!cached.empty() && now - when < std::chrono::milliseconds(500)) return cached;
  std::vector<DevicePtr> out;
  for (const Provider *p : providers) {
    size_t before = out.size();
    p->scan(out);
    if (debug) std::fprintf(stderr, "libudev-opensun: %s: %zu device(s)\n", p->name, out.size() - before);
  }
  cached = out;
  when = now;
  return out;
}

}  // namespace opensun_udev
