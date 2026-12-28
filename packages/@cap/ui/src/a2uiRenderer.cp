// Origin: CP-native @agent/a2ui v1.0 GPU UI renderer bridging packages/@agent/a2ui -> @cap/ui
// Renders Google A2UI v1.0 surfaces, reactive DataModel bindings, and dynamic templates directly
// into `@cap/ui` Kit widgets & 2-layer 6-band GPU `FrameBuffers`, with full UserAction dispatch
// and two-way input write-back. 100% Pure Safe CP Strict-RAII (zero FFI, zero unsafe).

import std from "std";
import { ManagedVec, OwnedStr, RaiiColError } from "cap:col";
import a2ui from "../../../@agent/a2ui/src/index.cp";
import {
    Color, FACE_BOLD, FACE_MEDIUM, FACE_REGULAR, FACE_SEMIBOLD, FrameBuffers, ImageId, Rect,
    TextAlign, ThemeKind, clamp01, isFiniteF32, nonnegF32,
} from "./gpu/abi.cp";
import {
    Align, BoxSpec, Font, Insets, Justify, Size, Sizing, Style,
} from "./style.cp";
import { TextField } from "./field/index.cp";
import { Odometer } from "../../motion/src/index.cp";
import {
    AvatarShape, BadgeTone, ButtonKind, ButtonSize, ButtonStyle, CardTone, CheckState,
    DividerOrientation, FeedbackTone, KitTree, NumberType, SliderSpec, TabVariant,
    accordionBegin, accordionEnd, avatarImage, avatarInitials, badge, button, callout,
    cardTitledBegin, cardTitledEnd, cardTonedBegin, cardTonedEnd, checkbox, dialogBegin,
    dialogEnd, dividerOriented, field, kitTheme, meter, progressBar, rollingNumber,
    slider, spinner, switchControl, tabs, toast,
} from "./kit/index.cp";

pub err A2uiRenderError {
    OutOfMemory,
    SurfaceNotFound,
    ProtocolError,
    StateError,
    ExpressionError,
    RpcError,
    RaiiError,
    ActionNotFound,
    InvalidBinding,
}

// --- Lightweight Strict-RAII JSON Prop Extraction Helpers ---

fn trimWs(s: string): string {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\n' || s[start] == '\r')) : (start += 1) {}
    let end = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\n' || s[end - 1] == '\r')) : (end -= 1) {}
    return s[start..end];
}

fn skipJsonValue(s: string, start: usize): usize {
    let i = start;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) : (i += 1) {}
    if (i >= s.len) return i;
    const ch = s[i];
    if (ch == '"') {
        i += 1;
        while (i < s.len) : (i += 1) {
            if (s[i] == '\\' && i + 1 < s.len) { i += 1; continue; }
            if (s[i] == '"') return i + 1;
        }
        return s.len;
    }
    if (ch == '{' || ch == '[') {
        const open_c = ch;
        const close_c: u8 = if (ch == '{') '}' else ']';
        let depth: usize = 1;
        let in_str = false;
        i += 1;
        while (i < s.len && depth > 0) : (i += 1) {
            const c = s[i];
            if (in_str) {
                if (c == '\\' && i + 1 < s.len) { i += 1; continue; }
                if (c == '"') in_str = false;
            } else {
                if (c == '"') in_str = true;
                else if (c == open_c) depth += 1;
                else if (c == close_c) depth -= 1;
            }
        }
        return i;
    }
    while (i < s.len && s[i] != ',' && s[i] != '}' && s[i] != ']' && s[i] != ' ' && s[i] != '\t' && s[i] != '\n' && s[i] != '\r') : (i += 1) {}
    return i;
}

/// Finds the raw JSON value slice for top-level key `field_name` inside a JSON object string `obj`.
pub fn jsonFindFieldRaw(obj: string, field_name: string): string? {
    const t = trimWs(obj);
    if (t.len < 2 || t[0] != '{') return null;
    let i: usize = 1;
    while (i < t.len) {
        while (i < t.len && (t[i] == ' ' || t[i] == '\t' || t[i] == '\n' || t[i] == '\r' || t[i] == ',')) : (i += 1) {}
        if (i >= t.len || t[i] == '}') return null;
        if (t[i] != '"') return null;
        const k_start = i + 1;
        const k_end_quote = skipJsonValue(t, i);
        if (k_end_quote <= k_start || k_end_quote > t.len) return null;
        const k_raw = t[k_start .. k_end_quote - 1];
        i = k_end_quote;
        while (i < t.len && (t[i] == ' ' || t[i] == '\t' || t[i] == '\n' || t[i] == '\r')) : (i += 1) {}
        if (i >= t.len || t[i] != ':') return null;
        i += 1;
        while (i < t.len && (t[i] == ' ' || t[i] == '\t' || t[i] == '\n' || t[i] == '\r')) : (i += 1) {}
        const v_start = i;
        const v_end = skipJsonValue(t, v_start);
        if (std.mem.eql(u8, k_raw, field_name)) {
            return trimWs(t[v_start..v_end]);
        }
        i = v_end;
    }
    return null;
}

fn unescapeJsonString(alloc: std.mem.Allocator, raw: string): OwnedStr ! A2uiRenderError {
    const t = trimWs(raw);
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    if (t.len < 2 || t[0] != '"' || t[t.len - 1] != '"') {
        out.appendSlice(t) catch return A2uiRenderError.OutOfMemory;
        return out;
    }
    let i: usize = 1;
    while (i + 1 < t.len) : (i += 1) {
        if (t[i] == '\\' && i + 2 < t.len) {
            i += 1;
            const esc = t[i];
            if (esc == 'n') { out.appendByte('\n') catch return A2uiRenderError.OutOfMemory; }
            else if (esc == 'r') { out.appendByte('\r') catch return A2uiRenderError.OutOfMemory; }
            else if (esc == 't') { out.appendByte('\t') catch return A2uiRenderError.OutOfMemory; }
            else if (esc == '"') { out.appendByte('"') catch return A2uiRenderError.OutOfMemory; }
            else if (esc == '\\') { out.appendByte('\\') catch return A2uiRenderError.OutOfMemory; }
            else if (esc == '/') { out.appendByte('/') catch return A2uiRenderError.OutOfMemory; }
            else { out.appendByte(esc) catch return A2uiRenderError.OutOfMemory; }
        } else {
            out.appendByte(t[i]) catch return A2uiRenderError.OutOfMemory;
        }
    }
    return out;
}

fn propString(alloc: std.mem.Allocator, props_json: string, key: string, fallback: string): OwnedStr ! A2uiRenderError {
    if (raw := jsonFindFieldRaw(props_json, key)) {
        if (raw.len >= 2 && raw[0] == '"') {
            return unescapeJsonString(alloc, raw);
        }
        if (raw.len >= 2 && raw[0] == '{') {
            if (lit := jsonFindFieldRaw(raw, "literalString")) {
                return unescapeJsonString(alloc, lit);
            }
        }
        if (!std.mem.eql(u8, raw, "null")) {
            let out = OwnedStr.fromSlice(alloc, raw) catch return A2uiRenderError.OutOfMemory;
            return out;
        }
    }
    return OwnedStr.fromSlice(alloc, fallback) catch return A2uiRenderError.OutOfMemory;
}

fn propBool(props_json: string, key: string, fallback: bool): bool {
    if (raw := jsonFindFieldRaw(props_json, key)) {
        if (std.mem.eql(u8, raw, "true")) return true;
        if (std.mem.eql(u8, raw, "false")) return false;
        if (raw.len >= 2 && raw[0] == '{') {
            if (lit := jsonFindFieldRaw(raw, "literalBoolean")) {
                if (std.mem.eql(u8, lit, "true")) return true;
                if (std.mem.eql(u8, lit, "false")) return false;
            }
        }
    }
    return fallback;
}

fn propF32(props_json: string, key: string, fallback: f32): f32 {
    if (raw := jsonFindFieldRaw(props_json, key)) {
        let num_raw = raw;
        if (raw.len >= 2 && raw[0] == '{') {
            if (lit := jsonFindFieldRaw(raw, "literalNumber")) {
                num_raw = lit;
            }
        }
        const parsed = std.fmt.parseFloat(f64, num_raw) catch return fallback;
        const fv: f32 = @floatCast(parsed);
        return if (isFiniteF32(fv)) fv else fallback;
    }
    return fallback;
}

fn propU64(props_json: string, key: string, fallback: u64): u64 {
    if (raw := jsonFindFieldRaw(props_json, key)) {
        const parsed = std.fmt.parseInt(u64, raw, 10) catch {
            const fv = propF32(props_json, key, -1.0);
            if (fv >= 0.0) return (@round(fv)) as u64;
            return fallback;
        };
        return parsed;
    }
    return fallback;
}

/// Extracts a bound `@path` (v1.0) or `path` (v0.9) pointer from a raw (unresolved) component property.
fn extractDataPathFromRawProps(alloc: std.mem.Allocator, raw_props_json: string, field_key: string): OwnedStr ! A2uiRenderError {
    if (val_raw := jsonFindFieldRaw(raw_props_json, field_key)) {
        if (val_raw.len >= 2 && val_raw[0] == '{') {
            if (p1 := jsonFindFieldRaw(val_raw, "@path")) {
                return unescapeJsonString(alloc, p1);
            }
            if (p0 := jsonFindFieldRaw(val_raw, "path")) {
                return unescapeJsonString(alloc, p0);
            }
        }
    }
    return OwnedStr.init(alloc);
}

fn parseAlignment(s: string): Align {
    if (std.mem.eql(u8, s, "center")) return Align.Center;
    if (std.mem.eql(u8, s, "end")) return Align.End;
    if (std.mem.eql(u8, s, "baseline")) return Align.Baseline;
    return Align.Start;
}

fn parseDistribution(s: string): Justify {
    if (std.mem.eql(u8, s, "center")) return Justify.Center;
    if (std.mem.eql(u8, s, "end")) return Justify.End;
    if (std.mem.eql(u8, s, "spaceBetween")) return Justify.SpaceBetween;
    if (std.mem.eql(u8, s, "spaceAround")) return Justify.SpaceAround;
    if (std.mem.eql(u8, s, "spaceEvenly")) return Justify.SpaceEvenly;
    return Justify.Start;
}

fn parseButtonKind(s: string): ButtonKind {
    if (std.mem.eql(u8, s, "primary")) return ButtonKind.Primary;
    if (std.mem.eql(u8, s, "ghost")) return ButtonKind.Ghost;
    if (std.mem.eql(u8, s, "danger")) return ButtonKind.Danger;
    return ButtonKind.Secondary;
}

fn parseBadgeTone(s: string): BadgeTone {
    if (std.mem.eql(u8, s, "accent")) return BadgeTone.Accent;
    if (std.mem.eql(u8, s, "ok") || std.mem.eql(u8, s, "success")) return BadgeTone.Ok;
    if (std.mem.eql(u8, s, "warn") || std.mem.eql(u8, s, "warning")) return BadgeTone.Warn;
    if (std.mem.eql(u8, s, "danger") || std.mem.eql(u8, s, "error")) return BadgeTone.Danger;
    if (std.mem.eql(u8, s, "link") || std.mem.eql(u8, s, "info")) return BadgeTone.Link;
    return BadgeTone.Neutral;
}

fn parseFeedbackTone(s: string): FeedbackTone {
    if (std.mem.eql(u8, s, "ok") || std.mem.eql(u8, s, "success")) return FeedbackTone.Ok;
    if (std.mem.eql(u8, s, "warn") || std.mem.eql(u8, s, "warning")) return FeedbackTone.Warn;
    if (std.mem.eql(u8, s, "danger") || std.mem.eql(u8, s, "error")) return FeedbackTone.Danger;
    return FeedbackTone.Info;
}

fn parseCardTone(s: string): CardTone {
    if (std.mem.eql(u8, s, "elevated")) return CardTone.Elevated;
    if (std.mem.eql(u8, s, "outlined")) return CardTone.Outlined;
    if (std.mem.eql(u8, s, "subtle")) return CardTone.Subtle;
    return CardTone.Default;
}

// --- Action Binding & Persistent Stateful Widget Tables ---

/// Maps a rendered `KitTree` interactive `msg_id` back to its A2UI component, action, and DataModel path.
pub struct A2uiActionBinding {
    msg_id: u64 = 0,
    surface_id: OwnedStr,
    component_id: OwnedStr,
    action_name: OwnedStr,
    context_json: OwnedStr,
    data_path: OwnedStr,
    widget_kind: OwnedStr,

    static fn init(
        alloc: std.mem.Allocator,
        msg_id: u64,
        surface_id: string,
        component_id: string,
        action_name: string,
        context_json: string,
        data_path: string,
        widget_kind: string,
    ): A2uiActionBinding ! A2uiRenderError {
        let s = OwnedStr.fromSlice(alloc, surface_id) catch return A2uiRenderError.OutOfMemory;
        errdefer s.deinit();
        let c = OwnedStr.fromSlice(alloc, component_id) catch return A2uiRenderError.OutOfMemory;
        errdefer c.deinit();
        let a = OwnedStr.fromSlice(alloc, action_name) catch return A2uiRenderError.OutOfMemory;
        errdefer a.deinit();
        let cj = OwnedStr.fromSlice(alloc, if (context_json.len == 0) "{}" else context_json) catch return A2uiRenderError.OutOfMemory;
        errdefer cj.deinit();
        let dp = OwnedStr.fromSlice(alloc, data_path) catch return A2uiRenderError.OutOfMemory;
        errdefer dp.deinit();
        let wk = OwnedStr.fromSlice(alloc, widget_kind) catch return A2uiRenderError.OutOfMemory;
        errdefer wk.deinit();
        return A2uiActionBinding{
            msg_id: msg_id,
            surface_id: move s,
            component_id: move c,
            action_name: move a,
            context_json: move cj,
            data_path: move dp,
            widget_kind: move wk,
        };
    }

    fn surfaceId(): string { return _.surface_id.asSlice(); }
    fn componentId(): string { return _.component_id.asSlice(); }
    fn actionName(): string { return _.action_name.asSlice(); }
    fn contextJson(): string { return _.context_json.asSlice(); }
    fn dataPath(): string { return _.data_path.asSlice(); }
    fn widgetKind(): string { return _.widget_kind.asSlice(); }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.widget_kind.deinit();
        _.data_path.deinit();
        _.context_json.deinit();
        _.action_name.deinit();
        _.component_id.deinit();
        _.surface_id.deinit();
    }
}

struct A2uiFieldSlot {
    key: OwnedStr,
    tf: TextField,

    static fn init(alloc: std.mem.Allocator, key: string): A2uiFieldSlot ! A2uiRenderError {
        let k = OwnedStr.fromSlice(alloc, key) catch return A2uiRenderError.OutOfMemory;
        errdefer k.deinit();
        return A2uiFieldSlot{ key: move k, tf: TextField.init(alloc) };
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.tf.deinit();
        _.key.deinit();
    }
}

struct A2uiTabSlot {
    key: OwnedStr,
    active_index: u64 = 0,

    static fn init(alloc: std.mem.Allocator, key: string, active_index: u64): A2uiTabSlot ! A2uiRenderError {
        let k = OwnedStr.fromSlice(alloc, key) catch return A2uiRenderError.OutOfMemory;
        return A2uiTabSlot{ key: move k, active_index: active_index };
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.key.deinit(); }
}

struct A2uiOdometerSlot {
    key: OwnedStr,
    odo: Odometer,

    static fn init(alloc: std.mem.Allocator, key: string, value: u64, columns: u64): A2uiOdometerSlot ! A2uiRenderError {
        let k = OwnedStr.fromSlice(alloc, key) catch return A2uiRenderError.OutOfMemory;
        errdefer k.deinit();
        const cols: u64 = if (columns >= 1 && columns <= 20) columns else 6;
        let odo = Odometer.init(alloc, value, cols, 0.35) orelse return A2uiRenderError.InvalidBinding;
        return A2uiOdometerSlot{ key: move k, odo: move odo };
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.odo.deinit();
        _.key.deinit();
    }
}

// ============================================================================
// Native `@agent/a2ui` v1.0 -> `@cap/ui` GPU Renderer
// ============================================================================

/// Bridges `@agent/a2ui` v1.0 surfaces, DataModel, expressions, and ActionDispatcher
/// directly to `@cap/ui` Kit widgets and 2-layer 6-band GPU `FrameBuffers`.
pub struct A2uiRenderer {
    alloc: std.mem.Allocator,
    surfaces: a2ui.SurfaceGroupModel,
    dispatcher: a2ui.ActionDispatcher,
    url_policy: a2ui.UrlSecurityPolicy,
    resolver: a2ui.NodeResolver,
    bindings: ManagedVec<A2uiActionBinding>,
    fields: ManagedVec<A2uiFieldSlot>,
    tab_slots: ManagedVec<A2uiTabSlot>,
    odometers: ManagedVec<A2uiOdometerSlot>,
    theme: ThemeKind = ThemeKind.Dark,
    next_msg_id: u64 = 1000,
    rendered_components: usize = 0,

    static fn init(alloc: std.mem.Allocator, theme: ThemeKind): A2uiRenderer {
        return A2uiRenderer{
            alloc: alloc,
            surfaces: a2ui.SurfaceGroupModel.init(alloc),
            dispatcher: a2ui.ActionDispatcher.init(alloc),
            url_policy: a2ui.UrlSecurityPolicy.permissive(alloc),
            resolver: a2ui.NodeResolver.init(),
            bindings: ManagedVec<A2uiActionBinding>.init(alloc),
            fields: ManagedVec<A2uiFieldSlot>.init(alloc),
            tab_slots: ManagedVec<A2uiTabSlot>.init(alloc),
            odometers: ManagedVec<A2uiOdometerSlot>.init(alloc),
            theme: theme,
            next_msg_id: 1000,
            rendered_components: 0,
        };
    }

    fn setTheme(*_, theme: ThemeKind) { _.theme = theme; }
    fn getTheme(): ThemeKind { return _.theme; }
    fn activeSurfaceCount(): usize { return _.surfaces.activeCount(); }
    fn bindingCount(): usize { return _.bindings.len; }
    fn renderedComponentCount(): usize { return _.rendered_components; }
    fn auditActionCount(): usize { return _.dispatcher.audit.count(); }

    fn clearBindings(*_) {
        let i: usize = 0;
        while (i < _.bindings.len) : (i += 1) {
            if (b := _.bindings.atMut(i)) b.deinit();
        }
        _.bindings.clearRetainingCapacity();
        _.next_msg_id = 1000;
    }

    fn registerBinding(
        *_,
        surface_id: string,
        comp_id: string,
        action_name: string,
        context_json: string,
        data_path: string,
        widget_kind: string,
    ): u64 ! A2uiRenderError {
        const mid = _.next_msg_id;
        _.next_msg_id += 16;
        let b = A2uiActionBinding.init(
            _.alloc,
            mid,
            surface_id,
            comp_id,
            action_name,
            context_json,
            data_path,
            widget_kind,
        )?;
        _.bindings.push(move b) catch return A2uiRenderError.OutOfMemory;
        return mid;
    }

    fn makeSlotKey(surface_id: string, comp_id: string): OwnedStr ! A2uiRenderError {
        let k = OwnedStr.init(_.alloc);
        errdefer k.deinit();
        k.appendSlice(surface_id) catch return A2uiRenderError.OutOfMemory;
        k.appendByte('/') catch return A2uiRenderError.OutOfMemory;
        k.appendSlice(comp_id) catch return A2uiRenderError.OutOfMemory;
        return k;
    }

    fn getOrCreateField(*_, surface_id: string, comp_id: string, value_text: string, masked: bool): usize ! A2uiRenderError {
        let key = _.makeSlotKey(surface_id, comp_id)?;
        defer key.deinit();
        let i: usize = 0;
        while (i < _.fields.len) : (i += 1) {
            if (std.mem.eql(u8, _.fields.buf[i].key.asSlice(), key.asSlice())) {
                if (slot := _.fields.atMut(i)) {
                    slot.tf.setMasked(masked);
                    if (!std.mem.eql(u8, slot.tf.text(), value_text)) {
                        slot.tf.set(value_text) catch return A2uiRenderError.RaiiError;
                    }
                }
                return i;
            }
        }
        let slot = A2uiFieldSlot.init(_.alloc, key.asSlice())?;
        errdefer slot.deinit();
        slot.tf.setMasked(masked);
        slot.tf.set(value_text) catch return A2uiRenderError.RaiiError;
        const idx = _.fields.len;
        _.fields.push(move slot) catch return A2uiRenderError.OutOfMemory;
        return idx;
    }

    fn getActiveTab(*_, surface_id: string, comp_id: string, default_idx: u64): u64 ! A2uiRenderError {
        let key = _.makeSlotKey(surface_id, comp_id)?;
        defer key.deinit();
        let i: usize = 0;
        while (i < _.tab_slots.len) : (i += 1) {
            if (std.mem.eql(u8, _.tab_slots.buf[i].key.asSlice(), key.asSlice())) {
                return _.tab_slots.buf[i].active_index;
            }
        }
        let slot = A2uiTabSlot.init(_.alloc, key.asSlice(), default_idx)?;
        _.tab_slots.push(move slot) catch return A2uiRenderError.OutOfMemory;
        return default_idx;
    }

    pub fn setActiveTab(*_, surface_id: string, comp_id: string, idx: u64): void ! A2uiRenderError {
        let key = _.makeSlotKey(surface_id, comp_id)?;
        defer key.deinit();
        let i: usize = 0;
        while (i < _.tab_slots.len) : (i += 1) {
            if (std.mem.eql(u8, _.tab_slots.buf[i].key.asSlice(), key.asSlice())) {
                if (slot := _.tab_slots.atMut(i)) slot.active_index = idx;
                return;
            }
        }
        let slot = A2uiTabSlot.init(_.alloc, key.asSlice(), idx)?;
        _.tab_slots.push(move slot) catch return A2uiRenderError.OutOfMemory;
    }

    fn getOrUpdateOdometer(*_, surface_id: string, comp_id: string, value: u64, cols: u64): usize ! A2uiRenderError {
        let key = _.makeSlotKey(surface_id, comp_id)?;
        defer key.deinit();
        let i: usize = 0;
        while (i < _.odometers.len) : (i += 1) {
            if (std.mem.eql(u8, _.odometers.buf[i].key.asSlice(), key.asSlice())) {
                if (slot := _.odometers.atMut(i)) {
                    * = slot.odo.set(value, false);
                }
                return i;
            }
        }
        let slot = A2uiOdometerSlot.init(_.alloc, key.asSlice(), value, cols)?;
        const idx = _.odometers.len;
        _.odometers.push(move slot) catch return A2uiRenderError.OutOfMemory;
        return idx;
    }

    pub fn advanceOdometers(*_, dt_s: f32): bool {
        let any_moving = false;
        let i: usize = 0;
        while (i < _.odometers.len) : (i += 1) {
            if (slot := _.odometers.atMut(i)) {
                if (slot.odo.advance(dt_s)) any_moving = true;
            }
        }
        return any_moving;
    }

    // --- Protocol Message Application (`createSurface`, `updateComponents`, `updateDataModel`, `deleteSurface`) ---

    fn upsertComponentNodes(surf: *a2ui.SurfaceModel, nodes: []const a2ui.ComponentNode): void ! A2uiRenderError {
        let i: usize = 0;
        while (i < nodes.len) : (i += 1) {
            const c = &nodes[i];
            const cid = c.id.asSlice();
            const ctype = c.component.asSlice();
            const ccat = c.catalog_id.asSlice();
            const raw_j = c.raw_json.asSlice();
            const acc = jsonFindFieldRaw(raw_j, "accessibility") orelse "";
            * = surf.upsertComponent(cid, ctype, ccat, raw_j, acc) catch return A2uiRenderError.StateError;
        }
    }

    /// Applies one parsed `@agent/a2ui` `AgentToRendererMessage` to the renderer's `SurfaceGroupModel`.
    pub fn applyAgentMessage(*_, msg: *const a2ui.AgentToRendererMessage): void ! A2uiRenderError {
        switch (msg.kind) {
            .CreateSurface => {
                const p = &msg.create_surface;
                const sid = p.surface_id.asSlice();
                const cat = if (p.catalog_id.len > 0) p.catalog_id.asSlice() else a2ui.BASIC_V1_CATALOG_ID;
                if (_.surfaces.hasSurface(sid)) {
                    * = _.surfaces.deleteSurface(sid);
                }
                _.surfaces.createSurface(sid, cat, p.send_data_model) catch return A2uiRenderError.StateError;
                if (surf := _.surfaces.getSurfaceMut(sid)) {
                    upsertComponentNodes(surf, p.components.asSlice())?;
                    if (p.has_data_model && p.data_model_json.len > 0) {
                        surf.updateData("/", p.data_model_json.asSlice()) catch return A2uiRenderError.StateError;
                    }
                }
            },
            .UpdateComponents => {
                const p = &msg.update_components;
                const sid = p.surface_id.asSlice();
                if (!_.surfaces.hasSurface(sid)) {
                    _.surfaces.createSurface(sid, a2ui.BASIC_V1_CATALOG_ID, false) catch return A2uiRenderError.StateError;
                }
                if (surf := _.surfaces.getSurfaceMut(sid)) {
                    upsertComponentNodes(surf, p.components.asSlice())?;
                }
            },
            .UpdateDataModel => {
                const p = &msg.update_data_model;
                const sid = p.surface_id.asSlice();
                if (surf := _.surfaces.getSurfaceMut(sid)) {
                    const path = if (p.path.len == 0) "/" else p.path.asSlice();
                    const val = if (p.value_json.len == 0) "null" else p.value_json.asSlice();
                    surf.updateData(path, val) catch return A2uiRenderError.StateError;
                } else {
                    return A2uiRenderError.SurfaceNotFound;
                }
            },
            .DeleteSurface => {
                * = _.surfaces.deleteSurface(msg.delete_surface.surface_id.asSlice());
            },
            else => {},
        }
    }

    /// Parses and applies an A2UI v1.0 (or v0.9-compat) JSONL stream, returning applied message count.
    pub fn applyAgentJsonl(*_, jsonl_text: string): usize ! A2uiRenderError {
        let msgs = a2ui.parseAgentJsonl(_.alloc, jsonl_text) catch return A2uiRenderError.ProtocolError;
        defer {
            let k: usize = 0;
            while (k < msgs.len) : (k += 1) {
                if (m := msgs.atMut(k)) m.deinit();
            }
            msgs.deinit();
        }
        let i: usize = 0;
        while (i < msgs.len) : (i += 1) {
            _.applyAgentMessage(&msgs.buf[i])?;
        }
        return msgs.len;
    }

    // --- Recursive A2UI v1.0 Standard Catalog -> `@cap/ui` KitTree Rendering ---

    fn lookupRawProps(surf: *const a2ui.SurfaceModel, comp_id: string): string {
        if (idx := surf.components.getIndex(comp_id)) {
            if (idx < surf.components.items.len) {
                return surf.components.items.buf[idx].getPropsJson();
            }
        }
        return "{}";
    }

    fn renderResolvedNode(
        *_,
        surface_id: string,
        surf: *const a2ui.SurfaceModel,
        node: *const a2ui.ResolvedNode,
        v: *KitTree,
    ): void ! A2uiRenderError {
        const comp_id = node.getId();
        const comp_type = node.getType();
        const props = node.getResolvedPropsJson();
        const raw_props = _.lookupRawProps(surf, comp_id);
        _.rendered_components += 1;
        const theme = _.theme;
        const t = kitTheme(theme);

        // 1. Text
        if (std.mem.eql(u8, comp_type, "Text")) {
            let txt = propString(_.alloc, props, "text", "")?;
            defer txt.deinit();
            let hint = propString(_.alloc, props, "usageHint", "body")?;
            defer hint.deinit();
            let font_pt: f32 = 13.0;
            let face: u8 = FACE_REGULAR;
            let ink = t.text;
            const hs = hint.asSlice();
            if (std.mem.eql(u8, hs, "h1")) { font_pt = 24.0; face = FACE_BOLD; }
            else if (std.mem.eql(u8, hs, "h2")) { font_pt = 20.0; face = FACE_SEMIBOLD; }
            else if (std.mem.eql(u8, hs, "h3")) { font_pt = 16.0; face = FACE_SEMIBOLD; }
            else if (std.mem.eql(u8, hs, "h4")) { font_pt = 14.0; face = FACE_MEDIUM; }
            else if (std.mem.eql(u8, hs, "h5")) { font_pt = 13.0; face = FACE_MEDIUM; }
            else if (std.mem.eql(u8, hs, "caption")) { font_pt = 11.5; ink = t.muted; }
            const st = v.style(Style{ font: Font.sized(font_pt, face), color: ink });
            * = v.text(comp_id, txt.asSlice(), st);
            return;
        }

        // 2. Button
        if (std.mem.eql(u8, comp_type, "Button")) {
            let label = propString(_.alloc, props, "text", "")?;
            defer label.deinit();
            if (label.len == 0) {
                let lbl2 = propString(_.alloc, props, "label", comp_id)?;
                defer lbl2.deinit();
                label.appendSlice(lbl2.asSlice()) catch return A2uiRenderError.OutOfMemory;
            }
            let kind_s = propString(_.alloc, props, "variant", "")?;
            defer kind_s.deinit();
            const is_primary = propBool(props, "primary", false);
            const kind: ButtonKind = if (kind_s.len > 0) parseButtonKind(kind_s.asSlice()) else if (is_primary) ButtonKind.Primary else ButtonKind.Secondary;
            const disabled = propBool(props, "disabled", false);
            const fill = propBool(props, "fill", false);

            let action_name = OwnedStr.init(_.alloc);
            defer action_name.deinit();
            let ctx_json = OwnedStr.init(_.alloc);
            defer ctx_json.deinit();
            if (act_raw := jsonFindFieldRaw(raw_props, "action")) {
                if (an := jsonFindFieldRaw(act_raw, "name")) {
                    let s_an = unescapeJsonString(_.alloc, an)?;
                    defer s_an.deinit();
                    action_name.appendSlice(s_an.asSlice()) catch return A2uiRenderError.OutOfMemory;
                }
                if (cj := jsonFindFieldRaw(act_raw, "context")) {
                    ctx_json.appendSlice(cj) catch return A2uiRenderError.OutOfMemory;
                }
            }
            if (action_name.len == 0) {
                action_name.appendSlice(comp_id) catch return A2uiRenderError.OutOfMemory;
            }
            const mid = _.registerBinding(
                surface_id,
                comp_id,
                action_name.asSlice(),
                if (ctx_json.len == 0) "{}" else ctx_json.asSlice(),
                "",
                "Button",
            )?;
            const spec = ButtonStyle{
                kind: kind,
                size: ButtonSize.Md,
                disabled: disabled,
                fill: fill,
            };
            button(v, comp_id, label.asSlice(), spec, theme, mid);
            return;
        }

        // 3. TextField (backed by `@cap/ui/src/field` TextField + two-way DataModel binding)
        if (std.mem.eql(u8, comp_type, "TextField")) {
            let label = propString(_.alloc, props, "label", "")?;
            defer label.deinit();
            let val = propString(_.alloc, props, "text", "")?;
            defer val.deinit();
            if (val.len == 0) {
                let v2 = propString(_.alloc, props, "value", "")?;
                defer v2.deinit();
                val.appendSlice(v2.asSlice()) catch return A2uiRenderError.OutOfMemory;
            }
            const obscured = propBool(props, "obscureText", false);
            let data_path = extractDataPathFromRawProps(_.alloc, raw_props, "text")?;
            defer data_path.deinit();
            if (data_path.len == 0) {
                let dp2 = extractDataPathFromRawProps(_.alloc, raw_props, "value")?;
                defer dp2.deinit();
                data_path.appendSlice(dp2.asSlice()) catch return A2uiRenderError.OutOfMemory;
            }
            const fidx = _.getOrCreateField(surface_id, comp_id, val.asSlice(), obscured)?;
            const mid = _.registerBinding(surface_id, comp_id, "change", "{}", data_path.asSlice(), "TextField")?;
            field(v, comp_id, label.asSlice(), &_.fields.buf[fidx].tf, theme, mid);
            return;
        }

        // 4. CheckBox
        if (std.mem.eql(u8, comp_type, "CheckBox")) {
            let label = propString(_.alloc, props, "label", "")?;
            defer label.deinit();
            const checked = propBool(props, "value", false);
            let data_path = extractDataPathFromRawProps(_.alloc, raw_props, "value")?;
            defer data_path.deinit();
            const mid = _.registerBinding(surface_id, comp_id, "toggle", "{}", data_path.asSlice(), "CheckBox")?;
            checkbox(v, comp_id, label.asSlice(), if (checked) CheckState.Checked else CheckState.Unchecked, mid, theme);
            return;
        }

        // 5. Slider
        if (std.mem.eql(u8, comp_type, "Slider")) {
            let label = propString(_.alloc, props, "label", comp_id)?;
            defer label.deinit();
            const val = propF32(props, "value", 0.0);
            const min_v = propF32(props, "min", 0.0);
            const max_v = propF32(props, "max", 100.0);
            const step_v = propF32(props, "step", 1.0);
            const width_v = propF32(props, "width", 220.0);
            const disabled = propBool(props, "disabled", false);
            let data_path = extractDataPathFromRawProps(_.alloc, raw_props, "value")?;
            defer data_path.deinit();
            const mid = _.registerBinding(surface_id, comp_id, "slide", "{}", data_path.asSlice(), "Slider")?;
            slider(
                v,
                comp_id,
                label.asSlice(),
                val,
                SliderSpec{ min: min_v, max: max_v, step: step_v, width: width_v, disabled: disabled },
                theme,
                mid,
            );
            return;
        }

        // 6. Tabs
        if (std.mem.eql(u8, comp_type, "Tabs")) {
            const default_active = propU64(props, "activeTab", 0);
            const active_idx = _.getActiveTab(surface_id, comp_id, default_active)?;
            let var_s = propString(_.alloc, props, "variant", "underline")?;
            defer var_s.deinit();
            const tab_var = if (std.mem.eql(u8, var_s.asSlice(), "pill")) TabVariant.Pill else TabVariant.Underline;
            const mid = _.registerBinding(surface_id, comp_id, "selectTab", "{}", "", "Tabs")?;

            // Build tab labels from children IDs or `tabTitles` prop
            let child_labels = ManagedVec<string>.init(_.alloc);
            defer child_labels.deinit();
            const nch = node.childCount();
            let i: usize = 0;
            while (i < nch) : (i += 1) {
                child_labels.push(node.children.buf[i].getId()) catch return A2uiRenderError.OutOfMemory;
            }
            * = v.beginCol(comp_id, BoxSpec{ w: Sizing.Fill, h: Sizing.Hug, gap: 8.0 });
            if (child_labels.len > 0) {
                tabs(v, "strip", child_labels.asSlice(), active_idx, tab_var, theme, mid);
                const sel_u: usize = if ((active_idx as usize) < nch) (active_idx as usize) else 0;
                _.renderResolvedNode(surface_id, surf, &node.children.buf[sel_u], v)?;
            }
            v.end();
            return;
        }

        // 7. Card
        if (std.mem.eql(u8, comp_type, "Card")) {
            let tone_s = propString(_.alloc, props, "tone", "default")?;
            defer tone_s.deinit();
            let title = propString(_.alloc, props, "title", "")?;
            defer title.deinit();
            let subtitle = propString(_.alloc, props, "subtitle", "")?;
            defer subtitle.deinit();
            const tone = parseCardTone(tone_s.asSlice());
            if (title.len > 0 || subtitle.len > 0) {
                cardTitledBegin(v, comp_id, title.asSlice(), subtitle.asSlice(), tone, theme);
            } else {
                cardTonedBegin(v, comp_id, tone, theme);
            }
            _.renderChildren(surface_id, surf, node, v)?;
            if (title.len > 0 || subtitle.len > 0) cardTitledEnd(v) else cardTonedEnd(v);
            return;
        }

        // 8. Row
        if (std.mem.eql(u8, comp_type, "Row")) {
            let al_s = propString(_.alloc, props, "alignment", "center")?;
            defer al_s.deinit();
            let dist_s = propString(_.alloc, props, "distribution", "start")?;
            defer dist_s.deinit();
            const gap = propF32(props, "gap", 8.0);
            * = v.beginRow(comp_id, BoxSpec{
                w: Sizing.Fill,
                h: Sizing.Hug,
                gap: nonnegF32(gap),
                align_mode: parseAlignment(al_s.asSlice()),
                justify: parseDistribution(dist_s.asSlice()),
            });
            _.renderChildren(surface_id, surf, node, v)?;
            v.end();
            return;
        }

        // 9. Column / List
        if (std.mem.eql(u8, comp_type, "Column") || std.mem.eql(u8, comp_type, "List")) {
            let al_s = propString(_.alloc, props, "alignment", "start")?;
            defer al_s.deinit();
            let dist_s = propString(_.alloc, props, "distribution", "start")?;
            defer dist_s.deinit();
            const gap = propF32(props, "gap", 8.0);
            * = v.beginCol(comp_id, BoxSpec{
                w: Sizing.Fill,
                h: Sizing.Hug,
                gap: nonnegF32(gap),
                align_mode: parseAlignment(al_s.asSlice()),
                justify: parseDistribution(dist_s.asSlice()),
            });
            _.renderChildren(surface_id, surf, node, v)?;
            v.end();
            return;
        }

        // 10. Modal
        if (std.mem.eql(u8, comp_type, "Modal")) {
            const is_open = propBool(props, "open", true);
            let title = propString(_.alloc, props, "title", "")?;
            defer title.deinit();
            const mid = _.registerBinding(surface_id, comp_id, "close", "{}", "", "Modal")?;
            if (dialogBegin(v, comp_id, is_open, title.asSlice(), theme, mid)) {
                _.renderChildren(surface_id, surf, node, v)?;
                dialogEnd(v);
            }
            return;
        }

        // 11. Divider
        if (std.mem.eql(u8, comp_type, "Divider")) {
            let axis_s = propString(_.alloc, props, "axis", "horizontal")?;
            defer axis_s.deinit();
            const orient = if (std.mem.eql(u8, axis_s.asSlice(), "vertical")) DividerOrientation.Vertical else DividerOrientation.Horizontal;
            dividerOriented(v, comp_id, orient, theme);
            return;
        }

        // 12. Image (with `@agent/a2ui` URL security gate!)
        if (std.mem.eql(u8, comp_type, "Image")) {
            let url = propString(_.alloc, props, "url", "")?;
            defer url.deinit();
            let hint = propString(_.alloc, props, "usageHint", "mediumFeature")?;
            defer hint.deinit();
            const w = propF32(props, "width", 64.0);
            const h = propF32(props, "height", 64.0);
            const url_ok = url.len > 0 && a2ui.validateUrl(url.asSlice(), a2ui.UrlContext.Media, &_.url_policy);
            if (!url_ok) {
                let alt = propString(_.alloc, props, "alt", "?")?;
                defer alt.deinit();
                avatarInitials(v, comp_id, alt.asSlice(), if (w > 0.0) w else 32.0, t.border, t.muted, AvatarShape.Rounded);
                return;
            }
            // Deterministic non-zero ImageId derived from validated URL hash
            const img_raw: u32 = ((std.hash.Wyhash.hash(0, url.asSlice()) & 0x7FFF_FFFF) as u32) | 1;
            const img_id = ImageId.uploaded(img_raw);
            if (std.mem.eql(u8, hint.asSlice(), "avatar")) {
                avatarImage(v, comp_id, img_id, if (w > 0.0) w else 32.0, AvatarShape.Circle);
            } else {
                * = v.image(comp_id, Size.init(nonnegF32(w), nonnegF32(h)), img_id);
            }
            return;
        }

        // 13. Badge
        if (std.mem.eql(u8, comp_type, "Badge")) {
            let lbl = propString(_.alloc, props, "label", "")?;
            defer lbl.deinit();
            if (lbl.len == 0) {
                let t2 = propString(_.alloc, props, "text", "")?;
                defer t2.deinit();
                lbl.appendSlice(t2.asSlice()) catch return A2uiRenderError.OutOfMemory;
            }
            let tone_s = propString(_.alloc, props, "tone", "neutral")?;
            defer tone_s.deinit();
            badge(v, comp_id, lbl.asSlice(), parseBadgeTone(tone_s.asSlice()), theme);
            return;
        }

        // 14. Progress
        if (std.mem.eql(u8, comp_type, "Progress")) {
            const indeterminate = propBool(props, "indeterminate", false);
            if (indeterminate) {
                const sz = propF32(props, "size", 18.0);
                spinner(v, comp_id, sz, t.accent);
                return;
            }
            const val = clamp01(propF32(props, "value", 0.0));
            const width_v = propF32(props, "width", 0.0);
            const warn_at = propF32(props, "warnAt", -1.0);
            const danger_at = propF32(props, "dangerAt", -1.0);
            if (warn_at >= 0.0 || danger_at >= 0.0) {
                meter(v, comp_id, val, if (warn_at >= 0.0) warn_at else 0.75, if (danger_at >= 0.0) danger_at else 0.90, width_v, theme);
            } else {
                progressBar(v, comp_id, val, width_v, theme);
            }
            return;
        }

        // 15. Extended Kit Widgets: Switch, Accordion, Callout, Toast, RollingNumber
        if (std.mem.eql(u8, comp_type, "Switch")) {
            let lbl = propString(_.alloc, props, "label", comp_id)?;
            defer lbl.deinit();
            const checked = propBool(props, "value", false);
            let data_path = extractDataPathFromRawProps(_.alloc, raw_props, "value")?;
            defer data_path.deinit();
            const mid = _.registerBinding(surface_id, comp_id, "toggle", "{}", data_path.asSlice(), "Switch")?;
            switchControl(v, comp_id, lbl.asSlice(), checked, mid, theme);
            return;
        }

        if (std.mem.eql(u8, comp_type, "Accordion")) {
            let title = propString(_.alloc, props, "title", comp_id)?;
            defer title.deinit();
            const expanded = propBool(props, "expanded", true);
            const mid = _.registerBinding(surface_id, comp_id, "toggle", "{}", "", "Accordion")?;
            if (accordionBegin(v, comp_id, title.asSlice(), expanded, theme, mid)) {
                _.renderChildren(surface_id, surf, node, v)?;
                accordionEnd(v);
            }
            return;
        }

        if (std.mem.eql(u8, comp_type, "Callout")) {
            let tone_s = propString(_.alloc, props, "tone", "info")?;
            defer tone_s.deinit();
            let title = propString(_.alloc, props, "title", "")?;
            defer title.deinit();
            let msg_s = propString(_.alloc, props, "message", "")?;
            defer msg_s.deinit();
            callout(v, comp_id, parseFeedbackTone(tone_s.asSlice()), title.asSlice(), msg_s.asSlice(), theme);
            return;
        }

        if (std.mem.eql(u8, comp_type, "Toast")) {
            let tone_s = propString(_.alloc, props, "tone", "info")?;
            defer tone_s.deinit();
            let msg_s = propString(_.alloc, props, "message", "")?;
            defer msg_s.deinit();
            let dis_s = propString(_.alloc, props, "dismissLabel", "Dismiss")?;
            defer dis_s.deinit();
            const mid = _.registerBinding(surface_id, comp_id, "dismiss", "{}", "", "Toast")?;
            toast(v, comp_id, parseFeedbackTone(tone_s.asSlice()), msg_s.asSlice(), dis_s.asSlice(), theme, mid);
            return;
        }

        if (std.mem.eql(u8, comp_type, "RollingNumber")) {
            const val = propU64(props, "value", 0);
            const cols = propU64(props, "columns", 5);
            const pt = propF32(props, "size", 18.0);
            const oidx = _.getOrUpdateOdometer(surface_id, comp_id, val, cols)?;
            rollingNumber(v, comp_id, &_.odometers.buf[oidx].odo, NumberType.fromTheme(theme, pt));
            return;
        }

        // Fallback container for custom catalog components: render children in a column.
        * = v.beginCol(comp_id, BoxSpec{ w: Sizing.Fill, h: Sizing.Hug, gap: 6.0 });
        _.renderChildren(surface_id, surf, node, v)?;
        v.end();
    }

    fn renderChildren(
        *_,
        surface_id: string,
        surf: *const a2ui.SurfaceModel,
        node: *const a2ui.ResolvedNode,
        v: *KitTree,
    ): void ! A2uiRenderError {
        const n = node.childCount();
        let i: usize = 0;
        while (i < n) : (i += 1) {
            _.renderResolvedNode(surface_id, surf, &node.children.buf[i], v)?;
        }
    }

    /// Resolves `surface_id` via `@agent/a2ui` `NodeResolver` and renders it into `out_tree`.
    /// Returns the number of A2UI components rendered.
    pub fn renderSurface(*_, surface_id: string, out_tree: *KitTree): usize ! A2uiRenderError {
        const surf_ptr = _.surfaces.getSurface(surface_id) orelse return A2uiRenderError.SurfaceNotFound;
        let resolved = _.resolver.resolveSurface(_.alloc, surf_ptr) catch return A2uiRenderError.ExpressionError;
        defer resolved.deinit();

        out_tree.clear();
        _.clearBindings();
        _.rendered_components = 0;
        _.renderResolvedNode(surface_id, surf_ptr, &resolved, out_tree)?;
        return _.rendered_components;
    }

    /// Resolves, renders, lays out inside `viewport`, and encodes `surface_id` into GPU `FrameBuffers`.
    pub fn renderSurfaceToFrame(
        *_,
        surface_id: string,
        viewport: Rect,
        out_tree: *KitTree,
        out_fb: *FrameBuffers,
    ): usize ! A2uiRenderError {
        const count = _.renderSurface(surface_id, out_tree)?;
        out_tree.layout(viewport);
        out_fb.clear();
        out_tree.emitFrame(out_fb, viewport) catch return A2uiRenderError.RaiiError;
        return count;
    }

    // --- UserAction Dispatch & Two-Way DataModel Write-Back ---

    pub fn findBindingByMsg(*_, msg_id: u64): (*const A2uiActionBinding)? {
        let i: usize = 0;
        while (i < _.bindings.len) : (i += 1) {
            if (_.bindings.buf[i].msg_id == msg_id) return &_.bindings.buf[i];
        }
        return null;
    }

    pub fn findBindingByComponent(*_, surface_id: string, comp_id: string): (*const A2uiActionBinding)? {
        let i: usize = 0;
        while (i < _.bindings.len) : (i += 1) {
            const b = &_.bindings.buf[i];
            if (std.mem.eql(u8, b.surfaceId(), surface_id) && std.mem.eql(u8, b.componentId(), comp_id)) {
                return b;
            }
        }
        return null;
    }

    /// Evaluates any `@path` / dynamic expressions inside `context_json` against `surf.data_model`.
    fn resolveActionContext(surf: *const a2ui.SurfaceModel, context_json: string): OwnedStr ! A2uiRenderError {
        const trimmed = trimWs(context_json);
        if (trimmed.len < 2 || trimmed[0] != '{') {
            return OwnedStr.fromSlice(_.alloc, "{}") catch return A2uiRenderError.OutOfMemory;
        }
        let dctx = a2ui.DataContext.init(_.alloc, "/") catch return A2uiRenderError.StateError;
        defer dctx.deinit();
        let out = OwnedStr.init(_.alloc);
        errdefer out.deinit();
        out.appendByte('{') catch return A2uiRenderError.OutOfMemory;
        let i: usize = 1;
        let written: usize = 0;
        while (i < trimmed.len) {
            while (i < trimmed.len && (trimmed[i] == ' ' || trimmed[i] == '\t' || trimmed[i] == '\n' || trimmed[i] == '\r' || trimmed[i] == ',')) : (i += 1) {}
            if (i >= trimmed.len || trimmed[i] == '}') break;
            if (trimmed[i] != '"') break;
            const k_end = skipJsonValue(trimmed, i);
            const k_raw = trimmed[i..k_end];
            i = k_end;
            while (i < trimmed.len && (trimmed[i] == ' ' || trimmed[i] == '\t' || trimmed[i] == '\n' || trimmed[i] == '\r')) : (i += 1) {}
            if (i >= trimmed.len || trimmed[i] != ':') break;
            i += 1;
            while (i < trimmed.len && (trimmed[i] == ' ' || trimmed[i] == '\t' || trimmed[i] == '\n' || trimmed[i] == '\r')) : (i += 1) {}
            const v_start = i;
            const v_end = skipJsonValue(trimmed, v_start);
            const v_raw = trimWs(trimmed[v_start..v_end]);
            let evaluated = a2ui.evalExpression(_.alloc, v_raw, &surf.data_model, &dctx) catch return A2uiRenderError.ExpressionError;
            defer evaluated.deinit();
            if (written > 0) out.appendByte(',') catch return A2uiRenderError.OutOfMemory;
            out.appendSlice(k_raw) catch return A2uiRenderError.OutOfMemory;
            out.appendByte(':') catch return A2uiRenderError.OutOfMemory;
            out.appendSlice(evaluated.asSlice()) catch return A2uiRenderError.OutOfMemory;
            written += 1;
            i = v_end;
        }
        out.appendByte('}') catch return A2uiRenderError.OutOfMemory;
        return out;
    }

    fn dispatchBinding(*_, b: *const A2uiActionBinding, timestamp_iso: string, now_ms: i64): OwnedStr ! A2uiRenderError {
        const surf = _.surfaces.getSurface(b.surfaceId()) orelse return A2uiRenderError.SurfaceNotFound;
        let resolved_ctx = _.resolveActionContext(surf, b.contextJson())?;
        defer resolved_ctx.deinit();
        return _.dispatcher.dispatch(
            "",
            b.surfaceId(),
            b.componentId(),
            b.actionName(),
            resolved_ctx.asSlice(),
            timestamp_iso,
            surf.getCatalogId(),
            "",
            now_ms,
        ) catch return A2uiRenderError.RpcError;
    }

    /// Dispatches the A2UI v1.0 `userAction` bound to `KitTree` click message `msg_id`, returning wire JSON.
    pub fn dispatchClickMsg(*_, msg_id: u64, timestamp_iso: string, now_ms: i64): OwnedStr ! A2uiRenderError {
        const b = _.findBindingByMsg(msg_id) orelse return A2uiRenderError.ActionNotFound;
        return _.dispatchBinding(b, timestamp_iso, now_ms);
    }

    /// Dispatches the A2UI v1.0 `userAction` for `(surface_id, comp_id)`, returning wire JSON.
    pub fn dispatchComponentAction(
        *_,
        surface_id: string,
        comp_id: string,
        timestamp_iso: string,
        now_ms: i64,
    ): OwnedStr ! A2uiRenderError {
        const b = _.findBindingByComponent(surface_id, comp_id) orelse return A2uiRenderError.ActionNotFound;
        return _.dispatchBinding(b, timestamp_iso, now_ms);
    }

    /// Two-way DataModel write-back when a bound `TextField`, `CheckBox`, `Slider`, or `Switch` changes value.
    pub fn handleDataBindingUpdate(
        *_,
        surface_id: string,
        comp_id: string,
        new_json_val: string,
    ): bool ! A2uiRenderError {
        const b = _.findBindingByComponent(surface_id, comp_id) orelse return false;
        const path = b.dataPath();
        if (path.len == 0) return false;
        const surf = _.surfaces.getSurfaceMut(surface_id) orelse return A2uiRenderError.SurfaceNotFound;
        surf.updateData(path, new_json_val) catch return A2uiRenderError.StateError;
        return true;
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.clearBindings();
        _.bindings.deinit();
        let i: usize = 0;
        while (i < _.fields.len) : (i += 1) {
            if (f := _.fields.atMut(i)) f.deinit();
        }
        _.fields.deinit();
        let j: usize = 0;
        while (j < _.tab_slots.len) : (j += 1) {
            if (ts := _.tab_slots.atMut(j)) ts.deinit();
        }
        _.tab_slots.deinit();
        let k: usize = 0;
        while (k < _.odometers.len) : (k += 1) {
            if (od := _.odometers.atMut(k)) od.deinit();
        }
        _.odometers.deinit();
        _.url_policy.deinit();
        _.dispatcher.deinit();
        _.surfaces.deinit();
    }
}
