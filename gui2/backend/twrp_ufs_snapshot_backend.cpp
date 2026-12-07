#include "twrp_ufs_snapshot_backend.h"

#include "gui2/console/messages.h"
#include "ufs_snapshot.hpp"

namespace gui2_backend {

namespace {

ufs_snapshot_category map_category(twrp_ufs_snapshot::SnapshotCategory category) {
  switch (category) {
    case twrp_ufs_snapshot::SnapshotCategory::kControllerV1:
      return ufs_snapshot_category::CONTROLLER_V1;
    case twrp_ufs_snapshot::SnapshotCategory::kGlobal:
      return ufs_snapshot_category::GLOBAL;
    case twrp_ufs_snapshot::SnapshotCategory::kUserData:
      return ufs_snapshot_category::USER_DATA;
    case twrp_ufs_snapshot::SnapshotCategory::kSystem:
      return ufs_snapshot_category::SYSTEM;
    case twrp_ufs_snapshot::SnapshotCategory::kSlot:
      return ufs_snapshot_category::SLOT;
  }
  return ufs_snapshot_category::SLOT;
}

}  // namespace

bool twrp_ufs_snapshot_backend::supported() {
  return twrp_ufs_snapshot::IsUfsSnapshotSupported();
}

ufs_snapshot_status twrp_ufs_snapshot_backend::probe() {
  const auto probed = twrp_ufs_snapshot::ProbeUfsSnapshots();
  ufs_snapshot_status out;
  out.supported = probed.supported;
  out.is_v2 = probed.is_v2;
  out.version = probed.version;
  out.controller_status = probed.raw_status;
  out.has_clearable_state = probed.has_clearable_state;
  out.items.reserve(probed.entries.size());
  for (const auto& entry : probed.entries) {
    ufs_snapshot_item item;
    item.is_v2 = entry.is_v2;
    item.slot = entry.slot;
    item.category = map_category(entry.category);
    item.timestamp = entry.formatted_timestamp;
    item.raw_timestamp = entry.raw_timestamp;
    item.slot_tag = entry.slot_tag;
    out.items.push_back(std::move(item));
  }
  return out;
}

bool twrp_ufs_snapshot_backend::trigger_restore(bool is_v2, uint8_t slot) {
  if (!twrp_ufs_snapshot::TriggerUfsSnapshotRestore(is_v2, slot)) {
    gui2_console::log_error("ufs_snapshot_restore_err");
    return false;
  }
  gui2_console::info("ufs_snapshot_armed");
  return true;
}

}  // namespace gui2_backend
