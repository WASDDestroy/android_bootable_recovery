#ifndef GUI2_BACKEND_TWRP_UFS_SNAPSHOT_BACKEND_H
#define GUI2_BACKEND_TWRP_UFS_SNAPSHOT_BACKEND_H

#include "gui2/backend/ufs_snapshot_backend.h"

namespace gui2_backend {

class twrp_ufs_snapshot_backend final : public ufs_snapshot_backend {
 public:
  bool supported() override;
  ufs_snapshot_status probe() override;
  bool trigger_restore(bool is_v2, uint8_t slot) override;
};

}  // namespace gui2_backend

#endif  // GUI2_BACKEND_TWRP_UFS_SNAPSHOT_BACKEND_H
