// Enumerator matches are shell globs, as in udev (smithay asks for
// sysname "card[0-9]*"), and match_parent keeps only descendants.
#include "../libudev.h"
#include <cstdio>
#include <cstring>

static int count(udev *u, const char *subsystem, const char *sysname) {
  udev_enumerate *e = udev_enumerate_new(u);
  if (subsystem) udev_enumerate_add_match_subsystem(e, subsystem);
  if (sysname) udev_enumerate_add_match_sysname(e, sysname);
  udev_enumerate_scan_devices(e);
  int n = 0;
  udev_list_entry *l;
  udev_list_entry_foreach(l, udev_enumerate_get_list_entry(e)) n++;
  udev_enumerate_unref(e);
  return n;
}

int main() {
  udev *u = udev_new();
  int fails = 0;
  auto check = [&](bool ok, const char *what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
  };
  int block = count(u, "block", nullptr);
  check(block > 0, "block devices found");
  check(count(u, "bl?ck", nullptr) == block, "subsystem glob bl?ck == block");
  check(count(u, "[ab]lock", nullptr) == block, "subsystem glob [ab]lock == block");
  check(count(u, "blo", nullptr) == 0, "no prefix match without a glob");
  check(count(u, "drm", "card[0-9]*") == count(u, "drm", "card*"), "sysname card[0-9]* == card*");

  // match_parent: a disk's partitions are its descendants.
  udev_enumerate *e = udev_enumerate_new(u);
  udev_enumerate_add_match_subsystem(e, "block");
  udev_enumerate_scan_devices(e);
  udev_device *disk = nullptr;
  udev_list_entry *l;
  udev_list_entry_foreach(l, udev_enumerate_get_list_entry(e)) {
    udev_device *d = udev_device_new_from_syspath(u, udev_list_entry_get_name(l));
    const char *t = d ? udev_device_get_devtype(d) : nullptr;
    if (t && std::strcmp(t, "disk") == 0) { disk = d; break; }
    if (d) udev_device_unref(d);
  }
  udev_enumerate_unref(e);
  if (disk) {
    e = udev_enumerate_new(u);
    udev_enumerate_add_match_parent(e, disk);
    udev_enumerate_scan_devices(e);
    int n = 0, foreign = 0;
    udev_list_entry_foreach(l, udev_enumerate_get_list_entry(e)) {
      n++;
      udev_device *d = udev_device_new_from_syspath(u, udev_list_entry_get_name(l));
      bool mine = false;
      for (udev_device *p = d; p; p = udev_device_get_parent(p))
        if (std::strcmp(udev_device_get_syspath(p), udev_device_get_syspath(disk)) == 0) mine = true;
      foreign += !mine;
      if (d) udev_device_unref(d);
    }
    udev_enumerate_unref(e);
    check(n >= 1 && foreign == 0, "match_parent: the disk and only its descendants");
    check(n < block, "match_parent filters");
    udev_device_unref(disk);
  }
  udev_unref(u);
  std::printf(fails ? "FAILED (%d)\n" : "PASSED\n", fails);
  return fails != 0;
}
