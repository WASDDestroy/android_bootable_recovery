#include "pages/ufs_snapshot_page.h"

#include <cstdio>
#include <string>

#include "components/flat_button.h"
#include "components/section_label.h"
#include "components/setting_card.h"
#include "components/tip_card.h"
#include "core/ui_helpers.h"
#include "gui2_svg_assets.h"
#include "pages/file_manager_page.h"

namespace gui2_pages {

namespace {

lv_obj_t* create_body(lv_obj_t* content, const gui2_core::ui_metrics& metrics) {
  lv_obj_t* body = lv_obj_create(content);
  lv_obj_set_pos(body, metrics.content_left, 0);
  lv_obj_set_width(body, metrics.content_width);
  lv_obj_set_height(body, LV_SIZE_CONTENT);
  gui2_core::set_surface_style(body, metrics.background, LV_OPA_TRANSP);
  lv_obj_set_style_pad_all(body, 0, LV_PART_MAIN);
  lv_obj_set_style_pad_row(body, metrics.card_gap, LV_PART_MAIN);
  lv_obj_set_layout(body, LV_LAYOUT_FLEX);
  lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(body, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  gui2_core::set_card_grid(body);
  gui2_core::disable_scrolling(body);
  return body;
}

lv_obj_t* create_info_card(lv_obj_t* parent, const gui2_core::ui_metrics& metrics) {
  lv_obj_t* card = lv_obj_create(parent);
  lv_obj_set_size(card, metrics.content_width, LV_SIZE_CONTENT);
  gui2_core::set_surface_style(card, metrics.card_color);
  lv_obj_set_style_radius(card, gui2_core::single_line_card_height() / 4, LV_PART_MAIN);
  lv_obj_set_style_border_width(card, 0, LV_PART_MAIN);
  lv_obj_set_style_pad_all(card, gui2_core::card_inner_padding(), LV_PART_MAIN);
  lv_obj_set_style_pad_row(card, gui2_core::ui_px(14), LV_PART_MAIN);
  lv_obj_set_layout(card, LV_LAYOUT_FLEX);
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  gui2_core::disable_scrolling(card);
  return card;
}

void add_info_row(lv_obj_t* card, const gui2_core::ui_metrics& metrics, const char* name,
                  const std::string& value) {
  lv_obj_t* row = lv_obj_create(card);
  lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
  gui2_core::set_surface_style(row, metrics.card_color, LV_OPA_TRANSP);
  lv_obj_set_style_pad_all(row, 0, LV_PART_MAIN);
  lv_obj_set_style_pad_column(row, metrics.card_gap, LV_PART_MAIN);
  lv_obj_set_layout(row, LV_LAYOUT_FLEX);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  gui2_core::disable_scrolling(row);

  lv_obj_t* left = lv_label_create(row);
  lv_label_set_text(left, name == nullptr ? "" : name);
  lv_obj_set_style_text_color(left, metrics.secondary_text, LV_PART_MAIN);
  lv_obj_set_style_text_font(left, metrics.status_font, LV_PART_MAIN);

  lv_obj_t* right = lv_label_create(row);
  lv_label_set_text(right, value.empty() ? "-" : value.c_str());
  lv_obj_set_style_text_color(right, metrics.primary_text, LV_PART_MAIN);
  lv_obj_set_style_text_font(right, metrics.status_font, LV_PART_MAIN);
  lv_obj_set_style_text_align(right, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
}

std::string format_interface_label(bool is_v2, const std::string& version) {
  std::string label = is_v2 ? "v2" : "v1";
  if (!version.empty()) {
    label += " (" + version + ")";
  }
  return label;
}

std::string format_entry_detail(const gui2_i18n::language_pack& strings,
                                const gui2_backend::ufs_snapshot_item& item) {
  std::string detail = ufs_snapshot_category_label(strings, item.category);
  if (item.is_v2) {
    char slot_buf[32];
    std::snprintf(slot_buf, sizeof(slot_buf), " #%u", static_cast<unsigned>(item.slot));
    detail += slot_buf;
    if (!item.slot_tag.empty()) {
      detail += " (" + item.slot_tag + ")";
    }
  }
  return detail;
}

}  // namespace

const char* ufs_snapshot_category_label(const gui2_i18n::language_pack& strings,
                                        gui2_backend::ufs_snapshot_category category) {
  switch (category) {
    case gui2_backend::ufs_snapshot_category::CONTROLLER_V1:
      return strings.ufs_snapshot_type_v1;
    case gui2_backend::ufs_snapshot_category::GLOBAL:
      return strings.ufs_snapshot_type_global;
    case gui2_backend::ufs_snapshot_category::USER_DATA:
      return strings.ufs_snapshot_type_userdata;
    case gui2_backend::ufs_snapshot_category::SYSTEM:
      return strings.ufs_snapshot_type_system;
    case gui2_backend::ufs_snapshot_category::SLOT:
      return strings.ufs_snapshot_type_slot;
  }
  return strings.ufs_snapshot_type_slot;
}

void build_ufs_snapshot_list_page(const ufs_snapshot_list_page_options& options) {
  if (options.content == nullptr || options.metrics == nullptr || options.strings == nullptr)
    return;

  const auto& metrics = *options.metrics;
  const auto& strings = *options.strings;
  lv_obj_t* body = create_body(options.content, metrics);

  const auto status = options.status;
  if (status != nullptr) {
    lv_obj_t* info = create_info_card(body, metrics);
    add_info_row(info, metrics, strings.ufs_snapshot_interface,
                 format_interface_label(status->is_v2, status->version));
    add_info_row(info, metrics, strings.ufs_snapshot_controller_status, status->controller_status);
  }

  if (status == nullptr || status->items.empty()) {
    add_file_list_hint(create_file_list(body, metrics), metrics, strings.ufs_snapshot_empty);
    if (status != nullptr && status->has_clearable_state && options.clear_callback != nullptr) {
      lv_obj_t* clear_card = gui2_components::create_setting_card(
          body, metrics, strings.ufs_snapshot_clear_title, strings.ufs_snapshot_clear_summary,
          options.clear_callback, nullptr, options.press_guard_callback);
      lv_obj_set_style_text_color(lv_obj_get_child(lv_obj_get_child(clear_card, 0), 0),
                                  metrics.danger, LV_PART_MAIN);
    }
  } else {
    gui2_components::create_section_label(body, metrics, strings.ufs_snapshot_choose);
    lv_obj_t* list = create_file_list(body, metrics);
    for (size_t i = 0; i < status->items.size(); ++i) {
      const auto& item = status->items[i];
      const int* index = options.entry_indices == nullptr ? nullptr : &options.entry_indices[i];
      const char* title =
          item.timestamp.empty() ? strings.ufs_snapshot_time_unknown : item.timestamp.c_str();
      const std::string detail = format_entry_detail(strings, item);
      add_file_list_row(list, metrics, title, &kGui2IconRestore, metrics.accent,
                        index == nullptr ? nullptr : options.select_callback, index,
                        options.press_guard_callback, nullptr, detail.c_str());
    }
  }

  if (options.refresh_callback != nullptr) {
    gui2_components::create_flat_button(body, metrics, metrics.content_width,
                                        strings.ufs_snapshot_refresh, options.refresh_callback,
                                        options.press_guard_callback);
  }
}

void build_ufs_snapshot_detail_page(const ufs_snapshot_detail_page_options& options) {
  if (options.content == nullptr || options.metrics == nullptr || options.strings == nullptr ||
      options.item == nullptr)
    return;

  const auto& metrics = *options.metrics;
  const auto& strings = *options.strings;
  const auto& item = *options.item;
  lv_obj_t* body = create_body(options.content, metrics);

  lv_obj_t* info = create_info_card(body, metrics);
  add_info_row(info, metrics, strings.ufs_snapshot_time_label,
               item.timestamp.empty() ? strings.ufs_snapshot_time_unknown : item.timestamp);
  add_info_row(info, metrics, strings.ufs_snapshot_type_label,
               ufs_snapshot_category_label(strings, item.category));
  add_info_row(info, metrics, strings.ufs_snapshot_interface,
               format_interface_label(item.is_v2, options.version == nullptr ? "" : options.version));
  if (item.is_v2) {
    std::string slot_text = std::to_string(static_cast<unsigned>(item.slot));
    if (!item.slot_tag.empty()) slot_text += " (" + item.slot_tag + ")";
    add_info_row(info, metrics, strings.ufs_snapshot_slot_label, slot_text);
  }
  if (options.active_boot_slot != nullptr && options.active_boot_slot[0] != '\0') {
    add_info_row(info, metrics, strings.ufs_snapshot_boot_slot_label, options.active_boot_slot);
  }

  gui2_components::create_tip_card(body, metrics, strings.ufs_snapshot_detail_warning,
                                   metrics.warning, metrics.warning_surface);

  if (options.error_text != nullptr && options.error_text[0] != '\0') {
    gui2_components::create_tip_card(body, metrics, options.error_text, metrics.danger_soft,
                                     metrics.danger_surface_soft);
  }

  if (options.clear_callback != nullptr) {
    lv_obj_t* clear_card = gui2_components::create_setting_card(
        body, metrics, strings.ufs_snapshot_clear_title, strings.ufs_snapshot_clear_summary,
        options.clear_callback, nullptr, options.press_guard_callback);
    lv_obj_set_style_text_color(lv_obj_get_child(lv_obj_get_child(clear_card, 0), 0),
                                metrics.danger, LV_PART_MAIN);
  }
}

}  // namespace gui2_pages
