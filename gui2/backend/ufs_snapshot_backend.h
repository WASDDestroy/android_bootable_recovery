#ifndef GUI2_BACKEND_UFS_SNAPSHOT_BACKEND_H
#define GUI2_BACKEND_UFS_SNAPSHOT_BACKEND_H

#include <cstdint>
#include <string>
#include <vector>

namespace gui2_backend {

enum class ufs_snapshot_category {
  CONTROLLER_V1,
  GLOBAL,
  USER_DATA,
  SYSTEM,
  SLOT,
};

struct ufs_snapshot_item {
  bool is_v2 = false;
  uint8_t slot = 0;
  ufs_snapshot_category category = ufs_snapshot_category::CONTROLLER_V1;
  std::string timestamp;
  std::string raw_timestamp;
  std::string slot_tag;
};

struct ufs_snapshot_status {
  bool supported = false;
  bool is_v2 = false;
  std::string version;
  std::string controller_status;
  bool has_clearable_state = false;
  std::vector<ufs_snapshot_item> items;
};

class ufs_snapshot_backend {
 public:
  virtual ~ufs_snapshot_backend() = default;

  virtual bool supported() = 0;
  virtual ufs_snapshot_status probe() = 0;
  virtual bool trigger_restore(bool is_v2, uint8_t slot) = 0;
};

}  // namespace gui2_backend

#endif  // GUI2_BACKEND_UFS_SNAPSHOT_BACKEND_H
