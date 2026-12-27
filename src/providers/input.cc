// input: evdev event devices (/dev/input/event*), for libinput and games.
//
// On illumos these come from the illumos-evdev driver (Linux evdev ABI), fed
// by bridges such as opensun-inputd. Unused nodes fail to open with ENODEV
// and are skipped. Each device is classified from its capability bits the way
// systemd-udev's input_id builtin does, because libinput decides what a
// device is from ID_INPUT_KEYBOARD, ID_INPUT_MOUSE, ID_INPUT_TOUCHPAD, ...
// SPDX-License-Identifier: MIT
#include "../device.h"

#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mkdev.h>
#include <unistd.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace opensun_udev {
namespace {

// Linux evdev ioctls, Linux encoding (dir:2 size:14 type:8 nr:8). Defined
// here so the library builds without Linux headers on any illumos.
constexpr unsigned evioc_read(unsigned nr, unsigned size) { return (2u << 30) | ((size & 0x3fffu) << 16) | ('E' << 8) | nr; }
constexpr unsigned EVIOCGNAME(unsigned len) { return evioc_read(0x06, len); }
constexpr unsigned EVIOCGPROP(unsigned len) { return evioc_read(0x09, len); }
constexpr unsigned EVIOCGBIT(unsigned ev, unsigned len) { return evioc_read(0x20 + ev, len); }
constexpr unsigned EVIOCGID = evioc_read(0x02, 8);

constexpr int EV_KEY = 1, EV_REL = 2, EV_ABS = 3, EV_SW = 5;
constexpr int KEY_ESC = 1, KEY_D = 32, BTN_MISC = 0x100, BTN_MOUSE = 0x110, BTN_JOYSTICK = 0x120,
              BTN_GAMEPAD = 0x130, BTN_DIGI = 0x140, BTN_TOOL_PEN = 0x140, BTN_TOOL_FINGER = 0x145,
              BTN_TOUCH = 0x14a, BTN_STYLUS = 0x14b, KEY_OK = 0x160, KEY_MAX = 0x2ff;
constexpr int REL_X = 0, REL_Y = 1, ABS_X = 0, ABS_Y = 1, INPUT_PROP_DIRECT = 1;

struct Bits {
  uint8_t b[KEY_MAX / 8 + 1] = {};
  bool has(int n) const { return n >= 0 && n <= KEY_MAX && (b[n / 8] >> (n % 8)) & 1; }
  bool any(int from, int to) const {
    for (int i = from; i < to; i++)
      if (has(i)) return true;
    return false;
  }
};

// illumos-evdev's /dev/input/evdev-info: capabilities of device N without
// opening its event node (which only seatd/root may), like sysfs on Linux.
struct EvdevInfo {
  int32_t index, active;
  char name[80];
  uint16_t id[4];
  uint8_t ev[4], key[96], rel[2], abs[8], msc[1], sw[3], led[2], prop[4];
};
constexpr unsigned EVDEV_INFO = (3u << 30) | (sizeof(EvdevInfo) << 16) | ('E' << 8) | 0xf0;

bool get_bits(int fd, int ev, Bits &bits) { return ioctl(fd, EVIOCGBIT(ev, sizeof bits.b), bits.b) >= 0; }

struct Caps {
  Bits ev, key, rel, abs, prop;
  std::string name;
  uint16_t id[4] = {};  // bustype, vendor, product, version
};

// From the info device; false if the driver has no such device.
bool caps_from_info(int info, int n, Caps &c) {
  EvdevInfo in{};
  in.index = n;
  if (ioctl(info, EVDEV_INFO, &in) < 0 || !in.active) return false;
  std::memcpy(c.ev.b, in.ev, sizeof in.ev);
  std::memcpy(c.key.b, in.key, sizeof in.key);
  std::memcpy(c.rel.b, in.rel, sizeof in.rel);
  std::memcpy(c.abs.b, in.abs, sizeof in.abs);
  std::memcpy(c.prop.b, in.prop, sizeof in.prop);
  c.name.assign(in.name, strnlen(in.name, sizeof in.name));
  std::memcpy(c.id, in.id, sizeof c.id);
  return true;
}

// From the event node itself (other evdev providers, or no info device).
bool caps_from_node(const std::string &node, Caps &c) {
  int fd = open(node.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
  if (fd < 0) return false;
  get_bits(fd, 0, c.ev);
  if (c.ev.has(EV_KEY)) get_bits(fd, EV_KEY, c.key);
  if (c.ev.has(EV_REL)) get_bits(fd, EV_REL, c.rel);
  if (c.ev.has(EV_ABS)) get_bits(fd, EV_ABS, c.abs);
  ioctl(fd, EVIOCGPROP(sizeof c.prop.b), c.prop.b);
  char name[256] = {};
  if (ioctl(fd, EVIOCGNAME(sizeof name - 1), name) >= 0) c.name = name;
  ioctl(fd, EVIOCGID, c.id);
  close(fd);
  return true;
}

void classify(const Caps &c, Device &d) {
  const Bits &ev = c.ev, &key = c.key, &rel = c.rel, &abs = c.abs, &prop = c.prop;

  bool keyboard = true;  // udev: every key from KEY_ESC through KEY_D
  for (int k = KEY_ESC; k <= KEY_D; k++) keyboard &= key.has(k);
  bool keys = key.any(KEY_ESC, BTN_MISC) || key.any(KEY_OK, KEY_MAX);
  bool mouse_buttons = key.has(BTN_MOUSE);
  bool joystick = key.any(BTN_JOYSTICK, BTN_DIGI) || key.any(0x2c0, 0x2e8);  // BTN_TRIGGER_HAPPY*

  auto set = [&](const char *p) { d.props[p] = "1"; };
  set("ID_INPUT");
  if (keyboard) set("ID_INPUT_KEYBOARD");
  if (keys) set("ID_INPUT_KEY");
  if (rel.has(REL_X) && rel.has(REL_Y) && mouse_buttons) set("ID_INPUT_MOUSE");
  if (abs.has(ABS_X) && abs.has(ABS_Y)) {
    if (key.has(BTN_STYLUS) || key.has(BTN_TOOL_PEN)) set("ID_INPUT_TABLET");
    else if (key.has(BTN_TOOL_FINGER) && !key.has(BTN_TOOL_PEN)) set("ID_INPUT_TOUCHPAD");
    else if (key.has(BTN_TOUCH) && prop.has(INPUT_PROP_DIRECT)) set("ID_INPUT_TOUCHSCREEN");
    else if (mouse_buttons) set("ID_INPUT_MOUSE");  // absolute pointer (VM tablets)
    else if (joystick || key.has(BTN_GAMEPAD)) set("ID_INPUT_JOYSTICK");
  }
  // Buttons-only game controllers.
  if (joystick && !d.props.count("ID_INPUT_JOYSTICK") && !d.props.count("ID_INPUT_MOUSE"))
    set("ID_INPUT_JOYSTICK");
  if (ev.has(EV_SW)) set("ID_INPUT_SWITCH");

  if (!c.name.empty()) {
    d.props["NAME"] = "\"" + c.name + "\"";
    d.sysattrs["name"] = c.name;
  }
  const uint16_t *id = c.id;
  {
    char hex[8];
    std::snprintf(hex, sizeof hex, "%04x", id[1]);
    d.props["ID_VENDOR_ID"] = hex;
    std::snprintf(hex, sizeof hex, "%04x", id[2]);
    d.props["ID_MODEL_ID"] = hex;
    d.sysattrs["id/bustype"] = std::to_string(id[0]);
    d.sysattrs["id/vendor"] = d.props["ID_VENDOR_ID"];
    d.sysattrs["id/product"] = d.props["ID_MODEL_ID"];
  }
}

void scan(std::vector<DevicePtr> &out) {
  int info = open("/dev/input/evdev-info", O_RDONLY | O_CLOEXEC);
  for (auto &name : list_dir("/dev/input", "event")) {
    auto d = make_node_device("input", name, "/dev/input/" + name, "/sys/devices/opensun/input/" + name);
    if (!d) continue;
    Caps c;
    int n = std::atoi(name.c_str() + 5);
    // Unused nodes (ENODEV) and inactive devices are skipped.
    bool ok = info >= 0 ? caps_from_info(info, n, c) : caps_from_node(d->devnode, c);
    if (!ok) continue;
    classify(c, *d);
    out.push_back(d);
  }
  if (info >= 0) close(info);
}
}  // namespace
extern const Provider input_provider = {"input", "input", scan};
}  // namespace opensun_udev

namespace opensun_udev {
// illumos-evdev gives every open its own clone minor, CLONE_BIT | node << 16
// | id, so fstat(2) on an fd does not match the node's devnum. libinput
// compares the two (evdev_device_have_same_syspath).
dev_t evdev_canonical_devnum(dev_t devnum) {
  constexpr unsigned CLONE_BIT = 0x40000000u;
  unsigned min = minor(devnum);
  if (!(min & CLONE_BIT)) return devnum;
  static const long evdev_major = [] {
    // /etc/name_to_major: "<driver> <major>" per line.
    long m = -1;
    if (FILE *f = std::fopen("/etc/name_to_major", "r")) {
      char name[64];
      long num;
      while (std::fscanf(f, "%63s %ld", name, &num) == 2)
        if (std::strcmp(name, "evdev") == 0) m = num;
      std::fclose(f);
    }
    return m;
  }();
  if ((long)major(devnum) != evdev_major) return devnum;
  return makedev(major(devnum), (min >> 16) & 0x3fff);
}
}  // namespace opensun_udev
