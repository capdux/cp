// Origin: /data/dev/capcode/_ref/opentui (56d3791, anomalyco/opentui, MIT) | packages/rust/crates/opentui-sys/src/generated.rs
// @cap/opentui — Private FFI unsafe bridge (isolates all `unsafe` C-ABI invocations inside `_`-prefixed module)
// Strict-RAII compliant private FFI bridge.

import * as sys from "./_sys.cp";
import { OwnedBytes } from "cap:col";

fn optConstU8(s: []const u8): ([*]const u8)? {
    if (s.len == 0) return null;
    return s.ptr;
}

fn optMutU8(s: []u8): ([*]u8)? {
    if (s.len == 0) return null;
    return s.ptr;
}

fn optConstU32(s: []const u32): ([*]const u32)? {
    if (s.len == 0) return null;
    return s.ptr;
}

// ============================================================================
// Runtime Diagnostics (runtime-abi.zig)
// ============================================================================

pub fn setLogCallback(cb: usize) {
    unsafe { sys.setLogCallback(cb); }
}

pub fn getArenaAllocatedBytes(): u64 {
    return unsafe { sys.getArenaAllocatedBytes() };
}

pub fn getBuildOptions(): sys.ot_external_build_options {
    let out: sys.ot_external_build_options = .{};
    unsafe { sys.getBuildOptions(&out); }
    return out;
}

pub fn getAllocatorStats(): sys.ot_external_allocator_stats {
    let out: sys.ot_external_allocator_stats = .{};
    unsafe { sys.getAllocatorStats(&out); }
    return out;
}

// ============================================================================
// Context, Terminal & Unicode
// ============================================================================

pub fn contextAbiVersion(): u32 {
    return unsafe { sys.ot_context_abi_version() };
}

pub fn contextCreate(opts: sys.ot_context_options, out_ctx: *usize): i32 {
    return unsafe { sys.ot_context_create(&opts, out_ctx) };
}

pub fn contextDestroy(ctx: usize): i32 {
    return unsafe { sys.ot_context_destroy(ctx) };
}

pub fn contextGetLastError(ctx: usize, out_err: *sys.ot_context_error): i32 {
    return unsafe { sys.ot_context_get_last_error(ctx, out_err) };
}

pub fn contextDrainDiagnostics(ctx: usize, records: []sys.ot_diagnostic, out_drain: *sys.ot_diagnostic_drain): i32 {
    let ptr: ([*]sys.ot_diagnostic)? = if (records.len == 0) null else records.ptr;
    return unsafe { sys.ot_context_drain_diagnostics(ctx, ptr, records.len as u32, out_drain) };
}

pub fn contextGetLinkUrl(ctx: usize, link_id: u32, buf: []u8, out_count: *u32): i32 {
    return unsafe { sys.ot_context_get_link_url(ctx, link_id, optMutU8(buf), buf.len as u32, out_count) };
}

pub fn contextGroupSet(ctx: usize, names: []const u8, ends: []const u32, out_id: *u32): i32 {
    return unsafe {
        sys.ot_context_group_set(ctx, optConstU8(names), names.len as u32, optConstU32(ends), ends.len as u32, out_id)
    };
}

pub fn contextSetSelectionColors(ctx: usize, bg: ([4]u16)?, fg: ([4]u16)?): i32 {
    let bg_buf: [4]u16 = [0; 4];
    let fg_buf: [4]u16 = [0; 4];
    let bg_ptr: ([*]const u16)? = null;
    let fg_ptr: ([*]const u16)? = null;
    if (b := bg) {
        bg_buf = b;
        bg_ptr = bg_buf[0..].ptr;
    }
    if (f := fg) {
        fg_buf = f;
        fg_ptr = fg_buf[0..].ptr;
    }
    return unsafe { sys.ot_context_set_selection_colors(ctx, bg_ptr, fg_ptr) };
}

pub fn contextSetEditEventCallback(ctx: usize, cb: usize): i32 {
    return unsafe { sys.ot_context_set_edit_event_callback(ctx, cb) };
}

pub fn terminalFlushInput(): i32 {
    return unsafe { sys.ot_terminal_flush_input() };
}

pub fn unicodeCreate(ctx: usize, bytes: []const u8, width_method: u32, out_handle: *sys.ot_handle): i32 {
    return unsafe { sys.ot_unicode_create(ctx, optConstU8(bytes), bytes.len as u32, width_method, out_handle) };
}

pub fn unicodeDestroy(ctx: usize, handle: sys.ot_handle): i32 {
    return unsafe { sys.ot_unicode_destroy(ctx, &handle) };
}

pub fn unicodeGet(ctx: usize, handle: sys.ot_handle, chars: []sys.ot_unicode_char, out_count: *u32): i32 {
    let ptr: ([*]sys.ot_unicode_char)? = if (chars.len == 0) null else chars.ptr;
    return unsafe { sys.ot_unicode_get(ctx, &handle, ptr, chars.len as u32, out_count) };
}

// ============================================================================
// Offscreen Buffer & Leases
// ============================================================================

pub fn bufferCreate(ctx: usize, opts: sys.ot_buffer_options, out_handle: *sys.ot_handle): i32 {
    return unsafe { sys.ot_buffer_create(ctx, &opts, out_handle) };
}

pub fn bufferDestroy(ctx: usize, handle: sys.ot_handle): i32 {
    return unsafe { sys.ot_buffer_destroy(ctx, &handle) };
}

pub fn bufferResize(ctx: usize, handle: sys.ot_handle, width: u32, height: u32): i32 {
    return unsafe { sys.ot_buffer_resize(ctx, &handle, width, height) };
}

pub fn bufferDrawClear(ctx: usize, target: sys.ot_handle, rec: sys.ot_buffer_draw_clear): i32 {
    return unsafe { sys.ot_buffer_draw(ctx, &target, null, &rec.header, null, null, 0, null, 0) };
}

pub fn bufferDrawFill(ctx: usize, target: sys.ot_handle, rec: sys.ot_buffer_draw_fill): i32 {
    return unsafe { sys.ot_buffer_draw(ctx, &target, null, &rec.header, null, null, 0, null, 0) };
}

pub fn bufferDrawText(ctx: usize, target: sys.ot_handle, rec: sys.ot_buffer_draw_text_record, text: []const u8): i32 {
    return unsafe {
        sys.ot_buffer_draw(ctx, &target, null, &rec.header, null, optConstU8(text), text.len as u32, null, 0)
    };
}

pub fn bufferDrawCell(ctx: usize, target: sys.ot_handle, rec: sys.ot_buffer_draw_cell): i32 {
    return unsafe { sys.ot_buffer_draw(ctx, &target, null, &rec.header, null, null, 0, null, 0) };
}

pub fn bufferDrawUnicode(
    ctx: usize,
    target: sys.ot_handle,
    unicode: sys.ot_handle,
    index: u32,
    x: i32,
    y: i32,
    fg: [4]u16,
    bg: [4]u16,
    attributes: u32
): i32 {
    return unsafe { sys.ot_buffer_draw_unicode(ctx, &target, null, &unicode, index, x, y, fg[0..].ptr, bg[0..].ptr, attributes) };
}

pub fn bufferDrawTextView(ctx: usize, target: sys.ot_handle, view: sys.ot_handle, x: i32, y: i32): i32 {
    return unsafe { sys.ot_buffer_draw_text_view(ctx, &target, null, &view, x, y) };
}

pub fn bufferDrawEditorView(ctx: usize, target: sys.ot_handle, view: sys.ot_handle, x: i32, y: i32): i32 {
    return unsafe { sys.ot_buffer_draw_editor_view(ctx, &target, null, &view, x, y) };
}

pub fn bufferDrawSceneBody(ctx: usize, target: sys.ot_handle, node: sys.ot_handle, x: i32, y: i32): i32 {
    return unsafe { sys.ot_buffer_draw_scene_body(ctx, &target, null, &node, x, y) };
}

pub fn bufferStack(
    ctx: usize,
    target: sys.ot_handle,
    op: u32,
    x: i32,
    y: i32,
    width: u32,
    height: u32,
    opacity: f32?,
    out_opacity: *f32
): i32 {
    let op_buf: [1]f32 = [1.0; 1];
    let op_ptr: ([*]const f32)? = null;
    if (v := opacity) {
        op_buf[0] = v;
        op_ptr = op_buf[0..].ptr;
    }
    return unsafe { sys.ot_buffer_stack(ctx, &target, null, op, x, y, width, height, op_ptr, out_opacity) };
}

pub fn bufferAcquireLease(ctx: usize, buffer: sys.ot_handle, out_snap: *sys.ot_buffer_lease_snapshot): i32 {
    return unsafe { sys.ot_buffer_acquire_lease(ctx, &buffer, out_snap) };
}

pub fn bufferLeaseValidate(ctx: usize, lease: sys.ot_handle): i32 {
    return unsafe { sys.ot_buffer_lease_validate(ctx, &lease) };
}

pub fn bufferLeaseRelease(ctx: usize, lease: sys.ot_handle): i32 {
    return unsafe { sys.ot_buffer_lease_release(ctx, &lease) };
}

pub fn bufferLeaseGetRealCharSize(ctx: usize, lease: sys.ot_handle, add_line_breaks: u32, out_size: *u32): i32 {
    return unsafe { sys.ot_buffer_lease_get_real_char_size(ctx, &lease, add_line_breaks, out_size) };
}

pub fn bufferLeaseWriteResolvedChars(
    ctx: usize,
    lease: sys.ot_handle,
    buf: []u8,
    add_line_breaks: u32,
    out_written: *u32
): i32 {
    return unsafe {
        sys.ot_buffer_lease_write_resolved_chars(ctx, &lease, optMutU8(buf), buf.len as u32, add_line_breaks, null, 0, out_written)
    };
}

// ============================================================================
// Session
// ============================================================================

pub fn sessionCreate(ctx: usize, opts: sys.ot_session_options, out_session: *sys.ot_handle): i32 {
    return unsafe { sys.ot_session_create(ctx, &opts, out_session) };
}

pub fn sessionDestroy(ctx: usize, session: sys.ot_handle): i32 {
    return unsafe { sys.ot_session_destroy(ctx, &session) };
}

pub fn sessionCancel(ctx: usize, session: sys.ot_handle): i32 {
    return unsafe { sys.ot_session_cancel(ctx, &session) };
}

pub fn sessionClose(ctx: usize, session: sys.ot_handle): i32 {
    return unsafe { sys.ot_session_close(ctx, &session) };
}

pub fn sessionGetState(ctx: usize, session: sys.ot_handle, out_state: *u32): i32 {
    return unsafe { sys.ot_session_get_state(ctx, &session, out_state) };
}

pub fn sessionAttachRenderer(ctx: usize, session: sys.ot_handle, opts: sys.ot_session_renderer_options): i32 {
    return unsafe { sys.ot_session_attach_renderer(ctx, &session, &opts) };
}

pub fn sessionResizeRenderer(ctx: usize, session: sys.ot_handle, width: u32, height: u32): i32 {
    return unsafe { sys.ot_session_resize_renderer(ctx, &session, width, height) };
}

pub fn sessionRender(ctx: usize, session: sys.ot_handle, force: u32, out_result: *u32): i32 {
    return unsafe { sys.ot_session_render(ctx, &session, force, out_result) };
}

pub fn sessionSetScreen(ctx: usize, session: sys.ot_handle, alternate: u32, width: u32, height: u32, trailing: []const u8): i32 {
    return unsafe {
        sys.ot_session_set_screen(ctx, &session, alternate, width, height, optConstU8(trailing), trailing.len as u32)
    };
}

pub fn sessionSetupTerminal(ctx: usize, session: sys.ot_handle, opts: sys.ot_session_terminal_options): i32 {
    return unsafe { sys.ot_session_setup_terminal(ctx, &session, &opts) };
}

pub fn sessionSuspend(ctx: usize, session: sys.ot_handle): i32 {
    return unsafe { sys.ot_session_suspend(ctx, &session) };
}

pub fn sessionResume(ctx: usize, session: sys.ot_handle): i32 {
    return unsafe { sys.ot_session_resume(ctx, &session) };
}

pub fn sessionGetTerminalState(ctx: usize, session: sys.ot_handle, out_phase: *u32): i32 {
    return unsafe { sys.ot_session_get_terminal_state(ctx, &session, out_phase) };
}

pub fn sessionGetRendererState(ctx: usize, session: sys.ot_handle, out_state: *sys.ot_session_renderer_state): i32 {
    return unsafe { sys.ot_session_get_renderer_state(ctx, &session, out_state) };
}

pub fn sessionGetCapabilities(ctx: usize, session: sys.ot_handle, out_caps: *sys.ot_session_capabilities): i32 {
    return unsafe { sys.ot_session_get_capabilities(ctx, &session, out_caps) };
}

pub fn sessionGetWriteLimit(ctx: usize, session: sys.ot_handle, out_bytes: *u64): i32 {
    return unsafe { sys.ot_session_get_write_limit(ctx, &session, out_bytes) };
}

pub fn sessionWrite(ctx: usize, session: sys.ot_handle, bytes: []const u8): i32 {
    return unsafe { sys.ot_session_write(ctx, &session, optConstU8(bytes), bytes.len as u32) };
}

pub fn sessionReadOutput(ctx: usize, session: sys.ot_handle, buf: []u8, out_ticket: *sys.ot_output_ticket): i32 {
    return unsafe { sys.ot_session_read_output(ctx, &session, optMutU8(buf), buf.len as u32, out_ticket) };
}

pub fn sessionCompleteOutput(ctx: usize, session: sys.ot_handle, ticket: sys.ot_output_ticket, success: u32): i32 {
    return unsafe { sys.ot_session_complete_output(ctx, &session, &ticket, success) };
}

pub fn sessionDrainStdout(ctx: usize, session: sys.ot_handle, max_bytes: u32, out_written: *u32): i32 {
    return unsafe { sys.ot_session_drain_stdout(ctx, &session, max_bytes, out_written) };
}

pub fn sessionPump(ctx: usize, session: sys.ot_handle, now_ns: u64, budget: u32, out_res: *sys.ot_session_pump_result): i32 {
    return unsafe { sys.ot_session_pump(ctx, &session, now_ns, budget, out_res) };
}

pub fn sessionInputExpect(ctx: usize, session: sys.ot_handle, flags: u32): i32 {
    return unsafe { sys.ot_session_input_expect(ctx, &session, flags) };
}

pub fn sessionInputReset(ctx: usize, session: sys.ot_handle, flags: u32): i32 {
    return unsafe { sys.ot_session_input_reset(ctx, &session, flags) };
}

pub fn sessionInputFeed(
    ctx: usize,
    session: sys.ot_handle,
    bytes: []const u8,
    now_ns: u64,
    records: []sys.ot_input_event,
    payload: []u8,
    out_drain: *sys.ot_input_drain
): i32 {
    let rec_ptr: ([*]sys.ot_input_event)? = if (records.len == 0) null else records.ptr;
    return unsafe {
        sys.ot_session_input_feed(
            ctx,
            &session,
            optConstU8(bytes),
            bytes.len as u32,
            now_ns,
            rec_ptr,
            records.len as u32,
            optMutU8(payload),
            payload.len as u32,
            out_drain
        )
    };
}

pub fn sessionDrawBuffer(ctx: usize, session: sys.ot_handle, source: sys.ot_handle, x: i32, y: i32): i32 {
    return unsafe { sys.ot_session_draw_buffer(ctx, &session, &source, x, y) };
}

pub fn sessionGetLinkId(ctx: usize, session: sys.ot_handle, x: i32, y: i32, out_link_id: *u32): i32 {
    return unsafe { sys.ot_session_get_link_id(ctx, &session, x, y, out_link_id) };
}

pub fn sessionAcquireBufferLease(ctx: usize, session: sys.ot_handle, which: u32, out_snap: *sys.ot_buffer_lease_snapshot): i32 {
    return unsafe { sys.ot_session_acquire_buffer_lease(ctx, &session, which, out_snap) };
}

pub fn sessionSplitControl(ctx: usize, session: sys.ot_handle, ctrl: sys.ot_split_control, out_offset: *u32): i32 {
    return unsafe { sys.ot_session_split_control(ctx, &session, &ctrl, out_offset) };
}

pub fn sessionRenderSplit(
    ctx: usize,
    session: sys.ot_handle,
    frame: sys.ot_scene_frame_request?,
    snapshots: []const sys.ot_split_snapshot,
    pinned_offset: u32,
    force: u32,
    out_status: *u32
): i32 {
    let f_val: sys.ot_scene_frame_request = .{};
    let f_ptr: (*const sys.ot_scene_frame_request)? = null;
    if (fv := frame) {
        f_val = fv;
        f_ptr = &f_val;
    }
    let snap_ptr: ([*]const sys.ot_split_snapshot)? = if (snapshots.len == 0) null else snapshots.ptr;
    return unsafe {
        sys.ot_session_render_split(ctx, &session, f_ptr, snap_ptr, snapshots.len as u32, pinned_offset, force, out_status)
    };
}

pub fn sessionSyncDetached(ctx: usize, session: sys.ot_handle, parent: sys.ot_handle): i32 {
    return unsafe { sys.ot_session_sync_detached(ctx, &session, &parent) };
}

pub fn sessionControl(ctx: usize, session: sys.ot_handle, opts: sys.ot_session_control_options, bytes: []const u8): i32 {
    return unsafe { sys.ot_session_control(ctx, &session, &opts, optConstU8(bytes), bytes.len as u32) };
}

pub fn sessionClipboard(ctx: usize, session: sys.ot_handle, target: u32, bytes: []const u8, out_written: *u32): i32 {
    return unsafe { sys.ot_session_clipboard(ctx, &session, target, optConstU8(bytes), bytes.len as u32, out_written) };
}

pub fn sessionNotification(ctx: usize, session: sys.ot_handle, msg: []const u8, title: []const u8, out_written: *u32): i32 {
    return unsafe {
        sys.ot_session_notification(ctx, &session, optConstU8(msg), msg.len as u32, optConstU8(title), title.len as u32, out_written)
    };
}

// ============================================================================
// Scene Graph
// ============================================================================

pub fn sceneCreateNode(ctx: usize, session: sys.ot_handle, kind: u32, num: u32, out_node: *sys.ot_handle): i32 {
    return unsafe { sys.ot_scene_create_node(ctx, &session, kind, num, out_node) };
}

pub fn sceneDestroyNode(ctx: usize, node: sys.ot_handle): i32 {
    return unsafe { sys.ot_scene_destroy_node(ctx, &node) };
}

pub fn sceneMoveNode(ctx: usize, node: sys.ot_handle, parent: sys.ot_handle?, index: u32): i32 {
    let p_val: sys.ot_handle = .{};
    let p_ptr: (*const sys.ot_handle)? = null;
    if (pv := parent) {
        p_val = pv;
        p_ptr = &p_val;
    }
    return unsafe { sys.ot_scene_move_node(ctx, &node, p_ptr, index) };
}

pub fn sceneClearChildren(ctx: usize, node: sys.ot_handle): i32 {
    return unsafe { sys.ot_scene_clear_children(ctx, &node) };
}

pub fn sceneMarkDirty(ctx: usize, node: sys.ot_handle): i32 {
    return unsafe { sys.ot_scene_mark_dirty(ctx, &node) };
}

pub fn sceneSetStyle(ctx: usize, node: sys.ot_handle, group: u32, kind: u32, edge: u32, unit: u32, value: f32, flags: u32): i32 {
    return unsafe { sys.ot_scene_set_style(ctx, &node, group, kind, edge, unit, value, flags) };
}

pub fn sceneGetStyle(ctx: usize, node: sys.ot_handle, group: u32, kind: u32, edge: u32, out_val: *sys.ot_scene_style_value): i32 {
    return unsafe { sys.ot_scene_get_style(ctx, &node, group, kind, edge, out_val) };
}

pub fn sceneSetPaint(ctx: usize, node: sys.ot_handle, opts: sys.ot_scene_paint_options): i32 {
    return unsafe { sys.ot_scene_set_paint(ctx, &node, &opts) };
}

pub fn sceneFlush(ctx: usize, updates: []const u8, out_applied: *u32): i32 {
    return unsafe { sys.ot_scene_flush(ctx, optConstU8(updates), updates.len as u32, out_applied) };
}

pub fn sceneSetBoxDetails(ctx: usize, node: sys.ot_handle, details: sys.ot_scene_box_details, title: []const u8, bottom: []const u8): i32 {
    return unsafe {
        sys.ot_scene_set_box_details(ctx, &node, &details, optConstU8(title), title.len as u32, optConstU8(bottom), bottom.len as u32)
    };
}

pub fn sceneSetViewport(ctx: usize, node: sys.ot_handle, viewport: sys.ot_handle?): i32 {
    let vp_val: sys.ot_handle = .{};
    let vp_ptr: (*const sys.ot_handle)? = null;
    if (v := viewport) {
        vp_val = v;
        vp_ptr = &vp_val;
    }
    return unsafe { sys.ot_scene_set_viewport(ctx, &node, vp_ptr) };
}

pub fn sceneSetScroll(ctx: usize, node: sys.ot_handle, opts: sys.ot_scene_scroll_options): i32 {
    return unsafe { sys.ot_scene_set_scroll(ctx, &node, &opts) };
}

pub fn sceneScrollTo(ctx: usize, node: sys.ot_handle, x: f64, y: f64, flags: u32, out_state: *sys.ot_scene_scroll_state): i32 {
    return unsafe { sys.ot_scene_scroll_to(ctx, &node, x, y, flags, out_state) };
}

pub fn sceneGetScroll(ctx: usize, node: sys.ot_handle, out_state: *sys.ot_scene_scroll_state): i32 {
    return unsafe { sys.ot_scene_get_scroll(ctx, &node, out_state) };
}

pub fn sceneSetFocus(ctx: usize, node: sys.ot_handle, focused: u32): i32 {
    return unsafe { sys.ot_scene_set_focus(ctx, &node, focused) };
}

pub fn sceneSetText(ctx: usize, node: sys.ot_handle, text: []const u8): i32 {
    return unsafe { sys.ot_scene_set_text(ctx, &node, optConstU8(text), text.len as u32) };
}

pub fn sceneGetText(ctx: usize, node: sys.ot_handle, buf: []u8, out_count: *u32): i32 {
    return unsafe { sys.ot_scene_get_text(ctx, &node, optMutU8(buf), buf.len as u32, out_count) };
}

pub fn sceneGetTextInfo(ctx: usize, node: sys.ot_handle, out_info: *sys.ot_scene_text_info): i32 {
    return unsafe { sys.ot_scene_get_text_info(ctx, &node, out_info) };
}

pub fn sceneSetTextOptions(ctx: usize, node: sys.ot_handle, opts: sys.ot_scene_text_options): i32 {
    return unsafe { sys.ot_scene_set_text_options(ctx, &node, &opts) };
}

pub fn sceneSetEditorView(ctx: usize, node: sys.ot_handle, view: sys.ot_handle?): i32 {
    let v_val: sys.ot_handle = .{};
    let v_ptr: (*const sys.ot_handle)? = null;
    if (vh := view) {
        v_val = vh;
        v_ptr = &v_val;
    }
    return unsafe { sys.ot_scene_set_editor_view(ctx, &node, v_ptr) };
}

pub fn sceneSetTextView(ctx: usize, node: sys.ot_handle, view: sys.ot_handle?): i32 {
    let v_val: sys.ot_handle = .{};
    let v_ptr: (*const sys.ot_handle)? = null;
    if (vh := view) {
        v_val = vh;
        v_ptr = &v_val;
    }
    return unsafe { sys.ot_scene_set_text_view(ctx, &node, v_ptr) };
}

pub fn sceneSetHooks(ctx: usize, node: sys.ot_handle, hooks: sys.ot_scene_hooks): i32 {
    return unsafe { sys.ot_scene_set_hooks(ctx, &node, &hooks) };
}

pub fn sceneGetLayout(ctx: usize, node: sys.ot_handle, obs: u32, out_layout: *sys.ot_scene_layout): i32 {
    return unsafe { sys.ot_scene_get_layout(ctx, &node, obs, out_layout) };
}

pub fn scenePainted(ctx: usize, node: sys.ot_handle, out_painted: *u32): i32 {
    return unsafe { sys.ot_scene_painted(ctx, &node, out_painted) };
}

pub fn scenePaint(
    ctx: usize,
    session: sys.ot_handle,
    bg: [4]u16,
    use_mouse: u32,
    excluded_hit_num: u32,
    out_frame: *sys.ot_scene_frame_request
): i32 {
    return unsafe { sys.ot_scene_paint(ctx, &session, bg[0..].ptr, use_mouse, excluded_hit_num, out_frame) };
}

pub fn sceneFrameStepWithGeometry(
    ctx: usize,
    session: sys.ot_handle,
    prev: sys.ot_scene_frame_request?,
    opts: sys.ot_scene_frame_options,
    recording: []const u8,
    out_req: *sys.ot_scene_frame_request,
    out_geom: *sys.ot_scene_frame_geometry
): i32 {
    let p_val: sys.ot_scene_frame_request = .{};
    let p_ptr: (*const sys.ot_scene_frame_request)? = null;
    if (pv := prev) {
        p_val = pv;
        p_ptr = &p_val;
    }
    return unsafe {
        sys.ot_scene_frame_step_with_geometry(ctx, &session, p_ptr, &opts, optConstU8(recording), recording.len as u32, out_req, out_geom)
    };
}

pub fn sceneFrameCommit(ctx: usize, session: sys.ot_handle, frame: sys.ot_scene_frame_request, force: u32, out_status: *u32): i32 {
    return unsafe { sys.ot_scene_frame_commit(ctx, &session, &frame, force, out_status) };
}

pub fn sceneFrameCancel(ctx: usize, session: sys.ot_handle, frame_id: u64): i32 {
    return unsafe { sys.ot_scene_frame_cancel(ctx, &session, frame_id) };
}

pub fn sceneMeasureLayout(ctx: usize, session: sys.ot_handle, root: sys.ot_handle): i32 {
    return unsafe { sys.ot_scene_measure_layout(ctx, &session, &root) };
}

pub fn sceneHitTest(ctx: usize, session: sys.ot_handle, x: i32, y: i32, out_num: *u32): i32 {
    return unsafe { sys.ot_scene_hit_test(ctx, &session, x, y, out_num) };
}

pub fn sceneGetStats(ctx: usize, session: sys.ot_handle, out_stats: *sys.ot_scene_stats): i32 {
    return unsafe { sys.ot_scene_get_stats(ctx, &session, out_stats) };
}

pub fn sceneGetCursorState(ctx: usize, session: sys.ot_handle, out_state: *sys.ot_scene_cursor_state): i32 {
    return unsafe { sys.ot_scene_get_cursor_state(ctx, &session, out_state) };
}

// ============================================================================
// Syntax Style, Text Buffer, Text View, Edit Buffer, Editor View
// ============================================================================

pub fn syntaxStyleCreate(ctx: usize, out_style: *sys.ot_handle): i32 {
    return unsafe { sys.ot_syntax_style_create(ctx, out_style) };
}

pub fn syntaxStyleDestroy(ctx: usize, style: sys.ot_handle): i32 {
    return unsafe { sys.ot_syntax_style_destroy(ctx, &style) };
}

pub fn syntaxStyleRegister(ctx: usize, style: sys.ot_handle, name: []const u8, ed_style: sys.ot_editor_style, out_id: *u32): i32 {
    return unsafe { sys.ot_syntax_style_register(ctx, &style, optConstU8(name), name.len as u32, &ed_style, out_id) };
}

pub fn syntaxStyleResolve(ctx: usize, style: sys.ot_handle, name: []const u8, out_id: *u32): i32 {
    return unsafe { sys.ot_syntax_style_resolve(ctx, &style, optConstU8(name), name.len as u32, out_id) };
}

pub fn syntaxStyleGetCount(ctx: usize, style: sys.ot_handle, out_count: *u32): i32 {
    return unsafe { sys.ot_syntax_style_get_count(ctx, &style, out_count) };
}

pub fn textBufferCreate(ctx: usize, opts: sys.ot_edit_buffer_options, out_buf: *sys.ot_handle): i32 {
    return unsafe { sys.ot_text_buffer_create(ctx, &opts, out_buf) };
}

pub fn textBufferDestroy(ctx: usize, buf: sys.ot_handle): i32 {
    return unsafe { sys.ot_text_buffer_destroy(ctx, &buf) };
}

pub fn textBufferSetText(ctx: usize, buf: sys.ot_handle, text: []const u8): i32 {
    return unsafe { sys.ot_text_buffer_set_text(ctx, &buf, optConstU8(text), text.len as u32) };
}

pub fn textBufferAppend(ctx: usize, buf: sys.ot_handle, text: []const u8): i32 {
    return unsafe { sys.ot_text_buffer_append(ctx, &buf, optConstU8(text), text.len as u32) };
}

pub fn textBufferClear(ctx: usize, buf: sys.ot_handle, reset: u32): i32 {
    return unsafe { sys.ot_text_buffer_clear(ctx, &buf, reset) };
}

pub fn textBufferSetSyntaxStyle(ctx: usize, buf: sys.ot_handle, style: sys.ot_handle?): i32 {
    let s_val: sys.ot_handle = .{};
    let s_ptr: (*const sys.ot_handle)? = null;
    if (sv := style) {
        s_val = sv;
        s_ptr = &s_val;
    }
    return unsafe { sys.ot_text_buffer_set_syntax_style(ctx, &buf, s_ptr) };
}

pub fn textBufferGetInfo(ctx: usize, buf: sys.ot_handle, out_info: *sys.ot_text_buffer_info): i32 {
    return unsafe { sys.ot_text_buffer_get_info(ctx, &buf, out_info) };
}

pub fn textBufferGetText(ctx: usize, buf: sys.ot_handle, out_buf: []u8, out_count: *u32): i32 {
    return unsafe { sys.ot_text_buffer_get_text(ctx, &buf, optMutU8(out_buf), out_buf.len as u32, out_count) };
}

pub fn textBufferGetRange(ctx: usize, buf: sys.ot_handle, start: u32, end: u32, out_buf: []u8, out_count: *u32): i32 {
    return unsafe { sys.ot_text_buffer_get_range(ctx, &buf, start, end, optMutU8(out_buf), out_buf.len as u32, out_count) };
}

pub fn textBufferSetTabWidth(ctx: usize, buf: sys.ot_handle, width: u32): i32 {
    return unsafe { sys.ot_text_buffer_set_tab_width(ctx, &buf, width) };
}

pub fn textBufferHighlight(ctx: usize, buf: sys.ot_handle, op: u32, arg: u32, hl: sys.ot_edit_highlight?): i32 {
    let h_val: sys.ot_edit_highlight = .{};
    let h_ptr: (*const sys.ot_edit_highlight)? = null;
    if (hv := hl) {
        h_val = hv;
        h_ptr = &h_val;
    }
    return unsafe { sys.ot_text_buffer_highlight(ctx, &buf, op, arg, h_ptr) };
}

pub fn textViewCreate(ctx: usize, buf: sys.ot_handle, out_view: *sys.ot_handle): i32 {
    return unsafe { sys.ot_text_buffer_view_create(ctx, &buf, out_view) };
}

pub fn textViewDestroy(ctx: usize, view: sys.ot_handle): i32 {
    return unsafe { sys.ot_text_buffer_view_destroy(ctx, &view) };
}

pub fn textViewSetViewport(ctx: usize, view: sys.ot_handle, vp: sys.ot_editor_viewport, size_only: u32): i32 {
    return unsafe { sys.ot_text_buffer_view_set_viewport(ctx, &view, &vp, size_only) };
}

pub fn textViewCommand(ctx: usize, view: sys.ot_handle, cmd: u32, arg: u32): i32 {
    return unsafe { sys.ot_text_buffer_view_command(ctx, &view, cmd, arg) };
}

pub fn textViewGetInfo(ctx: usize, view: sys.ot_handle, out_info: *sys.ot_editor_view_info): i32 {
    return unsafe { sys.ot_text_buffer_view_get_info(ctx, &view, out_info) };
}

pub fn textViewMeasure(ctx: usize, view: sys.ot_handle, width: u32, height: u32, out_info: *sys.ot_editor_measure): i32 {
    return unsafe { sys.ot_text_buffer_view_measure(ctx, &view, width, height, out_info) };
}

pub fn textViewGetSelectedText(ctx: usize, view: sys.ot_handle, buf: []u8, out_count: *u32): i32 {
    return unsafe { sys.ot_text_buffer_view_get_selected_text(ctx, &view, optMutU8(buf), buf.len as u32, out_count) };
}

pub fn editBufferCreate(ctx: usize, opts: sys.ot_edit_buffer_options, out_buf: *sys.ot_handle): i32 {
    return unsafe { sys.ot_edit_buffer_create(ctx, &opts, out_buf) };
}

pub fn editBufferDestroy(ctx: usize, buf: sys.ot_handle): i32 {
    return unsafe { sys.ot_edit_buffer_destroy(ctx, &buf) };
}

pub fn editBufferSetSyntaxStyle(ctx: usize, buf: sys.ot_handle, style: sys.ot_handle?): i32 {
    let s_val: sys.ot_handle = .{};
    let s_ptr: (*const sys.ot_handle)? = null;
    if (sv := style) {
        s_val = sv;
        s_ptr = &s_val;
    }
    return unsafe { sys.ot_edit_buffer_set_syntax_style(ctx, &buf, s_ptr) };
}

pub fn editBufferSetText(ctx: usize, buf: sys.ot_handle, text: []const u8, preserve_history: u32): i32 {
    return unsafe { sys.ot_edit_buffer_set_text(ctx, &buf, optConstU8(text), text.len as u32, preserve_history) };
}

pub fn editBufferInsertText(ctx: usize, buf: sys.ot_handle, text: []const u8): i32 {
    return unsafe { sys.ot_edit_buffer_insert_text(ctx, &buf, optConstU8(text), text.len as u32) };
}

pub fn editBufferDeleteRange(ctx: usize, buf: sys.ot_handle, sr: u32, sc: u32, er: u32, ec: u32): i32 {
    return unsafe { sys.ot_edit_buffer_delete_range(ctx, &buf, sr, sc, er, ec) };
}

pub fn editBufferSetCursor(ctx: usize, buf: sys.ot_handle, row: u32, col: u32): i32 {
    return unsafe { sys.ot_edit_buffer_set_cursor(ctx, &buf, row, col) };
}

pub fn editBufferGetText(ctx: usize, buf: sys.ot_handle, out_buf: []u8, out_count: *u32): i32 {
    return unsafe { sys.ot_edit_buffer_get_text(ctx, &buf, optMutU8(out_buf), out_buf.len as u32, out_count) };
}

pub fn editBufferGetRange(
    ctx: usize,
    buf: sys.ot_handle,
    by_coords: u32,
    sr: u32,
    sc: u32,
    er: u32,
    ec: u32,
    out_buf: []u8,
    out_count: *u32
): i32 {
    return unsafe {
        sys.ot_edit_buffer_get_range(ctx, &buf, by_coords, sr, sc, er, ec, optMutU8(out_buf), out_buf.len as u32, out_count)
    };
}

pub fn editBufferGetInfo(ctx: usize, buf: sys.ot_handle, out_info: *sys.ot_edit_buffer_info): i32 {
    return unsafe { sys.ot_edit_buffer_get_info(ctx, &buf, out_info) };
}

pub fn editBufferSetTabWidth(ctx: usize, buf: sys.ot_handle, width: u32): i32 {
    return unsafe { sys.ot_edit_buffer_set_tab_width(ctx, &buf, width) };
}

pub fn editBufferCommand(ctx: usize, buf: sys.ot_handle, cmd: u32, arg: u32): i32 {
    return unsafe { sys.ot_edit_buffer_command(ctx, &buf, cmd, arg) };
}

pub fn editBufferHistory(ctx: usize, buf: sys.ot_handle, redo: u32, out_buf: []u8, out_count: *u32): i32 {
    return unsafe { sys.ot_edit_buffer_history(ctx, &buf, redo, optMutU8(out_buf), out_buf.len as u32, out_count) };
}

pub fn editBufferGetPosition(ctx: usize, buf: sys.ot_handle, query: u32, a: u32, b: u32, out_pos: *sys.ot_edit_position): i32 {
    return unsafe { sys.ot_edit_buffer_get_position(ctx, &buf, query, a, b, out_pos) };
}

pub fn editBufferMeasureText(ctx: usize, buf: sys.ot_handle, text: []const u8, out_width: *u32): i32 {
    return unsafe { sys.ot_edit_buffer_measure_text(ctx, &buf, optConstU8(text), text.len as u32, out_width) };
}

pub fn editorViewCreate(ctx: usize, edit_buf: sys.ot_handle, width: u32, height: u32, out_view: *sys.ot_handle): i32 {
    return unsafe { sys.ot_editor_view_create(ctx, &edit_buf, width, height, out_view) };
}

pub fn editorViewDestroy(ctx: usize, view: sys.ot_handle): i32 {
    return unsafe { sys.ot_editor_view_destroy(ctx, &view) };
}

pub fn editorViewSetViewport(ctx: usize, view: sys.ot_handle, vp: sys.ot_editor_viewport, size_only: u32, move_cursor: u32): i32 {
    return unsafe { sys.ot_editor_view_set_viewport(ctx, &view, &vp, size_only, move_cursor) };
}

pub fn editorViewGetViewport(ctx: usize, view: sys.ot_handle, out_vp: *sys.ot_editor_viewport): i32 {
    return unsafe { sys.ot_editor_view_get_viewport(ctx, &view, out_vp) };
}

pub fn editorViewSetScrollMargin(ctx: usize, view: sys.ot_handle, margin: f32): i32 {
    return unsafe { sys.ot_editor_view_set_scroll_margin(ctx, &view, margin) };
}

pub fn editorViewCommand(ctx: usize, view: sys.ot_handle, cmd: u32, arg: u32): i32 {
    return unsafe { sys.ot_editor_view_command(ctx, &view, cmd, arg) };
}

pub fn editorViewReplaceSelection(ctx: usize, view: sys.ot_handle, text: []const u8, out_steps: *u32): i32 {
    return unsafe { sys.ot_editor_view_replace_selection(ctx, &view, optConstU8(text), text.len as u32, out_steps) };
}

pub fn editorViewGetInfo(ctx: usize, view: sys.ot_handle, follow_cursor: u32, out_info: *sys.ot_editor_view_info): i32 {
    return unsafe { sys.ot_editor_view_get_info(ctx, &view, follow_cursor, out_info) };
}

pub fn editorViewGetSelection(ctx: usize, view: sys.ot_handle, out_info: *sys.ot_editor_view_info): i32 {
    return unsafe { sys.ot_editor_view_get_selection(ctx, &view, out_info) };
}

pub fn editorViewGetSelectedText(ctx: usize, view: sys.ot_handle, buf: []u8, out_count: *u32): i32 {
    return unsafe { sys.ot_editor_view_get_selected_text(ctx, &view, optMutU8(buf), buf.len as u32, out_count) };
}

pub fn editorViewGetPosition(ctx: usize, view: sys.ot_handle, query: u32, out_pos: *sys.ot_editor_position): i32 {
    return unsafe { sys.ot_editor_view_get_position(ctx, &view, query, out_pos) };
}

pub fn editorViewMeasure(ctx: usize, view: sys.ot_handle, width: u32, height: u32, out_info: *sys.ot_editor_measure): i32 {
    return unsafe { sys.ot_editor_view_measure(ctx, &view, width, height, out_info) };
}

// ============================================================================
// Incremental Markdown
// ============================================================================

pub fn markdownCreate(ctx: usize, opts: sys.ot_markdown_options, out_doc: *sys.ot_handle): i32 {
    return unsafe { sys.ot_markdown_create(ctx, &opts, out_doc) };
}

pub fn markdownDestroy(ctx: usize, doc: sys.ot_handle): i32 {
    return unsafe { sys.ot_markdown_destroy(ctx, &doc) };
}

pub fn markdownSetOptions(ctx: usize, doc: sys.ot_handle, opts: sys.ot_markdown_options, out_res: *sys.ot_markdown_result): i32 {
    return unsafe { sys.ot_markdown_set_options(ctx, &doc, &opts, out_res) };
}

pub fn markdownAppend(ctx: usize, doc: sys.ot_handle, bytes: []const u8, out_res: *sys.ot_markdown_result): i32 {
    return unsafe { sys.ot_markdown_append(ctx, &doc, optConstU8(bytes), bytes.len as u32, out_res) };
}

pub fn markdownSet(ctx: usize, doc: sys.ot_handle, bytes: []const u8, out_res: *sys.ot_markdown_result): i32 {
    return unsafe { sys.ot_markdown_set(ctx, &doc, optConstU8(bytes), bytes.len as u32, out_res) };
}

pub fn markdownFinish(ctx: usize, doc: sys.ot_handle, out_res: *sys.ot_markdown_result): i32 {
    return unsafe { sys.ot_markdown_finish(ctx, &doc, out_res) };
}

pub fn markdownGetSourceCopy(ctx: usize, doc: sys.ot_handle, out_bytes: *OwnedBytes): i32 {
    let ptr: ([*]const u8)? = null;
    let count: u32 = 0;
    const st = unsafe { sys.ot_markdown_get_source(ctx, &doc, &ptr, &count) };
    if (st != sys.OT_OK) return st;
    if (count > 0) {
        if (p := ptr) {
            const slice = unsafe { p[0..count as usize] };
            out_bytes.appendSlice(slice) catch return sys.OT_OUT_OF_MEMORY;
        }
    }
    return sys.OT_OK;
}

pub fn markdownReadChanges(ctx: usize, doc: sys.ot_handle, blocks: []sys.ot_markdown_block, out_count: *u32): i32 {
    let ptr: ([*]sys.ot_markdown_block)? = if (blocks.len == 0) null else blocks.ptr;
    return unsafe { sys.ot_markdown_read_changes(ctx, &doc, ptr, blocks.len as u32, out_count) };
}

pub fn markdownReadSource(ctx: usize, doc: sys.ot_handle, block_index: u32, buf: []u8, out_count: *u32): i32 {
    return unsafe { sys.ot_markdown_read_source(ctx, &doc, block_index, optMutU8(buf), buf.len as u32, out_count) };
}

pub fn markdownReadLeaf(
    ctx: usize,
    doc: sys.ot_handle,
    block_index: u32,
    bytes: []u8,
    out_byte_count: *u32,
    chunks: []sys.ot_styled_text_chunk,
    spans: []u32,
    out_chunk_count: *u32,
    urls: []u8,
    out_url_count: *u32
): i32 {
    let chunk_ptr: ([*]sys.ot_styled_text_chunk)? = if (chunks.len == 0) null else chunks.ptr;
    let span_ptr: ([*]u32)? = if (spans.len == 0) null else spans.ptr;
    return unsafe {
        sys.ot_markdown_read_leaf(
            ctx,
            &doc,
            block_index,
            optMutU8(bytes),
            bytes.len as u32,
            out_byte_count,
            chunk_ptr,
            span_ptr,
            chunks.len as u32,
            out_chunk_count,
            optMutU8(urls),
            urls.len as u32,
            out_url_count
        )
    };
}

pub fn markdownBind(ctx: usize, doc: sys.ot_handle, block_index: u32, text_node: sys.ot_handle): i32 {
    return unsafe { sys.ot_markdown_bind(ctx, &doc, block_index, &text_node) };
}
