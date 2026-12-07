#ifndef GUI2_PAGES_UFS_SNAPSHOT_PAGE_H
#define GUI2_PAGES_UFS_SNAPSHOT_PAGE_H

#include <cstddef>

#include "backend/ufs_snapshot_backend.h"
#include "core/ui_metrics.h"
#include "i18n/i18n.h"
#include "lvgl.h"

namespace gui2_pages {

struct ufs_snapshot_list_page_options {
  lv_obj_t* content = nullptr;
  const gui2_core::ui_metrics* metrics = nullptr;
  const gui2_i18n::language_pack* strings = nullptr;

  const gui2_backend::ufs_snapshot_status* status = nullptr;
  const int* entry_indices = nullptr;
  lv_event_cb_t select_callback = nullptr;
  lv_event_cb_t refresh_callback = nullptr;
  lv_event_cb_t clear_callback = nullptr;
  lv_event_cb_t press_guard_callback = nullptr;
};

void build_ufs_snapshot_list_page(const ufs_snapshot_list_page_options& options);

struct ufs_snapshot_detail_page_options {
  lv_obj_t* content = nullptr;
  const gui2_core::ui_metrics* metrics = nullptr;
  const gui2_i18n::language_pack* strings = nullptr;

  const gui2_backend::ufs_snapshot_item* item = nullptr;
  const char* version = nullptr;
  const char* active_boot_slot = nullptr;
  const char* error_text = nullptr;
  lv_event_cb_t clear_callback = nullptr;
  lv_event_cb_t press_guard_callback = nullptr;
};

void build_ufs_snapshot_detail_page(const ufs_snapshot_detail_page_options& options);

const char* ufs_snapshot_category_label(const gui2_i18n::language_pack& strings,
                                        gui2_backend::ufs_snapshot_category category);

}  // namespace gui2_pages

#endif  // GUI2_PAGES_UFS_SNAPSHOT_PAGE_H
