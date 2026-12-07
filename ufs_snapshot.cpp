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

#include "ufs_snapshot.hpp"

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <android-base/file.h>
#include <android-base/strings.h>
#include <android-base/unique_fd.h>

#include "gui2/console/messages.h"
#include "twcommon.h"

namespace twrp_ufs_snapshot {

namespace {

constexpr const char* kDriverRoots[] = {
    "/sys/bus/platform/drivers/ufshcd-qcom",
    "/sys/bus/platform/drivers/ufshcd-mtk",
    "/sys/bus/platform/drivers/ufshcd-xring",
};

constexpr const char* kGsortPaths[] = {
    "/dev/block/by-name/gsort",
    "/dev/block/bootdevice/by-name/gsort",
};

constexpr off_t kGsortSnapOffset = 0x900000;
constexpr size_t kGsortSnapSize = 109;
constexpr size_t kOffsetFlags = 26;
constexpr size_t kOffsetTimestamp = 43;
constexpr size_t kOffsetV2Slot = 108;

bool IsDirectory(const std::string& path) {
  struct stat st {};
  return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool ReadTrimmedFile(const std::string& path, std::string* out) {
  std::string content;
  if (!android::base::ReadFileToString(path, &content)) return false;
  *out = android::base::Trim(content);
  return true;
}

std::string TrySnapshotCandidate(const std::string& device_dir) {
  const std::string candidate = device_dir + "/ufssnapshot";
  if (!IsDirectory(candidate)) return {};

  std::string support;
  if (ReadTrimmedFile(candidate + "/support", &support) && support.starts_with("true")) {
    return candidate;
  }
  return {};
}

std::string FindUfsSnapshotBaseDir() {
  for (const char* driver_root : kDriverRoots) {
    DIR* dir = opendir(driver_root);
    if (dir == nullptr) continue;

    std::string found;
    while (const dirent* entry = readdir(dir)) {
      if (std::strcmp(entry->d_name, ".") == 0 || std::strcmp(entry->d_name, "..") == 0) {
        continue;
      }
      found = TrySnapshotCandidate(std::string(driver_root) + "/" + entry->d_name);
      if (!found.empty()) break;
    }
    closedir(dir);
    if (!found.empty()) return found;
  }

  constexpr const char* kSocDevicesRoot = "/sys/devices/platform/soc";
  DIR* soc_dir = opendir(kSocDevicesRoot);
  if (soc_dir == nullptr) return {};

  std::string found;
  while (const dirent* entry = readdir(soc_dir)) {
    if (std::strcmp(entry->d_name, ".") == 0 || std::strcmp(entry->d_name, "..") == 0) {
      continue;
    }
    if (std::strstr(entry->d_name, "ufs") == nullptr) continue;
    found = TrySnapshotCandidate(std::string(kSocDevicesRoot) + "/" + entry->d_name);
    if (!found.empty()) break;
  }
  closedir(soc_dir);
  return found;
}

std::string ExtractUfsDeviceName(const std::string& base_dir) {
  constexpr const char* kSuffix = "/ufssnapshot";
  if (!base_dir.ends_with(kSuffix)) return {};
  const std::string parent = base_dir.substr(0, base_dir.size() - std::strlen(kSuffix));
  const size_t slash = parent.rfind('/');
  return slash == std::string::npos ? parent : parent.substr(slash + 1);
}

std::string ResolveGsortDevice(const std::string& base_dir) {
  for (const char* path : kGsortPaths) {
    if (access(path, F_OK) == 0) return path;
  }
  const std::string ufs_dev = ExtractUfsDeviceName(base_dir);
  if (!ufs_dev.empty()) {
    const std::string platform_path = "/dev/block/platform/soc/" + ufs_dev + "/by-name/gsort";
    if (access(platform_path.c_str(), F_OK) == 0) return platform_path;
  }
  return kGsortPaths[0];
}

bool AllDigits(const std::string& value) {
  if (value.empty()) return false;
  for (unsigned char ch : value) {
    if (!std::isdigit(ch)) return false;
  }
  return true;
}

std::string FormatSnapshotTimestamp(const std::string& raw) {
  if (raw.size() >= 14 && AllDigits(raw.substr(0, 14))) {
    return raw.substr(0, 4) + "-" + raw.substr(4, 2) + "-" + raw.substr(6, 2) + " " +
           raw.substr(8, 2) + ":" + raw.substr(10, 2) + ":" + raw.substr(12, 2);
  }
  if (raw.size() >= 12 && AllDigits(raw.substr(0, 12))) {
    return raw.substr(0, 4) + "-" + raw.substr(4, 2) + "-" + raw.substr(6, 2) + " " +
           raw.substr(8, 2) + ":" + raw.substr(10, 2);
  }
  return raw;
}

std::string ExtractV1Timestamp(const uint8_t* buf) {
  std::string raw;
  for (size_t i = kOffsetTimestamp; i < kGsortSnapSize; ++i) {
    const uint8_t byte = buf[i];
    if (byte == 0 || !std::isprint(byte)) break;
    raw.push_back(static_cast<char>(byte));
  }
  return android::base::Trim(raw);
}

SnapshotCategory ClassifyV2Slot(size_t record_index) {
  switch (record_index) {
    case 0:
    case 4:
      return SnapshotCategory::kGlobal;
    case 1:
      return SnapshotCategory::kUserData;
    case 2:
    case 3:
      return SnapshotCategory::kSystem;
    default:
      return SnapshotCategory::kSlot;
  }
}

bool IsBackupCancelled(const std::string& value) {
  if (value.empty()) return false;
  const int base =
      (value.size() >= 2 && value[0] == '0' && (value[1] == 'x' || value[1] == 'X')) ? 16 : 10;
  errno = 0;
  char* end = nullptr;
  const long long parsed = std::strtoll(value.c_str(), &end, base);
  if (errno != 0 || end == value.c_str() || *end != '\0') {
    LOGINFO("ufs_snapshot: backupcancelled='%s' parse failed, defaulting to 0\n", value.c_str());
    return false;
  }
  LOGINFO("ufs_snapshot: backupcancelled='%s' -> %lld\n", value.c_str(), parsed);
  return parsed != 0;
}

bool ReadGsortRecord(const std::string& base_dir, uint8_t* buf, int open_flags,
                     android::base::unique_fd* out_fd = nullptr) {
  const std::string gsort_path = ResolveGsortDevice(base_dir);
  android::base::unique_fd fd(TEMP_FAILURE_RETRY(open(gsort_path.c_str(), open_flags | O_CLOEXEC)));
  if (!fd.ok()) {
    LOGERR("ufs_snapshot: failed to open %s: %s\n", gsort_path.c_str(), strerror(errno));
    return false;
  }
  if (lseek(fd.get(), kGsortSnapOffset, SEEK_SET) != kGsortSnapOffset) {
    LOGERR("ufs_snapshot: failed to seek %s to 0x%llx: %s\n", gsort_path.c_str(),
           static_cast<unsigned long long>(kGsortSnapOffset), strerror(errno));
    return false;
  }
  if (!android::base::ReadFully(fd.get(), buf, kGsortSnapSize)) {
    LOGERR("ufs_snapshot: failed to read %zu bytes from %s: %s\n", kGsortSnapSize,
           gsort_path.c_str(), strerror(errno));
    return false;
  }
  if (out_fd != nullptr) *out_fd = std::move(fd);
  return true;
}

bool IsV1Idle(const std::string& status) {
  return status.empty() || status.starts_with("idle");
}

bool IsV2Controller(const std::string& base_dir, const std::string& version) {
  const bool has_v2_status = access((base_dir + "/v2/status").c_str(), F_OK) == 0;
  if (!version.empty()) return version == "0200" && has_v2_status;
  return has_v2_status;
}

bool HasActiveV2Record(const std::string& v2_status) {
  return v2_status.find("1;") != std::string::npos;
}

void ProbeV1(const std::string& base_dir, SnapshotProbeResult* result) {
  if (!ReadTrimmedFile(base_dir + "/status", &result->raw_status)) {
    LOGERR("ufs_snapshot: failed to read %s/status\n", base_dir.c_str());
    return;
  }
  result->has_clearable_state = !IsV1Idle(result->raw_status);
  if (!result->raw_status.starts_with("complete_backup")) return;

  std::string cancelled;
  if (!ReadTrimmedFile(base_dir + "/backupcancelled", &cancelled)) {
    LOGINFO("ufs_snapshot: failed to read %s/backupcancelled, defaulting to 0\n", base_dir.c_str());
  } else if (IsBackupCancelled(cancelled)) {
    LOGINFO("ufs_snapshot: backupcancelled='%s' is non-zero, skipping v1 restore entry\n",
            cancelled.c_str());
    return;
  }

  uint8_t buf[kGsortSnapSize] = {};
  if (!ReadGsortRecord(base_dir, buf, O_RDONLY)) return;
  if (buf[kOffsetTimestamp] == 0) {
    LOGINFO("ufs_snapshot: gsort timestamp byte is zero, no v1 backup present\n");
    return;
  }

  SnapshotEntry entry;
  entry.is_v2 = false;
  entry.slot = 0;
  entry.category = SnapshotCategory::kControllerV1;
  entry.raw_timestamp = ExtractV1Timestamp(buf);
  entry.formatted_timestamp = FormatSnapshotTimestamp(entry.raw_timestamp);
  LOGINFO("ufs_snapshot: v1 backup found (raw='%s', formatted='%s')\n",
          entry.raw_timestamp.c_str(), entry.formatted_timestamp.c_str());
  result->entries.push_back(std::move(entry));
}

void ProbeV2(const std::string& base_dir, SnapshotProbeResult* result) {
  std::string raw_v2;
  if (!ReadTrimmedFile(base_dir + "/v2/status", &raw_v2)) {
    LOGERR("ufs_snapshot: failed to read %s/v2/status\n", base_dir.c_str());
    return;
  }
  const bool has_active = HasActiveV2Record(raw_v2);
  result->has_clearable_state = has_active;
  result->raw_status = has_active ? "active" : "idle";
  if (!has_active) return;

  const std::vector<std::string> records = android::base::Split(raw_v2, ";");
  size_t record_index = 0;
  for (const std::string& raw_record : records) {
    const std::string record = android::base::Trim(raw_record);
    if (record.empty()) continue;

    const size_t current_index = record_index++;
    const std::vector<std::string> fields = android::base::Split(record, ",");
    if (fields.size() < 3) {
      LOGINFO("ufs_snapshot: skipping malformed v2 record '%s'\n", record.c_str());
      continue;
    }

    const std::string state = android::base::Trim(fields[2]);
    if (state != "1" || current_index > 254) continue;

    SnapshotEntry entry;
    entry.is_v2 = true;
    entry.slot = static_cast<uint8_t>(current_index);
    entry.category = ClassifyV2Slot(current_index);
    entry.slot_tag = android::base::Trim(fields[0]);
    entry.raw_timestamp = android::base::Trim(fields[1]);
    entry.formatted_timestamp = FormatSnapshotTimestamp(entry.raw_timestamp);
    result->entries.push_back(std::move(entry));
  }
}

}  // namespace

bool IsUfsSnapshotSupported() {
  return !FindUfsSnapshotBaseDir().empty();
}

SnapshotProbeResult ProbeUfsSnapshots() {
  SnapshotProbeResult result;
  result.base_dir = FindUfsSnapshotBaseDir();
  if (result.base_dir.empty()) return result;

  result.supported = true;
  ReadTrimmedFile(result.base_dir + "/version", &result.version);
  LOGINFO("ufs_snapshot: base='%s', version='%s'\n", result.base_dir.c_str(),
          result.version.c_str());

  result.is_v2 = IsV2Controller(result.base_dir, result.version);
  if (result.is_v2) {
    ProbeV2(result.base_dir, &result);
  } else {
    ProbeV1(result.base_dir, &result);
  }
  return result;
}

bool TriggerUfsSnapshotRestore(bool is_v2, uint8_t v2_slot) {
  const std::string base_dir = FindUfsSnapshotBaseDir();
  if (base_dir.empty()) {
    LOGERR("ufs_snapshot: controller not supported, refusing to arm restore\n");
    return false;
  }

  uint8_t buf[kGsortSnapSize] = {};
  android::base::unique_fd fd;
  if (!ReadGsortRecord(base_dir, buf, O_RDWR, &fd)) return false;

  if (!is_v2 && buf[kOffsetTimestamp] == 0) {
    LOGERR("ufs_snapshot: v1 metadata timestamp is empty in gsort\n");
    return false;
  }

  std::memcpy(buf, "snapshot", 9);
  buf[kOffsetFlags] |= 0x02;
  if (is_v2) {
    buf[kOffsetV2Slot] = v2_slot;
  }

  if (lseek(fd.get(), kGsortSnapOffset, SEEK_SET) != kGsortSnapOffset) {
    LOGERR("ufs_snapshot: seek before write failed: %s\n", strerror(errno));
    return false;
  }
  if (!android::base::WriteFully(fd.get(), buf, kGsortSnapSize)) {
    LOGERR("ufs_snapshot: write snapshot header failed: %s\n", strerror(errno));
    return false;
  }
  if (fsync(fd.get()) != 0) {
    LOGERR("ufs_snapshot: fsync gsort failed: %s\n", strerror(errno));
    return false;
  }
  LOGINFO("ufs_snapshot: armed restore in gsort (is_v2=%d, slot=%u)\n", is_v2 ? 1 : 0,
          static_cast<unsigned>(v2_slot));
  return true;
}

bool ClearUfsSnapshot(int timeout_sec) {
  const std::string base_dir = FindUfsSnapshotBaseDir();
  if (base_dir.empty()) return true;

  if (timeout_sec < 1) timeout_sec = 1;
  std::string version;
  ReadTrimmedFile(base_dir + "/version", &version);
  const bool is_v2 = IsV2Controller(base_dir, version);

  if (is_v2) {
    std::string v2_status;
    if (!ReadTrimmedFile(base_dir + "/v2/status", &v2_status)) {
      LOGERR("ufs_snapshot: failed to read %s/v2/status\n", base_dir.c_str());
      return false;
    }
    if (!HasActiveV2Record(v2_status)) return true;

    if (!android::base::WriteStringToFile("255", base_dir + "/v2/dropslot")) {
      LOGERR("ufs_snapshot: failed to write 255 to %s/v2/dropslot: %s\n", base_dir.c_str(),
             strerror(errno));
      return false;
    }
    if (!android::base::WriteStringToFile("stop", base_dir + "/ctrl")) {
      LOGERR("ufs_snapshot: failed to write stop to %s/ctrl: %s\n", base_dir.c_str(),
             strerror(errno));
      return false;
    }

    for (int i = 0; i < timeout_sec; ++i) {
      sleep(1);
      if (ReadTrimmedFile(base_dir + "/v2/status", &v2_status) && !HasActiveV2Record(v2_status)) {
        LOGINFO("ufs_snapshot: v2 snapshot cleared\n");
        return true;
      }
    }
    LOGERR("ufs_snapshot: timed out waiting for v2/status to clear\n");
    return false;
  }

  std::string status;
  if (!ReadTrimmedFile(base_dir + "/status", &status)) {
    LOGERR("ufs_snapshot: failed to read %s/status\n", base_dir.c_str());
    return false;
  }
  if (IsV1Idle(status)) return true;

  if (!android::base::WriteStringToFile("stop", base_dir + "/ctrl")) {
    LOGERR("ufs_snapshot: failed to write stop to %s/ctrl: %s\n", base_dir.c_str(),
           strerror(errno));
    return false;
  }

  for (int i = 0; i < timeout_sec; ++i) {
    sleep(1);
    if (ReadTrimmedFile(base_dir + "/status", &status) && IsV1Idle(status)) {
      LOGINFO("ufs_snapshot: v1 snapshot cleared (status='%s')\n", status.c_str());
      return true;
    }
  }
  LOGERR("ufs_snapshot: timed out waiting for v1 status to become idle (last='%s')\n",
         status.c_str());
  return false;
}

void ClearUfsSnapshotIfPresent() {
  if (!ClearUfsSnapshot()) {
    LOGERR("ufs_snapshot: failed to clear snapshot after /data wipe or format\n");
    gui2_console::warning("ufs_snapshot_clear_warn");
  }
}

}  // namespace twrp_ufs_snapshot
