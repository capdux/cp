// Origin: /data/dev/capcode/_ref/opentui (56d3791, anomalyco/opentui, MIT) | packages/rust/crates/opentui-sys/src/generated.rs
// @cap/opentui — Private low-level C-ABI declarations (Phase 1: all 8 core ABI groups + runtime-abi.zig diagnostics)
// Strict-RAII compliant private C-ABI layer using usize opaque handles.

export * from "./_consts.cp";
import { OT_DIAGNOSTIC_MESSAGE_BYTES } from "./_consts.cp";

pub type OtStatus = i32;
pub type OtContextPtr = usize;
pub type OtCallbackPtr = usize;

// --- Runtime Diagnostics Structs (runtime-abi.zig) ---
pub @c struct ot_external_build_options {
    pub gpa_safe_stats: bool = false;
    pub gpa_memory_limit_tracking: bool = false;
}

pub @c struct ot_external_allocator_stats {
    pub total_requested_bytes: u64 = 0;
    pub active_allocations: u64 = 0;
    pub small_allocations: u64 = 0;
    pub large_allocations: u64 = 0;
    pub requested_bytes_valid: bool = false;
}

// --- C-ABI Structs ---
pub @c struct ot_handle {
    pub context_id: u64 = 0;
    pub slot: u32 = 0;
    pub generation: u32 = 0;
}

pub @c struct ot_scene_slider_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub orientation: u32 = 0;
    pub reserved: u32 = 0;
    pub min: f64 = 0.0;
    pub max: f64 = 0.0;
    pub value: f64 = 0.0;
    pub viewport_size: f64 = 0.0;
    pub foreground: [4]u16 = [0; 4];
    pub background: [4]u16 = [0; 4];
}

pub @c struct ot_scene_slider_thumb {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub size: f64 = 0.0;
    pub start: f64 = 0.0;
}

pub @c struct ot_scene_arrow_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub direction: u32 = 0;
    pub attributes: u32 = 0;
    pub foreground: [4]u16 = [0; 4];
    pub background: [4]u16 = [0; 4];
}

pub @c struct ot_scene_text_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub foreground: [4]u16 = [0; 4];
    pub background: [4]u16 = [0; 4];
    pub attributes: u32 = 0;
    pub wrap_mode: u32 = 0;
    pub truncate: u32 = 0;
    pub first_line_offset: u32 = 0;
    pub scroll_x: f64 = 0.0;
    pub scroll_y: f64 = 0.0;
    pub tab_indicator: u32 = 0;
    pub tab_color_set: u32 = 0;
    pub tab_color: [4]u16 = [0; 4];
    pub text_align: u32 = 0;
}

pub @c struct ot_scene_text_selection_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub operation: u32 = 0;
    pub behavior: u32 = 0;
    pub anchor_x: i32 = 0;
    pub anchor_y: i32 = 0;
    pub focus_x: i32 = 0;
    pub focus_y: i32 = 0;
    pub flags: u32 = 0;
    pub reserved: u32 = 0;
    pub background: [4]u16 = [0; 4];
    pub foreground: [4]u16 = [0; 4];
}

pub @c struct ot_styled_text_chunk {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub byte_count: u32 = 0;
    pub flags: u32 = 0;
    pub foreground: [4]u16 = [0; 4];
    pub background: [4]u16 = [0; 4];
    pub attributes: u32 = 0;
    pub reserved: u32 = 0;
    pub link_offset: u32 = 0;
    pub link_byte_count: u32 = 0;
}

pub @c struct ot_scene_text_info {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub byte_count: u32 = 0;
    pub text_length: u32 = 0;
    pub line_count: u32 = 0;
    pub virtual_line_count: u32 = 0;
    pub width_cols_max: u32 = 0;
    pub reserved: u32 = 0;
}

pub @c struct ot_scene_text_line {
    pub start_cols: u32 = 0;
    pub width_cols: u32 = 0;
    pub source_line: u32 = 0;
    pub wrap_index: u32 = 0;
}

pub @c struct ot_scene_paint_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub z_index: i32 = 0;
    pub opacity: f32 = 0.0;
    pub translate_x: f64 = 0.0;
    pub translate_y: f64 = 0.0;
    pub border_sides: u32 = 0;
    pub should_fill: u32 = 0;
    pub background: [4]u16 = [0; 4];
    pub border_color: [4]u16 = [0; 4];
    pub border_style: u32 = 0;
    pub focusable: u32 = 0;
    pub focused_border_color: [4]u16 = [0; 4];
    pub reserved: u32 = 0;
}

pub @c struct ot_scene_box_details {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub title_alignment: u32 = 0;
    pub bottom_title_alignment: u32 = 0;
    pub flags: u32 = 0;
    pub reserved: u32 = 0;
    pub title_color: [4]u16 = [0; 4];
    pub border_characters: [11]u32 = [0; 11];
}

pub @c struct ot_scene_box_sides {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub style_sides: u32 = 0;
    pub color_sides: u32 = 0;
    pub styles: [4]u32 = [0; 4];
    pub left_color: [4]u16 = [0; 4];
    pub bottom_color: [4]u16 = [0; 4];
    pub right_color: [4]u16 = [0; 4];
    pub top_color: [4]u16 = [0; 4];
}

pub @c struct ot_scene_style_value {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub unit: u32 = 0;
    pub value: f32 = 0.0;
}

pub @c struct ot_scene_layout {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub left: f32 = 0.0;
    pub top: f32 = 0.0;
    pub right: f32 = 0.0;
    pub bottom: f32 = 0.0;
    pub width: f32 = 0.0;
    pub height: f32 = 0.0;
    pub screen_x: f64 = 0.0;
    pub screen_y: f64 = 0.0;
}

pub @c struct ot_scene_stats {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub last_frame_time: f64 = 0.0;
    pub average_frame_time: f64 = 0.0;
    pub render_time: f64 = 0.0;
    pub stdout_write_time: f64 = 0.0;
    pub frame_count: u64 = 0;
    pub cells_updated: u32 = 0;
    pub average_cells_updated: u32 = 0;
    pub render_time_valid: u32 = 0;
    pub stdout_write_time_valid: u32 = 0;
    pub work_frame_id: u64 = 0;
    pub candidate_visits: u64 = 0;
    pub paint_visits: u64 = 0;
    pub view_preparations: u64 = 0;
    pub geometry_reads: u64 = 0;
    pub yoga_solves: u64 = 0;
    pub feedback_operations: u64 = 0;
    pub visibility_steps: u64 = 0;
    pub viewport_child_refreshes: u64 = 0;
    pub overlap_tests: u64 = 0;
    pub members_painted: u64 = 0;
    pub member_cells: u64 = 0;
    pub cells_cleared: u64 = 0;
    pub hit_cells_written: u64 = 0;
    pub hit_cells_cleared: u64 = 0;
    pub hit_cells_compared: u64 = 0;
    pub rows_compared: u64 = 0;
    pub rows_diffed: u64 = 0;
    pub full_path_reasons: u32 = 0;
    pub host_requests: u32 = 0;
    pub layout_rounds: u32 = 0;
    pub damage_rows: u32 = 0;
}

pub @c struct ot_scene_cursor_state {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub x: u32 = 0;
    pub y: u32 = 0;
    pub visible: u32 = 0;
    pub style: u32 = 0;
    pub blinking: u32 = 0;
    pub reserved: u32 = 0;
    pub r: f32 = 0.0;
    pub g: f32 = 0.0;
    pub b: f32 = 0.0;
    pub a: f32 = 0.0;
}

pub @c struct ot_scene_hooks {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub flags: u32 = 0;
    pub reserved: u32 = 0;
    pub generation: u64 = 0;
    pub initial_width: f64 = 0.0;
    pub initial_height: f64 = 0.0;
}

pub @c struct ot_scene_frame_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub background: [4]u16 = [0; 4];
    pub use_mouse: u32 = 0;
    pub excluded_hit_num: u32 = 0;
    pub max_layout_rounds: u32 = 0;
    pub max_host_requests: u32 = 0;
    pub preserve_unwritten: u32 = 0;
}

pub @c struct ot_scene_frame_request {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub session: ot_handle = .{};
    pub root: ot_handle = .{};
    pub node: ot_handle = .{};
    pub frame_id: u64 = 0;
    pub request_id: u64 = 0;
    pub layout_epoch: u64 = 0;
    pub hook_generation: u64 = 0;
    pub kind: u32 = 0;
    pub num: u32 = 0;
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub reserved: [2]u32 = [0; 2];
}

pub @c struct ot_scene_frame_geometry {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub flags: u32 = 0;
    pub reserved: u32 = 0;
    pub paint: ot_scene_layout = .{};
    pub public_layout: ot_scene_layout = .{};
}

pub @c struct ot_scene_paint_slot {
    pub node: ot_handle = .{};
    pub hook_generation: u64 = 0;
    pub num: u32 = 0;
    pub hooks: u32 = 0;
    pub clip_x: i32 = 0;
    pub clip_y: i32 = 0;
    pub clip_width: u32 = 0;
    pub clip_height: u32 = 0;
    pub opacity: f32 = 0.0;
    pub flags: u32 = 0;
    pub paint: ot_scene_layout = .{};
    pub public_layout: ot_scene_layout = .{};
}

pub @c struct ot_scene_property_update {
    pub node: ot_handle = .{};
    pub fields: u32 = 0;
    pub size_bytes: u32 = 0;
}

pub @c struct ot_scene_style_property {
    pub group: u8 = 0;
    pub kind: u8 = 0;
    pub edge: u8 = 0;
    pub unit: u8 = 0;
    pub flags: u32 = 0;
    pub value: f32 = 0.0;
    pub reserved: u32 = 0;
}

pub @c struct ot_scene_scroll_bar_options {
    pub policy: u32 = 0;
    pub placement: u32 = 0;
    pub thickness: u32 = 0;
    pub gap: u32 = 0;
    pub arrows: u32 = 0;
    pub reserved: u32 = 0;
    pub track_foreground: [4]u16 = [0; 4];
    pub track_background: [4]u16 = [0; 4];
}

pub @c struct ot_scene_scroll_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub axes: u32 = 0;
    pub follow: u32 = 0;
    pub culling: u32 = 0;
    pub fills: u32 = 0;
    pub padding: [4]f32 = [0.0; 4];
    pub wrapper_background: [4]u16 = [0; 4];
    pub viewport_background: [4]u16 = [0; 4];
    pub content_background: [4]u16 = [0; 4];
    pub bars: [2]ot_scene_scroll_bar_options = .{ .{}, .{} };
}

pub @c struct ot_scene_scroll_bar_state {
    pub visible: u32 = 0;
    pub reserved: u32 = 0;
    pub track: [4]f64 = [0.0; 4];
    pub start_arrow: [4]f64 = [0.0; 4];
    pub end_arrow: [4]f64 = [0.0; 4];
    pub thumb_start: f64 = 0.0;
    pub thumb_size: f64 = 0.0;
}

pub @c struct ot_scene_scroll_state {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub stuck: u32 = 0;
    pub changes: u32 = 0;
    pub generation: u64 = 0;
    pub offset: [2]f64 = [0.0; 2];
    pub max: [2]f64 = [0.0; 2];
    pub content: [4]f64 = [0.0; 4];
    pub viewport: [4]f64 = [0.0; 4];
    pub bars: [2]ot_scene_scroll_bar_state = .{ .{}, .{} };
}

pub @c struct ot_session_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub chunk_size: u32 = 0;
    pub span_capacity: u32 = 0;
    pub max_bytes: u64 = 0;
    pub control_capacity: u32 = 0;
    pub reserved: u32 = 0;
}

pub @c struct ot_output_ticket {
    pub session: ot_handle = .{};
    pub request_id: u64 = 0;
    pub byte_count: u32 = 0;
    pub reserved: u32 = 0;
}

pub @c struct ot_session_renderer_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub remote: u32 = 0;
    pub reserved: u32 = 0;
}

pub @c struct ot_session_renderer_env_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub remote_mode: u32 = 0;
    pub entry_count: u32 = 0;
    pub byte_count: u32 = 0;
    pub reserved: u32 = 0;
}

pub @c struct ot_split_snapshot {
    pub buffer: ot_handle = .{};
    pub row_columns: u32 = 0;
    pub flags: u32 = 0;
}

pub @c struct ot_split_control {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub command: u32 = 0;
    pub arguments: [6]u32 = [0; 6];
}

pub @c struct ot_session_renderer_state {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub frame_count: u64 = 0;
    pub frame_pending: u32 = 0;
    pub image_uploads_pending: u32 = 0;
    pub dropped_frames: u32 = 0;
    pub dropped_frame_bytes: u32 = 0;
}

pub @c struct ot_buffer_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub width_method: u32 = 0;
    pub flags: u32 = 0;
}

pub @c struct ot_unicode_char {
    pub width: u32 = 0;
    pub character: u32 = 0;
}

pub @c struct ot_edit_buffer_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub width_method: u32 = 0;
    pub flags: u32 = 0;
}

pub @c struct ot_edit_buffer_info {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub content_epoch: u64 = 0;
    pub byte_count: u32 = 0;
    pub line_count: u32 = 0;
    pub cursor_row: u32 = 0;
    pub cursor_col: u32 = 0;
    pub cursor_offset: u32 = 0;
    pub can_undo: u32 = 0;
    pub can_redo: u32 = 0;
    pub tab_width: u32 = 0;
}

pub @c struct ot_scene_editor_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub show_cursor: u32 = 0;
    pub style: u32 = 0;
    pub blinking: u32 = 0;
    pub reserved: u32 = 0;
    pub color: [4]u16 = [0; 4];
    pub mouse_pointer: u32 = 0;
    pub reserved2: u32 = 0;
}

pub @c struct ot_edit_position {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub valid: u32 = 0;
    pub row: u32 = 0;
    pub col: u32 = 0;
    pub offset: u32 = 0;
}

pub @c struct ot_editor_style {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub flags: u32 = 0;
    pub attributes: u32 = 0;
    pub foreground: [4]u16 = [0; 4];
    pub background: [4]u16 = [0; 4];
}

pub @c struct ot_edit_highlight {
    pub start: u32 = 0;
    pub end: u32 = 0;
    pub style_id: u32 = 0;
    pub priority: u32 = 0;
    pub hl_ref: u32 = 0;
}

pub @c struct ot_highlight_run {
    pub start_byte: u32 = 0;
    pub end_byte: u32 = 0;
    pub group_set: u32 = 0;
}

pub @c struct ot_edit_mark {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub id: u32 = 0;
    pub kind: u32 = 0;
    pub flags: u32 = 0;
    pub style: u32 = 0;
    pub value: ot_editor_style = .{};
    pub priority: u32 = 0;
    pub start: u32 = 0;
    pub end: u32 = 0;
    pub start_byte: u32 = 0;
    pub end_byte: u32 = 0;
}

pub @c struct ot_markdown_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub flags: u32 = 0;
    pub source_byte_limit: u32 = 0;
    pub syntax_style: ot_handle = .{};
    pub hook_filter_byte_count: u32 = 0;
    pub reserved: u32 = 0;
    pub hook_filter: [256]u8 = [0; 256];
}

pub @c struct ot_markdown_result {
    pub changed_block_count: u32 = 0;
    pub committed_top_level_count: u32 = 0;
    pub removed_from_index: u32 = 0;
}

pub @c struct ot_markdown_block {
    pub index: u32 = 0;
    pub parent_index: u32 = 0;
    pub kind: u16 = 0;
    pub flags: u16 = 0;
    pub source_start_byte: u32 = 0;
    pub source_end_byte: u32 = 0;
    pub info_start_byte: u32 = 0;
    pub info_end_byte: u32 = 0;
    pub number: u32 = 0;
}

pub @c struct ot_editor_viewport {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub x: u32 = 0;
    pub y: u32 = 0;
    pub width: u32 = 0;
    pub height: u32 = 0;
}

pub @c struct ot_editor_selection {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub operation: u32 = 0;
    pub behavior: u32 = 0;
    pub start: u32 = 0;
    pub end: u32 = 0;
    pub anchor_x: i32 = 0;
    pub anchor_y: i32 = 0;
    pub focus_x: i32 = 0;
    pub focus_y: i32 = 0;
    pub update_cursor: u32 = 0;
    pub follow_cursor: u32 = 0;
    pub flags: u32 = 0;
    pub reserved: u32 = 0;
    pub foreground: [4]u16 = [0; 4];
    pub background: [4]u16 = [0; 4];
}

pub @c struct ot_editor_view_info {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub virtual_line_count: u32 = 0;
    pub total_virtual_line_count: u32 = 0;
    pub selection_present: u32 = 0;
    pub selection_start: u32 = 0;
    pub selection_end: u32 = 0;
    pub selection_occupancy: u32 = 0;
}

pub @c struct ot_editor_position {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub visual_row: u32 = 0;
    pub visual_col: u32 = 0;
    pub logical_row: u32 = 0;
    pub logical_col: u32 = 0;
    pub offset: u32 = 0;
}

pub @c struct ot_editor_measure {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub line_count: u32 = 0;
    pub width_cols_max: u32 = 0;
}

pub @c struct ot_image_draw_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub flags: u32 = 0;
    pub protocol: u32 = 0;
    pub x: i32 = 0;
    pub y: i32 = 0;
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub pixel_width: u32 = 0;
    pub pixel_height: u32 = 0;
    pub source_x: u32 = 0;
    pub source_y: u32 = 0;
    pub source_width: u32 = 0;
    pub source_height: u32 = 0;
    pub reserved: [2]u32 = [0; 2];
}

pub @c struct ot_session_kitty_image_transport {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub requested: u32 = 0;
    pub effective: u32 = 0;
    pub file_state: u32 = 0;
    pub fallback: u32 = 0;
    pub pending_files: u32 = 0;
    pub pending_bytes: u32 = 0;
}

pub @c struct ot_text_buffer_info {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub content_epoch: u64 = 0;
    pub byte_count: u32 = 0;
    pub text_length: u32 = 0;
    pub line_count: u32 = 0;
    pub highlight_count: u32 = 0;
    pub tab_width: u32 = 0;
    pub reserved: u32 = 0;
}

pub @c struct ot_text_buffer_replacement {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub buffer: ot_handle = .{};
    pub view: ot_handle = .{};
    pub byte_offset: u32 = 0;
    pub byte_count: u32 = 0;
    pub chunk_offset: u32 = 0;
    pub chunk_count: u32 = 0;
}

pub @c struct ot_text_buffer_replacement_info {
    pub text_length: u32 = 0;
    pub byte_count: u32 = 0;
}

pub @c struct ot_buffer_draw_header {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub operation: u32 = 0;
    pub flags: u32 = 0;
}

pub @c struct ot_buffer_draw_clear {
    pub header: ot_buffer_draw_header = .{};
    pub background: [4]u16 = [0; 4];
}

pub @c struct ot_buffer_draw_fill {
    pub header: ot_buffer_draw_header = .{};
    pub x: i32 = 0;
    pub y: i32 = 0;
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub background: [4]u16 = [0; 4];
}

pub @c struct ot_buffer_draw_text_record {
    pub header: ot_buffer_draw_header = .{};
    pub x: i32 = 0;
    pub y: i32 = 0;
    pub attributes: u32 = 0;
    pub foreground: [4]u16 = [0; 4];
    pub background: [4]u16 = [0; 4];
    pub max_width: u32 = 0;
}

pub @c struct ot_buffer_draw_cell {
    pub header: ot_buffer_draw_header = .{};
    pub x: i32 = 0;
    pub y: i32 = 0;
    pub character: u32 = 0;
    pub attributes: u32 = 0;
    pub foreground: [4]u16 = [0; 4];
    pub background: [4]u16 = [0; 4];
}

pub @c struct ot_buffer_draw_box {
    pub header: ot_buffer_draw_header = .{};
    pub x: i32 = 0;
    pub y: i32 = 0;
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub packed_options: u32 = 0;
    pub foreground: [4]u16 = [0; 4];
    pub background: [4]u16 = [0; 4];
    pub title_color: [4]u16 = [0; 4];
    pub border_chars: [11]u32 = [0; 11];
}

pub @c struct ot_buffer_draw_compose {
    pub header: ot_buffer_draw_header = .{};
    pub x: i32 = 0;
    pub y: i32 = 0;
    pub source_x: u32 = 0;
    pub source_y: u32 = 0;
    pub source_width: u32 = 0;
    pub source_height: u32 = 0;
}

pub @c struct ot_buffer_draw_alpha {
    pub header: ot_buffer_draw_header = .{};
    pub enabled: u32 = 0;
}

pub @c struct ot_buffer_grid_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub flags: u32 = 0;
    pub reserved: u32 = 0;
    pub foreground: [4]u16 = [0; 4];
    pub background: [4]u16 = [0; 4];
    pub border_chars: [11]u32 = [0; 11];
}

pub @c struct ot_buffer_lease_snapshot {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub lease: ot_handle = .{};
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub generation: u64 = 0;
    pub char_ptr: u64 = 0;
    pub fg_ptr: u64 = 0;
    pub bg_ptr: u64 = 0;
    pub attributes_ptr: u64 = 0;
    pub reserved: u64 = 0;
}

pub @c struct ot_session_terminal_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub flags: u32 = 0;
    pub kitty_keyboard_flags: u32 = 0;
}

pub @c struct ot_session_control_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub kind: u32 = 0;
    pub argument: u32 = 0;
    pub reserved: u32 = 0;
}

pub @c struct ot_session_cursor_update {
    pub fields: u32 = 0;
    pub x: i32 = 0;
    pub y: i32 = 0;
    pub visible: u8 = 0;
    pub style: u8 = 0;
    pub blinking: u8 = 0;
    pub mouse_pointer: u8 = 0;
    pub color: [4]u16 = [0; 4];
}

pub @c struct ot_session_program_status {
    pub state: u32 = 0;
    pub kind: u32 = 0;
    pub fields: u32 = 0;
    pub progress: u32 = 0;
    pub id_len: u32 = 0;
    pub app_len: u32 = 0;
    pub title_len: u32 = 0;
    pub message_len: u32 = 0;
}

pub @c struct ot_session_program_resume {
    pub time: u64 = 0;
    pub pid: u32 = 0;
    pub flags: u32 = 0;
    pub token_len: u32 = 0;
    pub cwd_len: u32 = 0;
    pub argc: u32 = 0;
    pub reserved: u32 = 0;
}

pub @c struct ot_session_capabilities {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub flags: u32 = 0;
    pub width_method: u32 = 0;
    pub multiplexer: u32 = 0;
    pub image_protocol: u32 = 0;
    pub osc52_support: u32 = 0;
    pub kitty_keyboard_flags: u32 = 0;
    pub term_name_len: u32 = 0;
    pub term_version_len: u32 = 0;
    pub term_from_xtversion: u32 = 0;
    pub reserved: u32 = 0;
    pub term_name: [64]u8 = [0; 64];
    pub term_version: [32]u8 = [0; 32];
}

pub @c struct ot_session_pump_result {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub status: u32 = 0;
    pub reserved: u32 = 0;
    pub deadline_ns: u64 = 0;
}

pub @c struct ot_input_event {
    pub kind: u8 = 0;
    pub action: u8 = 0;
    pub modifiers: u8 = 0;
    pub flags: u8 = 0;
    pub code: u32 = 0;
    pub base_code: u32 = 0;
    pub x: u16 = 0;
    pub y: u16 = 0;
    pub raw_offset: u32 = 0;
    pub raw_len: u32 = 0;
    pub text_offset: u32 = 0;
    pub text_len: u32 = 0;
}

pub @c struct ot_input_drain {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub consumed: u32 = 0;
    pub count: u32 = 0;
    pub payload_len: u32 = 0;
    pub discarded: u32 = 0;
    pub deadline_ns: u64 = 0;
}

pub @c struct ot_context_options {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub flags: u32 = 0;
    pub object_capacity: u32 = 0;
    pub render_cells_max: u32 = 0;
    pub reserved: [3]u32 = [0; 3];
}

pub @c struct ot_context_error {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub status: i32 = 0;
    pub reserved: u32 = 0;
}

pub @c struct ot_diagnostic {
    pub level: u32 = 0;
    pub message_len: u32 = 0;
    pub flags: u32 = 0;
    pub reserved: u32 = 0;
    pub message: [4096]u8 = [0; 4096];
}

pub @c struct ot_diagnostic_drain {
    pub struct_size: u32 = 0;
    pub abi_version: u32 = 0;
    pub count: u32 = 0;
    pub remaining: u32 = 0;
    pub dropped: u64 = 0;
}

// --- C-ABI Functions (Phase 1: 224 ot_* + 4 runtime-abi.zig = 228 symbols) ---
pub @c {
    // Runtime Diagnostics (runtime-abi.zig)
    fn setLogCallback(callback: usize);
    fn getArenaAllocatedBytes(): u64;
    fn getBuildOptions(out_ptr: *ot_external_build_options);
    fn getAllocatorStats(out_ptr: *ot_external_allocator_stats);

    fn ot_scene_set_hooks(context: usize, node: (*const ot_handle)?, scene_hooks: (*const ot_scene_hooks)?): i32;
    fn ot_scene_frame_step_with_geometry(context: usize, session: (*const ot_handle)?, previous: (*const ot_scene_frame_request)?, scene_frame_options: (*const ot_scene_frame_options)?, recording: ([*]const u8)?, recording_length: u32, out_request: (*ot_scene_frame_request)?, out_geometry: (*ot_scene_frame_geometry)?): i32;
    fn ot_scene_frame_get_paint_slots(context: usize, session: (*const ot_handle)?, record_request: (*const ot_scene_frame_request)?, out_slots: ([*]ot_scene_paint_slot)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_scene_frame_cancel(context: usize, session: (*const ot_handle)?, frame_id: u64): i32;
    fn ot_scene_create_node(context: usize, session: (*const ot_handle)?, kind: u32, num: u32, out_node: (*ot_handle)?): i32;
    fn ot_scene_destroy_node(context: usize, node: (*const ot_handle)?): i32;
    fn ot_scene_move_node(context: usize, node: (*const ot_handle)?, parent: (*const ot_handle)?, index: u32): i32;
    fn ot_scene_clear_children(context: usize, node: (*const ot_handle)?): i32;
    fn ot_scene_set_measure(context: usize, node: (*const ot_handle)?, callback: usize): i32;
    fn ot_scene_has_measure(context: usize, node: (*const ot_handle)?, out_enabled: (*u32)?): i32;
    fn ot_scene_reaches_hooks(context: usize, node: (*const ot_handle)?, out_reached: (*u32)?): i32;
    fn ot_scene_painted(context: usize, node: (*const ot_handle)?, out_painted: (*u32)?): i32;
    fn ot_scene_mark_dirty(context: usize, node: (*const ot_handle)?): i32;
    fn ot_scene_set_style(context: usize, node: (*const ot_handle)?, group: u32, kind: u32, edge: u32, unit: u32, value: f32, flags: u32): i32;
    fn ot_scene_get_style(context: usize, node: (*const ot_handle)?, group: u32, kind: u32, edge: u32, out_value: (*ot_scene_style_value)?): i32;
    fn ot_scene_set_paint(context: usize, node: (*const ot_handle)?, scene_paint_options: (*const ot_scene_paint_options)?): i32;
    fn ot_scene_flush(context: usize, updates: ([*]const u8)?, byte_count: u32, out_applied: (*u32)?): i32;
    fn ot_scene_set_surface(context: usize, node: (*const ot_handle)?, buffer: (*const ot_handle)?): i32;
    fn ot_scene_set_box_details(context: usize, node: (*const ot_handle)?, scene_box_details: (*const ot_scene_box_details)?, title: ([*]const u8)?, title_bytes: u32, bottom_title: ([*]const u8)?, bottom_title_bytes: u32): i32;
    fn ot_scene_set_box_sides(context: usize, node: (*const ot_handle)?, scene_box_sides: (*const ot_scene_box_sides)?): i32;
    fn ot_scene_set_viewport(context: usize, node: (*const ot_handle)?, viewport: (*const ot_handle)?): i32;
    fn ot_scene_set_scroll(context: usize, node: (*const ot_handle)?, scene_scroll_options: (*const ot_scene_scroll_options)?): i32;
    fn ot_scene_set_scroll_arrow(context: usize, node: (*const ot_handle)?, axis: u32, end: u32, scene_arrow_options: (*const ot_scene_arrow_options)?, text: ([*]const u8)?, byte_count: u32): i32;
    fn ot_scene_scroll_to(context: usize, node: (*const ot_handle)?, x: f64, y: f64, flags: u32, out_state: (*ot_scene_scroll_state)?): i32;
    fn ot_scene_scroll_request(context: usize, node: (*const ot_handle)?, kind: u32, target: (*const ot_handle)?, align_mode: u32, inset: u32, out_state: (*ot_scene_scroll_state)?): i32;
    fn ot_scene_get_scroll(context: usize, node: (*const ot_handle)?, out_state: (*ot_scene_scroll_state)?): i32;
    fn ot_scene_set_focus(context: usize, node: (*const ot_handle)?, focused: u32): i32;
    fn ot_scene_set_slider(context: usize, node: (*const ot_handle)?, scene_slider_options: (*const ot_scene_slider_options)?): i32;
    fn ot_scene_set_arrow(context: usize, node: (*const ot_handle)?, scene_arrow_options: (*const ot_scene_arrow_options)?, text: ([*]const u8)?, byte_count: u32): i32;
    fn ot_scene_get_slider_thumb(context: usize, node: (*const ot_handle)?, out_thumb: (*ot_scene_slider_thumb)?): i32;
    fn ot_scene_set_text(context: usize, node: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32): i32;
    fn ot_scene_set_styled_text(context: usize, node: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32, chunks: ([*]const ot_styled_text_chunk)?, chunk_count: u32, urls: ([*]const u8)?, url_byte_count: u32): i32;
    fn ot_scene_set_text_options(context: usize, node: (*const ot_handle)?, scene_text_options: (*const ot_scene_text_options)?): i32;
    fn ot_scene_set_text_selection(context: usize, node: (*const ot_handle)?, scene_text_selection_options: (*const ot_scene_text_selection_options)?, out_changed: (*u32)?): i32;
    fn ot_scene_get_text_selection(context: usize, node: (*const ot_handle)?, out_packed: (*u64)?): i32;
    fn ot_scene_get_selected_text(context: usize, node: (*const ot_handle)?, bytes: ([*]u8)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_scene_get_text(context: usize, node: (*const ot_handle)?, bytes: ([*]u8)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_scene_get_text_info(context: usize, node: (*const ot_handle)?, out_info: (*ot_scene_text_info)?): i32;
    fn ot_scene_get_text_lines(context: usize, node: (*const ot_handle)?, first_line: u32, lines: ([*]ot_scene_text_line)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_scene_get_text_byte_at(context: usize, node: (*const ot_handle)?, x: i32, y: i32, out_byte: (*u32)?): i32;
    fn ot_scene_get_layout(context: usize, node: (*const ot_handle)?, observation: u32, out_layout: (*ot_scene_layout)?): i32;
    fn ot_scene_paint(context: usize, session: (*const ot_handle)?, background: ([*]const u16)?, use_mouse: u32, excluded_hit_num: u32, out_frame: (*ot_scene_frame_request)?): i32;
    fn ot_scene_hit_test(context: usize, session: (*const ot_handle)?, x: i32, y: i32, out_num: (*u32)?): i32;
    fn ot_scene_hit_test_excluding(context: usize, session: (*const ot_handle)?, x: i32, y: i32, excluded_num: u32, out_num: (*u32)?): i32;
    fn ot_scene_get_stats(context: usize, session: (*const ot_handle)?, out_stats: (*ot_scene_stats)?): i32;
    fn ot_scene_set_debug_flags(context: usize, session: (*const ot_handle)?, flags: u32): i32;
    fn ot_scene_get_cursor_state(context: usize, session: (*const ot_handle)?, out_state: (*ot_scene_cursor_state)?): i32;
    fn ot_scene_frame_copy_buffer(context: usize, session: (*const ot_handle)?, scene_frame_request: (*const ot_scene_frame_request)?, target: (*const ot_handle)?): i32;
    fn ot_scene_measure_layout(context: usize, session: (*const ot_handle)?, root: (*const ot_handle)?): i32;
    fn ot_session_render_split(context: usize, session: (*const ot_handle)?, scene_frame_request: (*const ot_scene_frame_request)?, split_snapshot: (*const ot_split_snapshot)?, count: u32, pinned_render_offset: u32, force: u32, out_status: (*u32)?): i32;
    fn ot_session_split_control(context: usize, session: (*const ot_handle)?, split_control: (*const ot_split_control)?, out_offset: (*u32)?): i32;
    fn ot_session_set_screen(context: usize, session: (*const ot_handle)?, alternate: u32, width: u32, height: u32, trailing_output: ([*]const u8)?, byte_count: u32): i32;
    fn ot_session_sync_detached(context: usize, session: (*const ot_handle)?, parent: (*const ot_handle)?): i32;
    fn ot_unicode_create(context: usize, bytes: ([*]const u8)?, byte_count: u32, width_method: u32, out_unicode: (*ot_handle)?): i32;
    fn ot_unicode_destroy(context: usize, unicode: (*const ot_handle)?): i32;
    fn ot_unicode_get(context: usize, unicode: (*const ot_handle)?, characters: ([*]ot_unicode_char)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_buffer_draw_unicode(context: usize, target: (*const ot_handle)?, frame: (*const ot_scene_frame_request)?, unicode: (*const ot_handle)?, index: u32, x: i32, y: i32, foreground: ([*]const u16)?, background: ([*]const u16)?, attributes: u32): i32;
    fn ot_edit_buffer_create(context: usize, edit_buffer_options: (*const ot_edit_buffer_options)?, out_edit_buffer: (*ot_handle)?): i32;
    fn ot_edit_buffer_destroy(context: usize, edit_buffer: (*const ot_handle)?): i32;
    fn ot_editor_view_create(context: usize, edit_buffer: (*const ot_handle)?, width: u32, height: u32, out_view: (*ot_handle)?): i32;
    fn ot_editor_view_destroy(context: usize, view: (*const ot_handle)?): i32;
    fn ot_syntax_style_create(context: usize, out_style: (*ot_handle)?): i32;
    fn ot_syntax_style_destroy(context: usize, style: (*const ot_handle)?): i32;
    fn ot_edit_buffer_set_syntax_style(context: usize, edit_buffer: (*const ot_handle)?, style: (*const ot_handle)?): i32;
    fn ot_edit_buffer_set_text(context: usize, edit_buffer: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32, preserve_history: u32): i32;
    fn ot_edit_buffer_insert_text(context: usize, edit_buffer: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32): i32;
    fn ot_edit_buffer_delete_range(context: usize, edit_buffer: (*const ot_handle)?, start_row: u32, start_col: u32, end_row: u32, end_col: u32): i32;
    fn ot_edit_buffer_set_cursor(context: usize, edit_buffer: (*const ot_handle)?, row: u32, col: u32): i32;
    fn ot_edit_buffer_get_text(context: usize, edit_buffer: (*const ot_handle)?, bytes: ([*]u8)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_edit_buffer_get_info(context: usize, edit_buffer: (*const ot_handle)?, out_info: (*ot_edit_buffer_info)?): i32;
    fn ot_edit_buffer_set_tab_width(context: usize, edit_buffer: (*const ot_handle)?, width: u32): i32;
    fn ot_edit_buffer_command(context: usize, handle: (*const ot_handle)?, command: u32, argument: u32): i32;
    fn ot_edit_buffer_history(context: usize, handle: (*const ot_handle)?, redo: u32, bytes: ([*]u8)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_edit_buffer_get_position(context: usize, handle: (*const ot_handle)?, query: u32, a: u32, b: u32, out_position: (*ot_edit_position)?): i32;
    fn ot_edit_buffer_get_range(context: usize, handle: (*const ot_handle)?, by_coords: u32, start_row: u32, start_col: u32, end_row: u32, end_col: u32, bytes: ([*]u8)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_edit_buffer_convert_offset(context: usize, edit_buffer: (*const ot_handle)?, conversion: u32, value: u32, out_value: (*u32)?): i32;
    fn ot_edit_buffer_measure_text(context: usize, edit_buffer: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32, out_width: (*u32)?): i32;
    fn ot_edit_measure_text(context: usize, bytes: ([*]const u8)?, byte_count: u32, width_method: u32, tab_width: u32, out_width: (*u32)?): i32;
    fn ot_edit_buffer_set_defaults(context: usize, handle: (*const ot_handle)?, mask: u32, editor_style: (*const ot_editor_style)?): i32;
    fn ot_syntax_style_register(context: usize, handle: (*const ot_handle)?, name: ([*]const u8)?, byte_count: u32, editor_style: (*const ot_editor_style)?, out_id: (*u32)?): i32;
    fn ot_syntax_style_resolve(context: usize, handle: (*const ot_handle)?, name: ([*]const u8)?, byte_count: u32, out_id: (*u32)?): i32;
    fn ot_syntax_style_get_count(context: usize, handle: (*const ot_handle)?, out_count: (*u32)?): i32;
    fn ot_edit_buffer_highlight(context: usize, handle: (*const ot_handle)?, operation: u32, argument: u32, highlight: (*const ot_edit_highlight)?): i32;
    fn ot_edit_buffer_get_highlights(context: usize, handle: (*const ot_handle)?, line: u32, highlights: ([*]ot_edit_highlight)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_context_group_set(context: usize, names: ([*]const u8)?, name_byte_count: u32, name_end_bytes: ([*]const u32)?, name_count: u32, out_group_set: (*u32)?): i32;
    fn ot_edit_buffer_set_layer(context: usize, handle: (*const ot_handle)?, layer_id: u32, start_byte: u32, end_byte: u32, runs: ([*]const ot_highlight_run)?, run_count: u32): i32;
    fn ot_edit_buffer_mark(context: usize, handle: (*const ot_handle)?, operation: u32, mark: (*const ot_edit_mark)?, out_id: (*u32)?): i32;
    fn ot_edit_buffer_get_marks(context: usize, handle: (*const ot_handle)?, id: u32, kind: u32, marks: ([*]ot_edit_mark)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_markdown_create(context: usize, markdown_options: (*const ot_markdown_options)?, out_doc: (*ot_handle)?): i32;
    fn ot_markdown_destroy(context: usize, doc: (*const ot_handle)?): i32;
    fn ot_markdown_set_options(context: usize, doc: (*const ot_handle)?, markdown_options: (*const ot_markdown_options)?, out: (*ot_markdown_result)?): i32;
    fn ot_markdown_append(context: usize, doc: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32, out: (*ot_markdown_result)?): i32;
    fn ot_markdown_set(context: usize, doc: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32, out: (*ot_markdown_result)?): i32;
    fn ot_markdown_finish(context: usize, doc: (*const ot_handle)?, out: (*ot_markdown_result)?): i32;
    fn ot_markdown_get_source(context: usize, doc: (*const ot_handle)?, out_bytes: *([*]const u8)?, out_byte_count: (*u32)?): i32;
    fn ot_markdown_read_changes(context: usize, doc: (*const ot_handle)?, blocks: ([*]ot_markdown_block)?, block_capacity: u32, out_block_count: (*u32)?): i32;
    fn ot_markdown_read_source(context: usize, doc: (*const ot_handle)?, block_index: u32, bytes: ([*]u8)?, byte_capacity: u32, out_byte_count: (*u32)?): i32;
    fn ot_markdown_read_leaf(context: usize, doc: (*const ot_handle)?, block_index: u32, bytes: ([*]u8)?, byte_capacity: u32, out_byte_count: (*u32)?, chunks: ([*]ot_styled_text_chunk)?, spans: ([*]u32)?, chunk_capacity: u32, out_chunk_count: (*u32)?, urls: ([*]u8)?, url_byte_capacity: u32, out_url_byte_count: (*u32)?): i32;
    fn ot_markdown_bind(context: usize, doc: (*const ot_handle)?, block_index: u32, text_node: (*const ot_handle)?): i32;
    fn ot_editor_view_set_viewport(context: usize, handle: (*const ot_handle)?, editor_viewport: (*const ot_editor_viewport)?, size_only: u32, move_cursor: u32): i32;
    fn ot_editor_view_get_viewport(context: usize, handle: (*const ot_handle)?, out_viewport: (*ot_editor_viewport)?): i32;
    fn ot_editor_view_set_scroll_margin(context: usize, handle: (*const ot_handle)?, margin: f32): i32;
    fn ot_editor_view_command(context: usize, handle: (*const ot_handle)?, command: u32, argument: u32): i32;
    fn ot_editor_view_replace_selection(context: usize, handle: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32, out_steps: (*u32)?): i32;
    fn ot_editor_view_set_tab_color(context: usize, handle: (*const ot_handle)?, color: ([*]const u16)?): i32;
    fn ot_editor_view_select(context: usize, handle: (*const ot_handle)?, editor_selection: (*const ot_editor_selection)?, out_changed: (*u32)?): i32;
    fn ot_editor_view_get_info(context: usize, handle: (*const ot_handle)?, follow_cursor: u32, out_info: (*ot_editor_view_info)?): i32;
    fn ot_editor_view_get_selection(context: usize, handle: (*const ot_handle)?, out_info: (*ot_editor_view_info)?): i32;
    fn ot_editor_view_get_selected_text(context: usize, handle: (*const ot_handle)?, bytes: ([*]u8)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_editor_view_get_position(context: usize, handle: (*const ot_handle)?, query: u32, out_position: (*ot_editor_position)?): i32;
    fn ot_editor_view_get_lines(context: usize, handle: (*const ot_handle)?, logical: u32, lines: ([*]ot_scene_text_line)?, capacity: u32, out_info: (*ot_editor_measure)?): i32;
    fn ot_editor_view_measure(context: usize, handle: (*const ot_handle)?, width: u32, height: u32, out_info: (*ot_editor_measure)?): i32;
    fn ot_editor_view_set_placeholder(context: usize, handle: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32, chunks: ([*]const ot_styled_text_chunk)?, chunk_count: u32): i32;
    fn ot_context_set_edit_event_callback(context: usize, callback: usize): i32;
    fn ot_context_set_selection_colors(context: usize, background: ([*]const u16)?, foreground: ([*]const u16)?): i32;
    fn ot_scene_set_editor_view(context: usize, node: (*const ot_handle)?, view: (*const ot_handle)?): i32;
    fn ot_scene_set_editor_options(context: usize, node: (*const ot_handle)?, scene_editor_options: (*const ot_scene_editor_options)?): i32;
    fn ot_scene_set_image(context: usize, node: (*const ot_handle)?, image: (*const ot_handle)?, fit: u32, protocol: u32, buffer: (*const ot_handle)?): i32;
    fn ot_scene_set_crop(context: usize, node: (*const ot_handle)?, left: u32, top: u32, width: u32, height: u32): i32;
    fn ot_scene_set_video(context: usize, node: (*const ot_handle)?, fit: u32, buffer: (*const ot_handle)?): i32;
    fn ot_buffer_draw_image(context: usize, target: (*const ot_handle)?, frame: (*const ot_scene_frame_request)?, image: (*const ot_handle)?, image_draw_options: (*const ot_image_draw_options)?, out_drawn: (*u32)?): i32;
    fn ot_session_set_image_resolution(context: usize, session: (*const ot_handle)?, terminal_width: u32, terminal_height: u32, pixel_width: u32, pixel_height: u32): i32;
    fn ot_session_set_kitty_image_transport(context: usize, session: (*const ot_handle)?, mode: u32): i32;
    fn ot_session_get_kitty_image_transport(context: usize, session: (*const ot_handle)?, out_status: (*ot_session_kitty_image_transport)?): i32;
    fn ot_session_poll_kitty_image_transport(context: usize, session: (*const ot_handle)?, now_ns: u64, out_retry: (*u32)?): i32;
    fn ot_session_cancel_kitty_image_transport(context: usize, session: (*const ot_handle)?, failed: u32): i32;
    fn ot_session_process_kitty_image_reply(context: usize, session: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32, out_result: (*u32)?): i32;
    fn ot_session_start_kitty_file_probe(context: usize, session: (*const ot_handle)?): i32;
    fn ot_text_buffer_create(context: usize, edit_buffer_options: (*const ot_edit_buffer_options)?, out_buffer: (*ot_handle)?): i32;
    fn ot_text_buffer_destroy(context: usize, handle: (*const ot_handle)?): i32;
    fn ot_text_buffer_view_create(context: usize, buffer: (*const ot_handle)?, out_view: (*ot_handle)?): i32;
    fn ot_text_buffer_view_destroy(context: usize, handle: (*const ot_handle)?): i32;
    fn ot_text_buffer_set_text(context: usize, handle: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32): i32;
    fn ot_text_buffer_append(context: usize, handle: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32): i32;
    fn ot_text_buffer_clear(context: usize, handle: (*const ot_handle)?, reset: u32): i32;
    fn ot_text_buffer_set_styled_text(context: usize, handle: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32, styled_text_chunk: (*const ot_styled_text_chunk)?, chunk_count: u32, urls: ([*]const u8)?, url_byte_count: u32): i32;
    fn ot_text_buffer_replace_styled_batch(context: usize, text_buffer_replacement: (*const ot_text_buffer_replacement)?, count: u32, bytes: ([*]const u8)?, byte_count: u32, styled_text_chunk: (*const ot_styled_text_chunk)?, chunk_count: u32, urls: ([*]const u8)?, url_byte_count: u32, out: ([*]ot_text_buffer_replacement_info)?): i32;
    fn ot_text_buffer_set_syntax_style(context: usize, handle: (*const ot_handle)?, style: (*const ot_handle)?): i32;
    fn ot_text_buffer_get_info(context: usize, handle: (*const ot_handle)?, out_text_buffer_info: (*ot_text_buffer_info)?): i32;
    fn ot_text_buffer_get_text(context: usize, handle: (*const ot_handle)?, out_bytes: ([*]u8)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_text_buffer_get_range(context: usize, handle: (*const ot_handle)?, start: u32, end: u32, out_bytes: ([*]u8)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_text_buffer_set_defaults(context: usize, handle: (*const ot_handle)?, mask: u32, editor_style: (*const ot_editor_style)?): i32;
    fn ot_text_buffer_set_tab_width(context: usize, handle: (*const ot_handle)?, width: u32): i32;
    fn ot_text_buffer_set_width_method(context: usize, handle: (*const ot_handle)?, width_method: u32): i32;
    fn ot_text_buffer_highlight(context: usize, handle: (*const ot_handle)?, operation: u32, argument: u32, edit_highlight: (*const ot_edit_highlight)?): i32;
    fn ot_text_buffer_get_highlights(context: usize, handle: (*const ot_handle)?, line: u32, out_edit_highlight: (*ot_edit_highlight)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_text_buffer_set_layer(context: usize, handle: (*const ot_handle)?, layer_id: u32, start_byte: u32, end_byte: u32, runs: ([*]const ot_highlight_run)?, run_count: u32): i32;
    fn ot_text_buffer_view_set_viewport(context: usize, handle: (*const ot_handle)?, editor_viewport: (*const ot_editor_viewport)?, size_only: u32): i32;
    fn ot_text_buffer_view_command(context: usize, handle: (*const ot_handle)?, command: u32, argument: u32): i32;
    fn ot_text_buffer_view_set_tab_color(context: usize, handle: (*const ot_handle)?, color: ([*]const u16)?): i32;
    fn ot_text_buffer_view_select(context: usize, handle: (*const ot_handle)?, editor_selection: (*const ot_editor_selection)?, out_changed: (*u32)?): i32;
    fn ot_text_buffer_view_get_info(context: usize, handle: (*const ot_handle)?, out_editor_view_info: (*ot_editor_view_info)?): i32;
    fn ot_text_buffer_view_get_selected_text(context: usize, handle: (*const ot_handle)?, out_bytes: ([*]u8)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_text_buffer_view_get_lines(context: usize, handle: (*const ot_handle)?, logical: u32, first_line: u32, out_scene_text_line: (*ot_scene_text_line)?, capacity: u32, out_editor_measure: (*ot_editor_measure)?): i32;
    fn ot_text_buffer_view_measure(context: usize, handle: (*const ot_handle)?, width: u32, height: u32, out_editor_measure: (*ot_editor_measure)?): i32;
    fn ot_scene_set_text_view(context: usize, node: (*const ot_handle)?, view: (*const ot_handle)?): i32;
    fn ot_scene_set_text_view_paint(context: usize, node: (*const ot_handle)?, enabled: u32): i32;
    fn ot_buffer_draw_text_view(context: usize, target: (*const ot_handle)?, scene_frame_request: (*const ot_scene_frame_request)?, view: (*const ot_handle)?, x: i32, y: i32): i32;
    fn ot_buffer_draw_editor_view(context: usize, target: (*const ot_handle)?, scene_frame_request: (*const ot_scene_frame_request)?, view: (*const ot_handle)?, x: i32, y: i32): i32;
    fn ot_buffer_draw_scene_body(context: usize, target: (*const ot_handle)?, scene_frame_request: (*const ot_scene_frame_request)?, node: (*const ot_handle)?, x: i32, y: i32): i32;
    fn ot_scene_frame_acquire_buffer_lease(context: usize, session: (*const ot_handle)?, frame_request: (*const ot_scene_frame_request)?, which: u32, out_snapshot: (*ot_buffer_lease_snapshot)?): i32;
    fn ot_scene_frame_commit(context: usize, session: (*const ot_handle)?, frame_request: (*const ot_scene_frame_request)?, force: u32, out_status: (*u32)?): i32;
    fn ot_context_abi_version(): u32;
    fn ot_context_create(options: (*const ot_context_options)?, out_context: *usize): i32;
    fn ot_context_destroy(context: usize): i32;
    fn ot_context_get_last_error(context: usize, out_error: (*ot_context_error)?): i32;
    fn ot_context_drain_diagnostics(context: usize, records: ([*]ot_diagnostic)?, capacity: u32, out_drain: (*ot_diagnostic_drain)?): i32;
    fn ot_context_get_link_url(context: usize, link_id: u32, bytes: ([*]u8)?, capacity: u32, out_count: (*u32)?): i32;
    fn ot_buffer_create(context: usize, options: (*const ot_buffer_options)?, out_buffer: (*ot_handle)?): i32;
    fn ot_buffer_destroy(context: usize, buffer: (*const ot_handle)?): i32;
    fn ot_buffer_resize(context: usize, buffer: (*const ot_handle)?, width: u32, height: u32): i32;
    fn ot_buffer_draw(context: usize, target: (*const ot_handle)?, frame: (*const ot_scene_frame_request)?, options: (*const ot_buffer_draw_header)?, source: (*const ot_handle)?, text: ([*]const u8)?, text_len: u32, bottom_title: ([*]const u8)?, bottom_title_len: u32): i32;
    fn ot_buffer_stack(context: usize, target: (*const ot_handle)?, frame: (*const ot_scene_frame_request)?, operation: u32, x: i32, y: i32, width: u32, height: u32, opacity: ([*]const f32)?, out_opacity: (*f32)?): i32;
    fn ot_buffer_draw_grid(context: usize, target: (*const ot_handle)?, frame: (*const ot_scene_frame_request)?, options: (*const ot_buffer_grid_options)?, columns: ([*]const i32)?, column_count: u32, rows: ([*]const i32)?, row_count: u32): i32;
    fn ot_buffer_draw_packed(context: usize, handle: (*const ot_handle)?, scene_frame_request: (*const ot_scene_frame_request)?, data: ([*]const u8)?, byte_count: u32, x: i32, y: i32, width: u32, height: u32): i32;
    fn ot_buffer_draw_supersample(context: usize, handle: (*const ot_handle)?, scene_frame_request: (*const ot_scene_frame_request)?, data: ([*]const u8)?, byte_count: u32, x: i32, y: i32, format: u32, stride: u32): i32;
    fn ot_buffer_draw_grayscale(context: usize, handle: (*const ot_handle)?, scene_frame_request: (*const ot_scene_frame_request)?, data: ([*]const f32)?, sample_count: u32, x: i32, y: i32, width: u32, height: u32, foreground: ([*]const u16)?, background: ([*]const u16)?, supersampled: u32): i32;
    fn ot_buffer_color_matrix(context: usize, handle: (*const ot_handle)?, scene_frame_request: (*const ot_scene_frame_request)?, matrix: ([*]const f32)?, matrix_count: u32, mask: ([*]const f32)?, mask_count: u32, strength: ([*]const f32)?, channel: u32): i32;
    fn ot_buffer_acquire_lease(context: usize, buffer: (*const ot_handle)?, out_snapshot: (*ot_buffer_lease_snapshot)?): i32;
    fn ot_session_create(context: usize, options: (*const ot_session_options)?, out_session: (*ot_handle)?): i32;
    fn ot_session_attach_renderer(context: usize, session: (*const ot_handle)?, options: (*const ot_session_renderer_options)?): i32;
    fn ot_session_attach_renderer_with_env(context: usize, session: (*const ot_handle)?, options: (*const ot_session_renderer_env_options)?, environment: ([*]const u8)?): i32;
    fn ot_session_render(context: usize, session: (*const ot_handle)?, force: u32, out_result: (*u32)?): i32;
    fn ot_session_resize_renderer(context: usize, session: (*const ot_handle)?, width: u32, height: u32): i32;
    fn ot_session_draw_buffer(context: usize, session: (*const ot_handle)?, source: (*const ot_handle)?, x: i32, y: i32): i32;
    fn ot_scene_frame_draw_buffer(context: usize, session: (*const ot_handle)?, frame_request: (*const ot_scene_frame_request)?, source: (*const ot_handle)?, x: i32, y: i32): i32;
    fn ot_session_set_debug_overlay(context: usize, session: (*const ot_handle)?, enabled: u32, corner: u32): i32;
    fn ot_session_update_stats(context: usize, session: (*const ot_handle)?, overall_ms: f64, fps: u32, callback_ms: f64): i32;
    fn ot_session_update_memory_stats(context: usize, session: (*const ot_handle)?, heap_used: u32, heap_total: u32, array_buffers: u32): i32;
    fn ot_session_dump_hit_grid(context: usize, session: (*const ot_handle)?): i32;
    fn ot_session_get_renderer_state(context: usize, session: (*const ot_handle)?, out_state: (*ot_session_renderer_state)?): i32;
    fn ot_session_acquire_buffer_lease(context: usize, session: (*const ot_handle)?, which: u32, out_snapshot: (*ot_buffer_lease_snapshot)?): i32;
    fn ot_session_get_link_id(context: usize, session: (*const ot_handle)?, x: i32, y: i32, out_link_id: (*u32)?): i32;
    fn ot_buffer_lease_validate(context: usize, lease: (*const ot_handle)?): i32;
    fn ot_buffer_lease_release(context: usize, lease: (*const ot_handle)?): i32;
    fn ot_buffer_lease_get_real_char_size(context: usize, lease: (*const ot_handle)?, add_line_breaks: u32, out_size: (*u32)?): i32;
    fn ot_buffer_lease_write_resolved_chars(context: usize, lease: (*const ot_handle)?, bytes: ([*]u8)?, capacity: u32, add_line_breaks: u32, cell_lengths: ([*]u8)?, cell_capacity: u32, out_written: (*u32)?): i32;
    fn ot_session_setup_terminal(context: usize, session: (*const ot_handle)?, options: (*const ot_session_terminal_options)?): i32;
    fn ot_session_suspend(context: usize, session: (*const ot_handle)?): i32;
    fn ot_session_resume(context: usize, session: (*const ot_handle)?): i32;
    fn ot_session_get_terminal_state(context: usize, session: (*const ot_handle)?, out_phase: (*u32)?): i32;
    fn ot_session_control(context: usize, session: (*const ot_handle)?, options: (*const ot_session_control_options)?, bytes: ([*]const u8)?, byte_count: u32): i32;
    fn ot_session_get_capabilities(context: usize, session: (*const ot_handle)?, out_capabilities: (*ot_session_capabilities)?): i32;
    fn ot_session_clipboard(context: usize, session: (*const ot_handle)?, target: u32, bytes: ([*]const u8)?, byte_count: u32, out_written: (*u32)?): i32;
    fn ot_session_set_palette_state(context: usize, handle: (*const ot_handle)?, palette: ([*]const u16)?, color_count: u32, foreground: ([*]const u16)?, background: ([*]const u16)?, epoch: u32): i32;
    fn ot_session_notification(context: usize, handle: (*const ot_handle)?, message: ([*]const u8)?, message_len: u32, title: ([*]const u8)?, title_len: u32, out_written: (*u32)?): i32;
    fn ot_session_pump(context: usize, session: (*const ot_handle)?, now_ns: u64, work_budget: u32, out_result: (*ot_session_pump_result)?): i32;
    fn ot_session_input_feed(context: usize, session: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32, now_ns: u64, records: ([*]ot_input_event)?, capacity: u32, payload: ([*]u8)?, payload_capacity: u32, out_drain: (*ot_input_drain)?): i32;
    fn ot_session_input_expect(context: usize, session: (*const ot_handle)?, flags: u32): i32;
    fn ot_session_input_reset(context: usize, session: (*const ot_handle)?, flags: u32): i32;
    fn ot_session_get_write_limit(context: usize, session: (*const ot_handle)?, out_bytes: (*u64)?): i32;
    fn ot_session_write(context: usize, session: (*const ot_handle)?, bytes: ([*]const u8)?, byte_count: u32): i32;
    fn ot_session_read_output(context: usize, session: (*const ot_handle)?, bytes: ([*]u8)?, capacity: u32, out_ticket: (*ot_output_ticket)?): i32;
    fn ot_session_drain_output(context: usize, session: (*const ot_handle)?, max_bytes: u32, out_written: (*u32)?, user_data: usize, writer: usize): i32;
    fn ot_session_drain_stdout(context: usize, session: (*const ot_handle)?, max_bytes: u32, out_written: (*u32)?): i32;
    fn ot_session_post_stdout(context: usize, session: (*const ot_handle)?, max_bytes: u32, wait: u32, out_state: (*u32)?, out_written: (*u32)?): i32;
    fn ot_session_complete_output(context: usize, session: (*const ot_handle)?, ticket: (*const ot_output_ticket)?, success: u32): i32;
    fn ot_session_close(context: usize, session: (*const ot_handle)?): i32;
    fn ot_session_drop_output(context: usize, session: (*const ot_handle)?): i32;
    fn ot_session_pump_exit(context: usize, session: (*const ot_handle)?, out_status: (*u32)?): i32;
    fn ot_terminal_flush_input(): i32;
    fn ot_session_cancel(context: usize, session: (*const ot_handle)?): i32;
    fn ot_session_get_state(context: usize, session: (*const ot_handle)?, out_state: (*u32)?): i32;
    fn ot_session_destroy(context: usize, session: (*const ot_handle)?): i32;
}
