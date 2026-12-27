// dmi: machine identity from illumos SMBIOS, reported like Linux's
// /sys/devices/virtual/dmi/id: MODALIAS "dmi:bvn...:svn...:pn...:" plus the
// sysattrs (sys_vendor, product_name, board_name, chassis_type, ...).
// libinput's device quirks, fwupd and hardware databases match on these.
// SPDX-License-Identifier: MIT
#include <smbios.h>

#include "../device.h"

namespace opensun_udev {
namespace {

// Linux's DMI modalias keeps printable characters except ' ' and ':'.
std::string clean(const char *s) {
  std::string out;
  for (; s && *s; s++)
    if (*s > ' ' && *s < 127 && *s != ':') out += *s;
  return out;
}

void scan(std::vector<DevicePtr> &out) {
  int err = 0;
  smbios_hdl_t *h = smbios_open(nullptr, SMB_VERSION, 0, &err);
  if (!h) return;  // no SMBIOS (some VMs, non-PC hardware): no dmi device
  std::string bvn, bvr, bd, svn, pn, pvr, rvn, rn, rvr, cvn, cvr;
  int ct = 2;  // "Unknown"
  smbios_bios_t bios;
  if (smbios_info_bios(h, &bios) != SMB_ERR) {
    bvn = clean(bios.smbb_vendor);
    bvr = clean(bios.smbb_version);
    bd = clean(bios.smbb_reldate);
  }
  smbios_struct_t st;
  smbios_info_t info;
  if (smbios_lookup_type(h, SMB_TYPE_SYSTEM, &st) == 0 && smbios_info_common(h, st.smbstr_id, &info) == 0) {
    svn = clean(info.smbi_manufacturer);
    pn = clean(info.smbi_product);
    pvr = clean(info.smbi_version);
  }
  if (smbios_lookup_type(h, SMB_TYPE_BASEBOARD, &st) == 0 && smbios_info_common(h, st.smbstr_id, &info) == 0) {
    rvn = clean(info.smbi_manufacturer);
    rn = clean(info.smbi_product);
    rvr = clean(info.smbi_version);
  }
  if (smbios_lookup_type(h, SMB_TYPE_CHASSIS, &st) == 0) {
    smbios_chassis_t ch;
    if (smbios_info_common(h, st.smbstr_id, &info) == 0) {
      cvn = clean(info.smbi_manufacturer);
      cvr = clean(info.smbi_version);
    }
    if (smbios_info_chassis(h, st.smbstr_id, &ch) == 0) ct = ch.smbc_type & 0x7f;
  }
  smbios_close(h);

  auto d = make_plain_device("dmi", "id", "/sys/devices/virtual/dmi/id");
  d->props["MODALIAS"] = "dmi:bvn" + bvn + ":bvr" + bvr + ":bd" + bd + ":svn" + svn + ":pn" + pn + ":pvr" + pvr +
                         ":rvn" + rvn + ":rn" + rn + ":rvr" + rvr + ":cvn" + cvn + ":ct" + std::to_string(ct) +
                         ":cvr" + cvr + ":";
  d->sysattrs = {{"bios_vendor", bvn},   {"bios_version", bvr},   {"bios_date", bd},
                 {"sys_vendor", svn},    {"product_name", pn},    {"product_version", pvr},
                 {"board_vendor", rvn},  {"board_name", rn},      {"board_version", rvr},
                 {"chassis_vendor", cvn}, {"chassis_type", std::to_string(ct)}, {"chassis_version", cvr},
                 {"modalias", d->props["MODALIAS"]}};
  out.push_back(d);
}
}  // namespace
extern const Provider dmi_provider = {"dmi", "dmi", scan};
}  // namespace opensun_udev
