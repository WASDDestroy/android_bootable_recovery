/*
	Copyright 2026 TeamWin
	This file is part of TWRP/TeamWin Recovery Project.

	TWRP is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	TWRP is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with TWRP.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef TWRP_UFS_SNAPSHOT_HPP
#define TWRP_UFS_SNAPSHOT_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace twrp_ufs_snapshot {

enum class SnapshotCategory {
  kControllerV1,
  kGlobal,
  kUserData,
  kSystem,
  kSlot,
};

struct SnapshotEntry {
  bool is_v2 = false;
  uint8_t slot = 0;
  SnapshotCategory category = SnapshotCategory::kControllerV1;
  std::string raw_timestamp;
  std::string formatted_timestamp;
  std::string slot_tag;
};

struct SnapshotProbeResult {
  bool supported = false;
  bool is_v2 = false;
  std::string base_dir;
  std::string version;
  std::string raw_status;
  bool has_clearable_state = false;
  std::vector<SnapshotEntry> entries;
};

bool IsUfsSnapshotSupported();
SnapshotProbeResult ProbeUfsSnapshots();
bool TriggerUfsSnapshotRestore(bool is_v2, uint8_t v2_slot = 0);
bool ClearUfsSnapshot(int timeout_sec = 25);
void ClearUfsSnapshotIfPresent();

}  // namespace twrp_ufs_snapshot

#endif  // TWRP_UFS_SNAPSHOT_HPP
