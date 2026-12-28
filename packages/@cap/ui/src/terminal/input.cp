// Origin: Ported from _ref/blood/pkg/ui/terminal/input.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pure host-event translation (`HostEvent` -> `PaneInput`), cell-grid metrics, multi-click tracking,
// and complete terminal input wire encoders: Kitty keyboard protocol (CSI u), xterm modifiers &
// modifyOtherKeys, application cursor/keypad modes, mouse tracking (X10/Normal/Button/Any with
// Legacy/UTF-8/SGR 1006/URXVT 1015/SGR-Pixels 1016), bracketed paste, focus, and in-band resize.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { encodeUtf8 } from "cap:unicode";
import { HostEvent, isFiniteF32 } from "../gpu/abi.cp";
import {
    KEY_BACKSPACE, KEY_DELETE, KEY_DOWN, KEY_END, KEY_ENTER, KEY_ESCAPE, KEY_F1, KEY_HOME,
    KEY_INSERT, KEY_LEFT, KEY_PAGE_DOWN, KEY_PAGE_UP, KEY_RIGHT, KEY_TAB, KEY_UP,
    MOD_ALT, MOD_CAPS_LOCK, MOD_CTRL, MOD_NUM_LOCK, MOD_SHIFT, MOD_SUPER,
} from "../tokens/index.cp";
import { Button } from "../view/events.cp";
import {
    COMMIT_COMPOSED, EV_BLUR, EV_COMMIT, EV_DOWN, EV_FOCUS, EV_KEY, EV_KEY_UP, EV_MODS,
    EV_MOVE, EV_PREEDIT, EV_RESIZE, EV_SCROLL, EV_TEXT, EV_UP, HOST_KEY_BACKSPACE,
    HOST_KEY_DELETE, HOST_KEY_DOWN, HOST_KEY_END, HOST_KEY_ENTER, HOST_KEY_ESCAPE,
    HOST_KEY_F1, HOST_KEY_F12, HOST_KEY_HOME, HOST_KEY_INSERT, HOST_KEY_LEFT,
    HOST_KEY_PAGE_DOWN, HOST_KEY_PAGE_UP, HOST_KEY_RIGHT, HOST_KEY_SPACE, HOST_KEY_TAB,
    HOST_KEY_UP, MOD_REPEAT, ScrollPhase, buttonFromMods, wheelPhase, wheelPrecise,
} from "../window/coreEvents.cp";

// ============================================================================
// Constants, Platform & Grid Geometry
// ============================================================================

const CLICK_WINDOW_NS: u64 = 400_000_000;
const CLICK_RADIUS_SQ: f32 = 16.0;
const MAX_GRID_DIM: u64 = 10_000;
const HOST_MOD_CMD: u32 = 1;
const HOST_MOD_SHIFT: u32 = 2;
const HOST_MOD_OPT: u32 = 4;
const HOST_MOD_CTRL: u32 = 8;
const HOST_MOD_MASK: u32 = HOST_MOD_CMD | HOST_MOD_SHIFT | HOST_MOD_OPT | HOST_MOD_CTRL;
const DISCRETE_WHEEL_PT: f32 = 40.0;
const DISCRETE_LINES_PER_STEP: f32 = 3.0;
const DEFAULT_CELL_W: f32 = 8.4;
const DEFAULT_CELL_H: f32 = 18.0;
const DEFAULT_ASCENT: f32 = 13.5;
const DEFAULT_DESCENT: f32 = 4.5;
const DEFAULT_PAD_X: f32 = 10.0;
const DEFAULT_PAD_Y: f32 = 8.0;
const MAX_SCROLL_LINES: i64 = 1_000;

/// Host OS family governing how `HostEvent.mods` bit 1 (`MOD_PRIMARY`) and bit 8 map to `Ctrl` vs `Super`.
pub enum HostPlatform: u8 {
    MacOs = 0,
    Other = 1,

    static fn current(): HostPlatform {
        return HostPlatform.Other;
    }
}

/// Terminal grid dimensions in cells (always >= 1x1).
pub struct GridSize {
    rows: u64 = 24,
    cols: u64 = 80,

    static fn init(rows: u64, cols: u64): GridSize {
        return GridSize{
            rows: if (rows == 0) 1 else rows,
            cols: if (cols == 0) 1 else cols,
        };
    }

    fn eql(other: GridSize): bool {
        return _.rows == other.rows && _.cols == other.cols;
    }
}

/// Terminal viewport dimensions in physical pixels (used by CSI 14 t, SGR-Pixels, CSI 48).
pub struct PixelSize {
    width: u32 = 0,
    height: u32 = 0,

    static fn init(w: u32, h: u32): PixelSize {
        return PixelSize{ width: w, height: h };
    }

    fn eql(other: PixelSize): bool {
        return _.width == other.width && _.height == other.height;
    }
}

/// Integer cell coordinate `(col, row)` returned by `CellMetrics.hitCell`.
pub struct CellCoord {
    col: u64 = 0,
    row: u64 = 0,

    fn eql(other: CellCoord): bool { return _.col == other.col && _.row == other.row; }
}

/// Measured geometry of one monospace terminal cell and outer pane padding, in logical points.
pub struct CellMetrics {
    cell_w: f32 = DEFAULT_CELL_W,
    cell_h: f32 = DEFAULT_CELL_H,
    ascent: f32 = DEFAULT_ASCENT,
    descent: f32 = DEFAULT_DESCENT,
    pad_x: f32 = DEFAULT_PAD_X,
    pad_y: f32 = DEFAULT_PAD_Y,
    scale_factor: f32 = 1.0,

    static fn defaultMono(): CellMetrics {
        return CellMetrics{};
    }

    fn eql(other: CellMetrics): bool {
        return _.cell_w == other.cell_w && _.cell_h == other.cell_h
            && _.ascent == other.ascent && _.descent == other.descent
            && _.pad_x == other.pad_x && _.pad_y == other.pad_y
            && _.scale_factor == other.scale_factor;
    }

    /// Number of terminal rows and columns that fit inside `(view_w, view_h)` logical points.
    fn gridFor(view_w: f32, view_h: f32): GridSize {
        const px = clampNonnegF32(_.pad_x);
        const py = clampNonnegF32(_.pad_y);
        const usable_w = clampNonnegF32(view_w) - px * 2.0;
        const usable_h = clampNonnegF32(view_h) - py * 2.0;
        const cols = dimCountF32(usable_w, _.cell_w);
        const rows = dimCountF32(usable_h, _.cell_h);
        return GridSize.init(rows, cols);
    }

    /// Maps a point `(x_pt, y_pt)` inside the pane to a clamped 0-based `(col, row)` coordinate.
    fn hitCell(x_pt: f32, y_pt: f32, size: GridSize): CellCoord {
        return CellCoord{
            col: clampIndexF32(x_pt, _.pad_x, _.cell_w, size.cols),
            row: clampIndexF32(y_pt, _.pad_y, _.cell_h, size.rows),
        };
    }
}

fn clampNonnegF32(v: f32): f32 {
    return if (!isFiniteF32(v) || !(v > 0.0)) 0.0 else v;
}

fn dimCountF32(usable: f32, cell: f32): u64 {
    if (!isFiniteF32(usable) || !isFiniteF32(cell) || !(usable > 0.0) || !(cell > 0.0)) {
        return 1;
    }
    const ratio: f64 = (usable as f64) / (cell as f64);
    if (!(ratio >= 1.0)) return 1;
    if (ratio >= (MAX_GRID_DIM as f64)) return MAX_GRID_DIM;
    return ratio as u64;
}

fn clampIndexF32(pos: f32, pad: f32, cell: f32, limit: u64): u64 {
    if (limit <= 1 || !isFiniteF32(pos) || !isFiniteF32(cell) || !(cell > 0.0)) {
        return 0;
    }
    const safe_pad = clampNonnegF32(pad);
    const local: f64 = (pos as f64) - (safe_pad as f64);
    if (!(local > 0.0)) return 0;
    const raw: f64 = local / (cell as f64);
    if (!(raw > 0.0)) return 0;
    const max_idx = limit - 1;
    if (raw >= (max_idx as f64)) return max_idx;
    return raw as u64;
}

// ============================================================================
// Keyboard & Mouse Types + Kitty Flags + Mode Enums
// ============================================================================

pub enum OptionAsAlt: u8 {
    None = 0,
    Left = 1,
    Right = 2,
    Both = 3,
}

pub enum AltSide: u8 {
    Either = 0,
    Left = 1,
    Right = 2,
}

pub struct KeyMods {
    shift: bool = false,
    alt: bool = false,
    ctrl: bool = false,
    super_key: bool = false,
    caps_lock: bool = false,
    num_lock: bool = false,
    alt_side: AltSide = AltSide.Either,

    static fn none(): KeyMods { return KeyMods{}; }

    fn toModBits(): u8 {
        let bits: u8 = 0;
        if (_.shift) bits |= MOD_SHIFT;
        if (_.alt) bits |= MOD_ALT;
        if (_.ctrl) bits |= MOD_CTRL;
        if (_.super_key) bits |= MOD_SUPER;
        if (_.caps_lock) bits |= MOD_CAPS_LOCK;
        if (_.num_lock) bits |= MOD_NUM_LOCK;
        return bits;
    }

    fn xtermParam(): u32 {
        let m: u32 = 0;
        if (_.shift) m |= 1;
        if (_.alt) m |= 2;
        if (_.ctrl) m |= 4;
        if (_.super_key) m |= 8;
        return m + 1;
    }

    fn kittyParam(): u32 {
        let m: u32 = 0;
        if (_.shift) m |= 1;
        if (_.alt) m |= 2;
        if (_.ctrl) m |= 4;
        if (_.super_key) m |= 8;
        if (_.caps_lock) m |= 64;
        if (_.num_lock) m |= 128;
        return m + 1;
    }

    fn hasAny(): bool {
        return _.shift || _.alt || _.ctrl || _.super_key;
    }

    fn eql(other: KeyMods): bool {
        return _.shift == other.shift && _.alt == other.alt && _.ctrl == other.ctrl
            && _.super_key == other.super_key && _.caps_lock == other.caps_lock
            && _.num_lock == other.num_lock && _.alt_side == other.alt_side;
    }
}

pub enum KeyKind: u8 {
    Char = 0,
    Tab = 1,
    Enter = 2,
    Escape = 3,
    Backspace = 4,
    Up = 5,
    Down = 6,
    Left = 7,
    Right = 8,
    Insert = 9,
    Delete = 10,
    Home = 11,
    End = 12,
    PageUp = 13,
    PageDown = 14,
    FnKey = 15,
}

pub struct TermKey {
    kind: KeyKind = KeyKind.Char,
    codepoint: u32 = 0,
    fn_num: u8 = 0,

    static fn charKey(cp: u32): TermKey { return TermKey{ kind: KeyKind.Char, codepoint: cp }; }
    static fn named(kind: KeyKind): TermKey { return TermKey{ kind: kind }; }
    static fn fnKey(num: u8): TermKey { return TermKey{ kind: KeyKind.FnKey, fn_num: num }; }

    fn eql(other: TermKey): bool {
        return _.kind == other.kind && _.codepoint == other.codepoint && _.fn_num == other.fn_num;
    }
}

pub enum KeyAction: u8 {
    Press = 1,
    Repeat = 2,
    Release = 3,
}

fn optU32Eql(a: u32?, b: u32?): bool {
    if (va := a) {
        if (vb := b) return va == vb;
        return false;
    }
    return b == null;
}

/// Complete keyboard event carrying optional shifted/base layout scalars and inline UTF-8 text.
pub struct KeyEvent {
    key: TermKey = TermKey{},
    mods: KeyMods = KeyMods{},
    action: KeyAction = KeyAction.Press,
    text_buf: [16]u8 = [0; 16],
    text_len: u8 = 0,
    shifted_key: u32? = null,
    base_layout_key: u32? = null,

    static fn init(key: TermKey, mods: KeyMods, action: KeyAction, text: []const u8): KeyEvent {
        let ev = KeyEvent{ key: key, mods: mods, action: action };
        const n: usize = if (text.len > 16) 16 else text.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            ev.text_buf[i] = text[i];
        }
        ev.text_len = n as u8;
        return ev;
    }

    fn textSlice(): []const u8 {
        return _.text_buf[0.._.text_len as usize];
    }

    fn eql(other: KeyEvent): bool {
        return _.key.eql(other.key) && _.mods.eql(other.mods) && _.action == other.action
            && std.mem.eql(u8, _.textSlice(), other.textSlice())
            && optU32Eql(_.shifted_key, other.shifted_key)
            && optU32Eql(_.base_layout_key, other.base_layout_key);
    }
}

pub enum MouseButton: u8 {
    None = 0,
    Left = 1,
    Middle = 2,
    Right = 3,
    WheelUp = 4,
    WheelDown = 5,
    WheelLeft = 6,
    WheelRight = 7,
}

pub enum MouseEventKind: u8 {
    Press = 0,
    Release = 1,
    Move = 2,
    Drag = 3,
    Wheel = 4,
}

pub struct MouseEvent {
    kind: MouseEventKind = MouseEventKind.Press,
    button: MouseButton = MouseButton.Left,
    col: u64 = 0,
    row: u64 = 0,
    x_px: u32 = 0,
    y_px: u32 = 0,
    mods: KeyMods = KeyMods{},

    fn eql(other: MouseEvent): bool {
        return _.kind == other.kind && _.button == other.button
            && _.col == other.col && _.row == other.row
            && _.x_px == other.x_px && _.y_px == other.y_px
            && _.mods.eql(other.mods);
    }
}

/// Active mouse tracking protocol (`?9`, `?1000`, `?1002`, `?1003`).
pub enum MouseTrackingMode: u8 {
    Off = 0,
    X10 = 1,
    Normal = 2,
    ButtonEvent = 3,
    AnyEvent = 4,
}

/// Active mouse coordinate wire encoding (default, `?1005`, `?1006`, `?1015`, `?1016`).
pub enum MouseEncoding: u8 {
    Legacy = 0,
    Utf8 = 1,
    Sgr = 2,
    Urxvt = 3,
    SgrPixels = 4,
}

/// Xterm `modifyOtherKeys` level (`CSI > 4 ; Ps m`).
pub enum ModifyOtherKeys: u8 {
    Off = 0,
    Other = 1,
    All = 2,
}

/// Kitty keyboard protocol progressive enhancement flags (`CSI = flags ; mode u`).
pub const KITTY_DISAMBIGUATE: u8 = 1;
pub const KITTY_REPORT_EVENTS: u8 = 2;
pub const KITTY_REPORT_ALTERNATES: u8 = 4;
pub const KITTY_REPORT_ALL_KEYS: u8 = 8;
pub const KITTY_REPORT_TEXT: u8 = 16;

pub struct KittyFlags {
    raw: u8 = 0,

    static fn none(): KittyFlags { return KittyFlags{ raw: 0 }; }
    static fn fromBits(val: u8): KittyFlags { return KittyFlags{ raw: val & 0x1F }; }

    fn bits(): u8 { return _.raw; }
    fn disambiguate(): bool { return (_.raw & KITTY_DISAMBIGUATE) != 0; }
    fn reportEvents(): bool { return (_.raw & KITTY_REPORT_EVENTS) != 0; }
    fn reportAlternates(): bool { return (_.raw & KITTY_REPORT_ALTERNATES) != 0; }
    fn reportAllKeys(): bool { return (_.raw & KITTY_REPORT_ALL_KEYS) != 0; }
    fn reportText(): bool { return (_.raw & KITTY_REPORT_TEXT) != 0; }
    fn isActive(): bool { return _.raw != 0; }
    fn eql(other: KittyFlags): bool { return _.raw == other.raw; }
}

/// Input encoder configuration snapshot derived from VT modes.
pub struct KeyEncodeConfig {
    app_cursor: bool = false,
    app_keypad: bool = false,
    newline_mode: bool = false,
    kitty_flags: KittyFlags = KittyFlags{},
    modify_other_keys: ModifyOtherKeys = ModifyOtherKeys.Off,
    option_as_alt: OptionAsAlt = OptionAsAlt.Both,
}

// ============================================================================
// Multi-Click Tracker, InputTracker & HostEvent Translation
// ============================================================================

pub enum ClickKind: u8 {
    Single = 1,
    Double = 2,
    Triple = 3,
}

/// Pure multi-click detector over monotonic nanoseconds (400 ms window, 4 pt radius).
pub struct ClickTracker {
    has_last: bool = false,
    last_button: MouseButton = MouseButton.None,
    last_x: f32 = 0.0,
    last_y: f32 = 0.0,
    last_ns: u64 = 0,
    count: u8 = 0,

    static fn init(): ClickTracker { return ClickTracker{}; }

    fn record(*_, button: MouseButton, x_pt: f32, y_pt: f32, now_ns: u64): ClickKind {
        const coords_ok = isFiniteF32(x_pt) && isFiniteF32(y_pt);
        const same_button = _.has_last && _.last_button == button;
        const in_time = now_ns >= _.last_ns && (now_ns - _.last_ns) <= CLICK_WINDOW_NS;
        let in_radius = false;
        if (same_button && coords_ok && isFiniteF32(_.last_x) && isFiniteF32(_.last_y)) {
            const dx = x_pt - _.last_x;
            const dy = y_pt - _.last_y;
            in_radius = (dx * dx + dy * dy) <= CLICK_RADIUS_SQ;
        }
        const next_count: u8 = if (same_button && in_time && in_radius) (
            if (_.count == 1) 2 else if (_.count == 2) 3 else 1
        ) else 1;
        _.has_last = coords_ok;
        _.last_button = button;
        _.last_x = x_pt;
        _.last_y = y_pt;
        _.last_ns = now_ns;
        _.count = next_count;
        if (next_count == 2) return ClickKind.Double;
        if (next_count == 3) return ClickKind.Triple;
        return ClickKind.Single;
    }
}

struct ActiveKeySlot {
    host_a: i32 = 0,
    host_b: i32 = 0,
    scalar: u32 = 0,
    used: bool = false,
}

/// Per-pane gesture state paired with `translateHostEvent`.
pub struct InputTracker {
    clicks: ClickTracker = ClickTracker{},
    scroll_accum_y: f32 = 0.0,
    discrete_scroll_accum_y: f32 = 0.0,
    tracked_mods: u32 = 0,
    active_keys: [8]ActiveKeySlot = [ActiveKeySlot{}; 8],
    pending_press_a: i32 = 0,
    pending_press_b: i32 = 0,
    has_pending_press: bool = false,

    static fn init(): InputTracker { return InputTracker{}; }

    fn clearActiveKeys(*_) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.active_keys[i] = ActiveKeySlot{};
        }
        _.pending_press_a = 0;
        _.pending_press_b = 0;
        _.has_pending_press = false;
    }

    fn removeActiveSlot(*_, idx: usize): u32 {
        const scalar = _.active_keys[idx].scalar;
        let i = idx;
        while (i + 1 < 8) : (i += 1) {
            _.active_keys[i] = _.active_keys[i + 1];
        }
        _.active_keys[7] = ActiveKeySlot{};
        return scalar;
    }

    fn recordActiveKey(*_, host_a: i32, host_b: i32, scalar: u32) {
        const is_keyed = host_a > 0;
        let i: usize = 0;
        while (i < 8) {
            const slot = _.active_keys[i];
            if (!slot.used) break;
            const same_key = if (is_keyed) (
                slot.host_a == host_a && (host_b == 0 || slot.host_b == 0 || slot.host_b == host_b)
            ) else (
                slot.host_a == 0 && slot.scalar == scalar
            );
            if (same_key) {
                * = _.removeActiveSlot(i);
                continue;
            }
            i += 1;
        }
        let count: usize = 0;
        while (count < 8 && _.active_keys[count].used) : (count += 1) {}
        if (count >= 8) {
            * = _.removeActiveSlot(0);
            count = 7;
        }
        _.active_keys[count] = ActiveKeySlot{ host_a: host_a, host_b: host_b, scalar: scalar, used: true };
    }

    fn takeActiveScalar(*_, host_a: i32, host_b: i32): u32? {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            const slot = _.active_keys[i];
            if (!slot.used) break;
            if (slot.host_a > 0 && slot.host_a == host_a && (host_b == 0 || slot.host_b == 0 || slot.host_b == host_b)) {
                return _.removeActiveSlot(i);
            }
        }
        if (host_b != 0) {
            let j: usize = 0;
            while (j < 8) : (j += 1) {
                const slot = _.active_keys[j];
                if (!slot.used) break;
                if (slot.host_a > 0 && slot.host_b == host_b) {
                    return _.removeActiveSlot(j);
                }
            }
        }
        if (_.has_pending_press && _.pending_press_a == host_a
            && (host_b == 0 || _.pending_press_b == 0 || _.pending_press_b == host_b)) {
            _.has_pending_press = false;
            _.pending_press_a = 0;
            _.pending_press_b = 0;
            return null;
        }
        if (host_a > 0) {
            const want = asciiLowerU32(host_a as u32);
            let k: usize = 0;
            while (k < 8) : (k += 1) {
                const slot = _.active_keys[k];
                if (!slot.used) break;
                if (slot.host_a == 0 && asciiLowerU32(slot.scalar) == want) {
                    return _.removeActiveSlot(k);
                }
            }
        }
        let last_unkeyed: usize? = null;
        let m: usize = 0;
        while (m < 8) : (m += 1) {
            const slot = _.active_keys[m];
            if (!slot.used) break;
            if (slot.host_a == 0) last_unkeyed = m;
        }
        if (idx := last_unkeyed) {
            return _.removeActiveSlot(idx);
        }
        return null;
    }
}

fn asciiLowerU32(cp: u32): u32 {
    return if (cp >= 65 && cp <= 90) (cp + 32) else cp;
}

pub enum PaneInputTag: u8 {
    Key = 0,
    Mouse = 1,
    Scroll = 2,
    Focus = 3,
    Preedit = 4,
    Commit = 5,
    PointerMove = 6,
    PointerDown = 7,
    PointerUp = 8,
    Resize = 9,
    Paste = 10,
    Copy = 11,
    OpenFind = 12,
    CloseOverlay = 13,
    JumpPrompt = 14,
}

/// Typed input event consumed by `PaneState.handleInput`.
pub struct PaneInput {
    tag: PaneInputTag = PaneInputTag.Copy,
    key_ev: KeyEvent = KeyEvent{},
    mouse_ev: MouseEvent = MouseEvent{},
    delta_lines: i64 = 0,
    mods: KeyMods = KeyMods{},
    col: u64 = 0,
    row: u64 = 0,
    x_pt: f32 = 0.0,
    y_pt: f32 = 0.0,
    button: MouseButton = MouseButton.Left,
    clicks: ClickKind = ClickKind.Single,
    focused: bool = false,
    composed: bool = false,
    repeat: bool = false,
    cursor: u64 = 0,
    text: OwnedBytes,

    static fn simple(alloc: std.mem.Allocator, tag: PaneInputTag): PaneInput {
        return PaneInput{ tag: tag, text: OwnedBytes.init(alloc) };
    }

    static fn key(alloc: std.mem.Allocator, ev: KeyEvent): PaneInput {
        return PaneInput{ tag: PaneInputTag.Key, key_ev: ev, text: OwnedBytes.init(alloc) };
    }

    static fn focus(alloc: std.mem.Allocator, focused: bool): PaneInput {
        return PaneInput{ tag: PaneInputTag.Focus, focused: focused, text: OwnedBytes.init(alloc) };
    }

    static fn resize(alloc: std.mem.Allocator, width_pt: f32, height_pt: f32): PaneInput {
        return PaneInput{ tag: PaneInputTag.Resize, x_pt: width_pt, y_pt: height_pt, text: OwnedBytes.init(alloc) };
    }

    static fn paste(alloc: std.mem.Allocator, payload: []const u8): PaneInput ! RaiiColError {
        return PaneInput{ tag: PaneInputTag.Paste, text: OwnedBytes.fromSlice(alloc, payload)? };
    }

    static fn jumpPrompt(alloc: std.mem.Allocator, dir: i64): PaneInput {
        return PaneInput{ tag: PaneInputTag.JumpPrompt, delta_lines: dir, text: OwnedBytes.init(alloc) };
    }

    ~init() {
        _.text.~init();
    }
}

/// Converts `HostEvent.mods` low bits for an explicit `platform`.
pub fn modsFromHostFor(bits: u32, platform: HostPlatform): KeyMods {
    const bit1 = (bits & HOST_MOD_CMD) != 0;
    const bit8 = (bits & HOST_MOD_CTRL) != 0;
    const is_mac = platform == HostPlatform.MacOs;
    return KeyMods{
        shift: (bits & HOST_MOD_SHIFT) != 0,
        alt: (bits & HOST_MOD_OPT) != 0,
        ctrl: if (is_mac) bit8 else bit1,
        super_key: if (is_mac) bit1 else bit8,
        caps_lock: false,
        num_lock: false,
        alt_side: AltSide.Either,
    };
}

pub fn modsFromHost(bits: u32): KeyMods {
    return modsFromHostFor(bits, HostPlatform.current());
}

fn isNamedHostKey(code: i32): bool {
    return code == HOST_KEY_TAB || code == HOST_KEY_ENTER || code == 10
        || code == HOST_KEY_ESCAPE || code == HOST_KEY_SPACE
        || code == HOST_KEY_BACKSPACE || code == 8
        || code == HOST_KEY_UP || code == HOST_KEY_DOWN
        || code == HOST_KEY_LEFT || code == HOST_KEY_RIGHT
        || code == HOST_KEY_INSERT || code == HOST_KEY_DELETE
        || code == HOST_KEY_HOME || code == HOST_KEY_END
        || code == HOST_KEY_PAGE_UP || code == HOST_KEY_PAGE_DOWN
        || (code >= HOST_KEY_F1 && code <= HOST_KEY_F12);
}

/// Translates a `HostEvent.a` key code into a `TermKey`.
pub fn keyFromHost(code: i32, mods: KeyMods): TermKey? {
    if (code <= 0) return null;
    if (code == HOST_KEY_TAB) return TermKey.named(KeyKind.Tab);
    if (code == HOST_KEY_ENTER) return TermKey.named(KeyKind.Enter);
    if (code == 10) return if (mods.ctrl) TermKey.charKey(106) else TermKey.named(KeyKind.Enter);
    if (code == HOST_KEY_ESCAPE) return TermKey.named(KeyKind.Escape);
    if (code == HOST_KEY_SPACE) return TermKey.charKey(32);
    if (code == HOST_KEY_BACKSPACE || code == 8) return TermKey.named(KeyKind.Backspace);
    if (code == HOST_KEY_UP) return TermKey.named(KeyKind.Up);
    if (code == HOST_KEY_DOWN) return TermKey.named(KeyKind.Down);
    if (code == HOST_KEY_LEFT) return TermKey.named(KeyKind.Left);
    if (code == HOST_KEY_RIGHT) return TermKey.named(KeyKind.Right);
    if (code == HOST_KEY_INSERT) return TermKey.named(KeyKind.Insert);
    if (code == HOST_KEY_DELETE) return TermKey.named(KeyKind.Delete);
    if (code == HOST_KEY_HOME) return TermKey.named(KeyKind.Home);
    if (code == HOST_KEY_END) return TermKey.named(KeyKind.End);
    if (code == HOST_KEY_PAGE_UP) return TermKey.named(KeyKind.PageUp);
    if (code == HOST_KEY_PAGE_DOWN) return TermKey.named(KeyKind.PageDown);
    if (code >= HOST_KEY_F1 && code <= HOST_KEY_F12) {
        return TermKey.fnKey(((code - HOST_KEY_F1) + 1) as u8);
    }
    if (mods.ctrl && code >= 1 && code <= 26) {
        return TermKey.charKey((code + 96) as u32);
    }
    if (code >= 32 && (code < 0xF700 || code > 0xF8FF) && code <= 0x10FFFF) {
        if (code >= 0xD800 && code <= 0xDFFF) return null;
        return TermKey.charKey(code as u32);
    }
    return null;
}

fn isAsciiLetterCode(code: i32, lower: i32): bool {
    return code == lower || code == (lower - 32);
}

pub struct InputContext {
    overlay_open: bool = false,
    has_selection: bool = false,
    platform: HostPlatform = HostPlatform.Other,
}

/// Recognizes pane-level keyboard shortcuts before terminal key encoding.
pub fn shortcutFromHost(alloc: std.mem.Allocator, code: i32, mods: KeyMods, context: InputContext): PaneInput? {
    if (context.overlay_open && code == HOST_KEY_ESCAPE && !mods.ctrl && !mods.alt && !mods.super_key) {
        return PaneInput.simple(alloc, PaneInputTag.CloseOverlay);
    }
    const ctrl_shift = mods.ctrl && mods.shift && !mods.super_key && !mods.alt;
    if (context.platform == HostPlatform.MacOs) {
        const cmd_only = mods.super_key && !mods.shift && !mods.ctrl && !mods.alt;
        if ((cmd_only || ctrl_shift) && isAsciiLetterCode(code, 102)) {
            return PaneInput.simple(alloc, PaneInputTag.OpenFind);
        }
        if (cmd_only && isAsciiLetterCode(code, 99)) {
            return PaneInput.simple(alloc, PaneInputTag.Copy);
        }
        if (ctrl_shift && context.has_selection && isAsciiLetterCode(code, 99)) {
            return PaneInput.simple(alloc, PaneInputTag.Copy);
        }
        if ((cmd_only || ctrl_shift) && isAsciiLetterCode(code, 118)) {
            return PaneInput.simple(alloc, PaneInputTag.Paste);
        }
        if (cmd_only && code == HOST_KEY_UP) return PaneInput.jumpPrompt(alloc, -1);
        if (cmd_only && code == HOST_KEY_DOWN) return PaneInput.jumpPrompt(alloc, 1);
        return null;
    }
    if (!ctrl_shift) return null;
    if (isAsciiLetterCode(code, 102)) return PaneInput.simple(alloc, PaneInputTag.OpenFind);
    if (isAsciiLetterCode(code, 99)) return PaneInput.simple(alloc, PaneInputTag.Copy);
    if (isAsciiLetterCode(code, 118)) return PaneInput.simple(alloc, PaneInputTag.Paste);
    if (code == HOST_KEY_UP) return PaneInput.jumpPrompt(alloc, -1);
    if (code == HOST_KEY_DOWN) return PaneInput.jumpPrompt(alloc, 1);
    return null;
}

fn accumScroll(delta: f32, accum_y: *f32): i64 {
    if (!isFiniteF32(accum_y.*)) accum_y.* = 0.0;
    if (isFiniteF32(delta)) {
        const next = accum_y.* + delta;
        accum_y.* = if (isFiniteF32(next)) next else 0.0;
    }
    const limit: f32 = MAX_SCROLL_LINES as f32;
    if (!isFiniteF32(accum_y.*)) {
        accum_y.* = 0.0;
        return 0;
    }
    if (accum_y.* >= limit) { accum_y.* = 0.0; return MAX_SCROLL_LINES; }
    if (accum_y.* <= -limit) { accum_y.* = 0.0; return -MAX_SCROLL_LINES; }
    if (accum_y.* >= 1.0 || accum_y.* <= -1.0) {
        const trunc_v = @trunc(accum_y.*);
        accum_y.* = accum_y.* - trunc_v;
        return trunc_v as i64;
    }
    return 0;
}

fn computeScrollLines(raw_b: i32, mods: u32, cell_h: f32, tracker: *InputTracker): i64 {
    if (wheelPrecise(mods)) {
        const phase = wheelPhase(mods);
        if (phase == ScrollPhase.Began || !isFiniteF32(tracker.scroll_accum_y)) {
            tracker.scroll_accum_y = 0.0;
        }
        let delta: f32 = 0.0;
        if (raw_b != 0) {
            const dy_pt: f32 = (raw_b as f32) / 16.0;
            const step: f32 = if (isFiniteF32(cell_h) && cell_h >= 1.0) cell_h else DEFAULT_CELL_H;
            delta = dy_pt / step;
        }
        const whole = accumScroll(delta, *tracker.scroll_accum_y);
        if (phase == ScrollPhase.Ended || phase == ScrollPhase.Cancelled) {
            tracker.scroll_accum_y = 0.0;
        }
        return whole;
    }
    if (raw_b == 0) return 0;
    const dy_pt: f32 = (raw_b as f32) / 16.0;
    const raw_lines: f32 = (dy_pt / DISCRETE_WHEEL_PT) * DISCRETE_LINES_PER_STEP;
    return accumScroll(raw_lines, *tracker.discrete_scroll_accum_y);
}

fn mouseButtonFromHost(mods: u32): MouseButton {
    switch (buttonFromMods(mods)) {
        .Right => return MouseButton.Right,
        .Middle => return MouseButton.Middle,
        .Left => return MouseButton.Left,
    }
}

/// Translates one cross-platform `HostEvent` into a typed `PaneInput`, or `null`.
pub fn translateHostEvent(
    alloc: std.mem.Allocator,
    ev: HostEvent,
    metrics: CellMetrics,
    size: GridSize,
    pointer_x_pt: f32,
    pointer_y_pt: f32,
    context: InputContext,
    ime_text: []const u8,
    tracker: *InputTracker,
): (PaneInput?) ! RaiiColError {
    if (ev.kind == EV_RESIZE) {
        return PaneInput.resize(alloc, clampNonnegF32((ev.a as f32) / 16.0), clampNonnegF32((ev.b as f32) / 16.0));
    }
    if (ev.kind == EV_FOCUS) return PaneInput.focus(alloc, true);
    if (ev.kind == EV_BLUR) {
        tracker.tracked_mods = 0;
        tracker.clearActiveKeys();
        return PaneInput.focus(alloc, false);
    }
    if (ev.kind == EV_MODS) {
        tracker.tracked_mods = ev.mods & HOST_MOD_MASK;
        return null;
    }
    if (ev.kind == EV_MOVE) {
        const x_pt: f32 = (ev.a as f32) / 16.0;
        const y_pt: f32 = (ev.b as f32) / 16.0;
        const cell = metrics.hitCell(x_pt, y_pt, size);
        return PaneInput{
            tag: PaneInputTag.PointerMove,
            col: cell.col,
            row: cell.row,
            x_pt: x_pt,
            y_pt: y_pt,
            mods: modsFromHostFor(ev.mods | tracker.tracked_mods, context.platform),
            text: OwnedBytes.init(alloc),
        };
    }
    if (ev.kind == EV_DOWN) {
        const x_pt: f32 = (ev.a as f32) / 16.0;
        const y_pt: f32 = (ev.b as f32) / 16.0;
        const cell = metrics.hitCell(x_pt, y_pt, size);
        const btn = mouseButtonFromHost(ev.mods);
        const clk = tracker.clicks.record(btn, x_pt, y_pt, ev.t_ns);
        return PaneInput{
            tag: PaneInputTag.PointerDown,
            button: btn,
            col: cell.col,
            row: cell.row,
            x_pt: x_pt,
            y_pt: y_pt,
            clicks: clk,
            mods: modsFromHostFor(ev.mods | tracker.tracked_mods, context.platform),
            text: OwnedBytes.init(alloc),
        };
    }
    if (ev.kind == EV_UP) {
        const x_pt: f32 = (ev.a as f32) / 16.0;
        const y_pt: f32 = (ev.b as f32) / 16.0;
        const cell = metrics.hitCell(x_pt, y_pt, size);
        return PaneInput{
            tag: PaneInputTag.PointerUp,
            button: mouseButtonFromHost(ev.mods),
            col: cell.col,
            row: cell.row,
            x_pt: x_pt,
            y_pt: y_pt,
            mods: modsFromHostFor(ev.mods | tracker.tracked_mods, context.platform),
            text: OwnedBytes.init(alloc),
        };
    }
    if (ev.kind == EV_SCROLL) {
        const delta_lines = computeScrollLines(ev.b, ev.mods, metrics.cell_h, tracker);
        if (delta_lines == 0) return null;
        const cell = metrics.hitCell(pointer_x_pt, pointer_y_pt, size);
        return PaneInput{
            tag: PaneInputTag.Scroll,
            delta_lines: delta_lines,
            mods: modsFromHostFor(ev.mods | tracker.tracked_mods, context.platform),
            col: cell.col,
            row: cell.row,
            x_pt: pointer_x_pt,
            y_pt: pointer_y_pt,
            text: OwnedBytes.init(alloc),
        };
    }
    if (ev.kind == EV_KEY) {
        const mods = modsFromHostFor(ev.mods, context.platform);
        const is_repeat = (ev.mods & MOD_REPEAT) != 0;
        const action = if (is_repeat) KeyAction.Repeat else KeyAction.Press;
        const is_named = isNamedHostKey(ev.a);
        if (sc := shortcutFromHost(alloc, ev.a, mods, context)) {
            if (!(is_repeat && sc.tag == PaneInputTag.CloseOverlay)) {
                tracker.has_pending_press = false;
                if (!is_named && ev.a > 0) {
                    if (k := keyFromHost(ev.a, mods)) {
                        if (k.kind == KeyKind.Char) tracker.recordActiveKey(ev.a, ev.b, k.codepoint);
                    }
                }
                return sc;
            }
            let drop_sc = move sc;
            drop_sc.~init();
        }
        const has_chord_mod = mods.ctrl || mods.alt || mods.super_key;
        if (!is_named && !has_chord_mod) {
            if (ev.a > 0) {
                tracker.pending_press_a = ev.a;
                tracker.pending_press_b = ev.b;
                tracker.has_pending_press = true;
            }
            return null;
        }
        tracker.has_pending_press = false;
        const k = keyFromHost(ev.a, mods) ?? return null;
        if (!is_named && k.kind == KeyKind.Char && ev.a > 0) {
            tracker.recordActiveKey(ev.a, ev.b, k.codepoint);
        }
        const txt: []const u8 = if (ev.a == HOST_KEY_SPACE && !has_chord_mod) " " else &.{};
        return PaneInput.key(alloc, KeyEvent.init(k, mods, action, txt));
    }
    if (ev.kind == EV_KEY_UP) {
        const mods = modsFromHostFor(ev.mods, context.platform);
        const raw_opt = keyFromHost(ev.a, mods);
        if (raw_opt == null) {
            if (tracker.has_pending_press && tracker.pending_press_a == ev.a) {
                tracker.has_pending_press = false;
            }
            return null;
        }
        const raw_key = raw_opt.?;
        let final_key = raw_key;
        if (!isNamedHostKey(ev.a) && raw_key.kind == KeyKind.Char) {
            if (paired := tracker.takeActiveScalar(ev.a, ev.b)) {
                final_key = TermKey.charKey(paired);
            }
        }
        return PaneInput.key(alloc, KeyEvent.init(final_key, mods, KeyAction.Release, &.{}));
    }
    if (ev.kind == EV_TEXT) {
        if (ev.b < 32 || ev.b == 127 || (ev.b >= 0xD800 && ev.b <= 0xDFFF)
            || (ev.b >= 0xF700 && ev.b <= 0xF8FF) || ev.b > 0x10FFFF) {
            return null;
        }
        const mods = modsFromHostFor(ev.mods, context.platform);
        const action = if ((ev.mods & MOD_REPEAT) != 0) KeyAction.Repeat else KeyAction.Press;
        const cp: u32 = ev.b as u32;
        if (ev.a > 0 && !isNamedHostKey(ev.a)) {
            const hb = if (tracker.has_pending_press && tracker.pending_press_a == ev.a) tracker.pending_press_b else 0;
            tracker.has_pending_press = false;
            tracker.recordActiveKey(ev.a, hb, cp);
        } else if (tracker.has_pending_press) {
            const ha = tracker.pending_press_a;
            const hb = tracker.pending_press_b;
            tracker.has_pending_press = false;
            tracker.recordActiveKey(ha, hb, cp);
        } else {
            tracker.recordActiveKey(0, 0, cp);
        }
        let u8_buf: [4]u8 = [0; 4];
        const u8_len = encodeUtf8(cp, u8_buf[0..4]) catch 0;
        return PaneInput.key(alloc, KeyEvent.init(TermKey.charKey(cp), mods, action, u8_buf[0..u8_len]));
    }
    if (ev.kind == EV_PREEDIT) {
        if (ev.mods == 0 || ime_text.len == 0) {
            return PaneInput{ tag: PaneInputTag.Preedit, cursor: 0, text: OwnedBytes.init(alloc) };
        }
        const cur: u64 = if (ev.b > 0) (ev.b as u64) else if (ev.a > 0) (ev.a as u64) else 0;
        return PaneInput{ tag: PaneInputTag.Preedit, cursor: cur, text: OwnedBytes.fromSlice(alloc, ime_text)? };
    }
    if (ev.kind == EV_COMMIT) {
        const composed = (ev.mods & COMMIT_COMPOSED) != 0;
        const repeat = !composed && (ev.mods & MOD_REPEAT) != 0;
        return PaneInput{ tag: PaneInputTag.Commit, composed: composed, repeat: repeat, text: OwnedBytes.fromSlice(alloc, ime_text)? };
    }
    return null;
}

// ============================================================================
// Wire Encoders: Kitty Keyboard (CSI u), Xterm, Application Cursor, Mouse,
// Bracketed Paste, Focus Reporting, Color Scheme & In-Band Resize
// ============================================================================

fn kittyCodeForKey(k: TermKey): u32 {
    switch (k.kind) {
        .Char => return k.codepoint,
        .Tab => return KEY_TAB,
        .Enter => return KEY_ENTER,
        .Escape => return KEY_ESCAPE,
        .Backspace => return KEY_BACKSPACE,
        .Insert => return KEY_INSERT,
        .Delete => return KEY_DELETE,
        .Left => return KEY_LEFT,
        .Right => return KEY_RIGHT,
        .Up => return KEY_UP,
        .Down => return KEY_DOWN,
        .PageUp => return KEY_PAGE_UP,
        .PageDown => return KEY_PAGE_DOWN,
        .Home => return KEY_HOME,
        .End => return KEY_END,
        .FnKey => return KEY_F1 + ((if (k.fn_num > 0) (k.fn_num - 1) else 0) as u32),
    }
}

fn altApplies(mods: KeyMods, opt_as_alt: OptionAsAlt): bool {
    if (!mods.alt) return false;
    switch (opt_as_alt) {
        .None => return false,
        .Both => return true,
        .Left => return mods.alt_side != AltSide.Right,
        .Right => return mods.alt_side != AltSide.Left,
    }
}

fn shouldUseKitty(ev: KeyEvent, cfg: KeyEncodeConfig): bool {
    const kf = cfg.kitty_flags;
    if (!kf.isActive()) return false;
    if (ev.action == KeyAction.Release) return kf.reportEvents();
    if (kf.reportAllKeys()) return true;
    if (ev.action == KeyAction.Repeat && kf.reportEvents()) return true;
    if (kf.disambiguate()) {
        if (ev.key.kind == KeyKind.Escape) return true;
        if (ev.mods.ctrl || ev.mods.alt || ev.mods.super_key) return true;
        if (ev.mods.shift && (ev.key.kind == KeyKind.Tab || ev.key.kind == KeyKind.Enter || ev.key.kind == KeyKind.Backspace)) {
            return true;
        }
    }
    return false;
}

fn encodeKittyKey(ev: KeyEvent, cfg: KeyEncodeConfig, out: *OwnedBytes): void ! RaiiColError {
    const kf = cfg.kitty_flags;
    if (ev.action == KeyAction.Release && !kf.reportEvents()) return;
    const code = kittyCodeForKey(ev.key);
    out.appendSlice("\x1b[")?;
    out.appendFmt("{d}", .{code})?;
    if (kf.reportAlternates()) {
        if (sk := ev.shifted_key) {
            out.appendFmt(":{d}", .{sk})?;
            if (bk := ev.base_layout_key) {
                out.appendFmt(":{d}", .{bk})?;
            }
        } else if (bk := ev.base_layout_key) {
            out.appendFmt("::{d}", .{bk})?;
        }
    }
    const mod_p = ev.mods.kittyParam();
    const need_event = kf.reportEvents() && ev.action != KeyAction.Press;
    const txt = ev.textSlice();
    const need_text = kf.reportText() && txt.len > 0 && ev.action != KeyAction.Release;
    if (mod_p > 1 || need_event || need_text) {
        out.appendFmt(";{d}", .{mod_p})?;
        if (need_event) {
            const et: u8 = if (ev.action == KeyAction.Repeat) 2 else 3;
            out.appendFmt(":{d}", .{et})?;
        }
    }
    if (need_text) {
        out.appendByte(59)?;
        let first = true;
        let i: usize = 0;
        while (i < txt.len) {
            const b = txt[i];
            const cp: u32 = b as u32;
            if (b < 0x80) {
                if (!first) out.appendByte(58)?;
                out.appendFmt("{d}", .{cp})?;
                first = false;
                i += 1;
            } else {
                const len_seq = std.unicode.utf8ByteSequenceLength(b) catch 1;
                if (i + len_seq <= txt.len) {
                    const dec_cp = std.unicode.utf8Decode(txt[i..i + len_seq]) catch 0xFFFD;
                    if (!first) out.appendByte(58)?;
                    out.appendFmt("{d}", .{dec_cp})?;
                    first = false;
                    i += len_seq;
                } else {
                    break;
                }
            }
        }
    }
    out.appendByte(117)?; // 'u'
}

fn encodeCsiTilde(num: u32, mods: KeyMods, out: *OwnedBytes): void ! RaiiColError {
    const mp = mods.xtermParam();
    if (mp > 1) {
        out.appendFmt("\x1b[{d};{d}~", .{ num, mp })?;
    } else {
        out.appendFmt("\x1b[{d}~", .{num})?;
    }
}

fn encodeCsiDir(final_ch: u8, mods: KeyMods, app_cursor: bool, out: *OwnedBytes): void ! RaiiColError {
    const mp = mods.xtermParam();
    if (mp > 1) {
        out.appendFmt("\x1b[1;{d}{c}", .{ mp, final_ch })?;
    } else if (app_cursor) {
        out.appendSlice("\x1bO")?;
        out.appendByte(final_ch)?;
    } else {
        out.appendSlice("\x1b[")?;
        out.appendByte(final_ch)?;
    }
}

/// Encodes a `KeyEvent` according to active VT modes (Kitty CSI u, modifyOtherKeys,
/// DECCKM application cursor keys, legacy xterm modifiers, Ctrl C0, and Option-as-Alt).
pub fn encodeKeyEvent(ev: KeyEvent, cfg: KeyEncodeConfig, out: *OwnedBytes): void ! RaiiColError {
    if (shouldUseKitty(ev, cfg)) {
        encodeKittyKey(ev, cfg, out)?;
        return;
    }
    if (ev.action == KeyAction.Release) return;

    const mods = ev.mods;
    const use_alt = altApplies(mods, cfg.option_as_alt);

    switch (ev.key.kind) {
        .Up => { encodeCsiDir(65, mods, cfg.app_cursor, out)?; return; },
        .Down => { encodeCsiDir(66, mods, cfg.app_cursor, out)?; return; },
        .Right => { encodeCsiDir(67, mods, cfg.app_cursor, out)?; return; },
        .Left => { encodeCsiDir(68, mods, cfg.app_cursor, out)?; return; },
        .Home => { encodeCsiDir(72, mods, cfg.app_cursor, out)?; return; },
        .End => { encodeCsiDir(70, mods, cfg.app_cursor, out)?; return; },
        .Insert => { encodeCsiTilde(2, mods, out)?; return; },
        .Delete => { encodeCsiTilde(3, mods, out)?; return; },
        .PageUp => { encodeCsiTilde(5, mods, out)?; return; },
        .PageDown => { encodeCsiTilde(6, mods, out)?; return; },
        .Tab => {
            if (mods.shift && !mods.ctrl && !mods.alt) {
                out.appendSlice("\x1b[Z")?;
            } else if (cfg.modify_other_keys == ModifyOtherKeys.All && mods.hasAny()) {
                out.appendFmt("\x1b[27;{d};9~", .{mods.xtermParam()})?;
            } else {
                if (use_alt) out.appendByte(0x1B)?;
                out.appendByte(9)?;
            }
            return;
        },
        .Enter => {
            if (cfg.modify_other_keys != ModifyOtherKeys.Off && (mods.shift || mods.ctrl)) {
                out.appendFmt("\x1b[27;{d};13~", .{mods.xtermParam()})?;
            } else {
                if (use_alt) out.appendByte(0x1B)?;
                if (cfg.newline_mode) out.appendSlice("\r\n")? else out.appendByte(13)?;
            }
            return;
        },
        .Escape => {
            if (use_alt) out.appendByte(0x1B)?;
            out.appendByte(0x1B)?;
            return;
        },
        .Backspace => {
            if (use_alt) out.appendByte(0x1B)?;
            if (mods.ctrl) out.appendByte(8)? else out.appendByte(127)?;
            return;
        },
        .FnKey => {
            const n = ev.key.fn_num;
            if (n >= 1 && n <= 4) {
                const fin: u8 = 79 + n; // P, Q, R, S
                const mp = mods.xtermParam();
                if (mp > 1) out.appendFmt("\x1b[1;{d}{c}", .{ mp, fin })?
                else {
                    out.appendSlice("\x1bO")?;
                    out.appendByte(fin)?;
                }
                return;
            }
            const tilde_code: u32 = switch (n) {
                5 => 15,
                6 => 17,
                7 => 18,
                8 => 19,
                9 => 20,
                10 => 21,
                11 => 23,
                12 => 24,
                else => 0,
            };
            if (tilde_code > 0) encodeCsiTilde(tilde_code, mods, out)?;
            return;
        },
        .Char => {
            const cp = ev.key.codepoint;
            if (cfg.modify_other_keys == ModifyOtherKeys.All && (mods.ctrl || mods.alt || mods.super_key)) {
                out.appendFmt("\x1b[27;{d};{d}~", .{ mods.xtermParam(), cp })?;
                return;
            }
            if (mods.ctrl) {
                if (use_alt) out.appendByte(0x1B)?;
                if (cp == 32 || cp == 64 || cp == 50) { out.appendByte(0)?; return; }
                if (cp >= 97 && cp <= 122) { out.appendByte((cp - 96) as u8)?; return; }
                if (cp >= 65 && cp <= 90) { out.appendByte((cp - 64) as u8)?; return; }
                if (cp == 91 || cp == 51) { out.appendByte(27)?; return; }
                if (cp == 92 || cp == 52) { out.appendByte(28)?; return; }
                if (cp == 93 || cp == 53) { out.appendByte(29)?; return; }
                if (cp == 94 || cp == 54) { out.appendByte(30)?; return; }
                if (cp == 95 || cp == 47 || cp == 55) { out.appendByte(31)?; return; }
                if (cp == 56) { out.appendByte(127)?; return; }
                if (cfg.modify_other_keys != ModifyOtherKeys.Off) {
                    out.appendFmt("\x1b[27;{d};{d}~", .{ mods.xtermParam(), cp })?;
                    return;
                }
            }
            if (use_alt) out.appendByte(0x1B)?;
            const txt = ev.textSlice();
            if (txt.len > 0) {
                out.appendSlice(txt)?;
            } else if (cp > 0 && cp <= 0x10FFFF) {
                let u8_buf: [4]u8 = [0; 4];
                const u8_len = encodeUtf8(cp, u8_buf[0..4]) catch 0;
                out.appendSlice(u8_buf[0..u8_len])?;
            }
        },
    }
}

fn mouseButtonCode(btn: MouseButton, is_release: bool, is_sgr: bool): u32? {
    if (is_release && !is_sgr) return 3;
    switch (btn) {
        .Left => return 0,
        .Middle => return 1,
        .Right => return 2,
        .None => return 3,
        .WheelUp => return 64,
        .WheelDown => return 65,
        .WheelLeft => return 66,
        .WheelRight => return 67,
    }
}

/// Encodes a `MouseEvent` according to active `tracking` (`?9/?1000/?1002/?1003`) and
/// `encoding` (Legacy, UTF-8 `?1005`, SGR `?1006`, URXVT `?1015`, SGR-Pixels `?1016`).
pub fn encodeMouseEvent(
    ev: MouseEvent,
    tracking: MouseTrackingMode,
    encoding: MouseEncoding,
    out: *OwnedBytes,
): bool ! RaiiColError {
    if (tracking == MouseTrackingMode.Off) return false;
    if (tracking == MouseTrackingMode.X10 && ev.kind != MouseEventKind.Press) return false;
    if (tracking == MouseTrackingMode.Normal && (ev.kind == MouseEventKind.Move || ev.kind == MouseEventKind.Drag)) {
        return false;
    }
    if (tracking == MouseTrackingMode.ButtonEvent && ev.kind == MouseEventKind.Move) return false;

    const is_sgr = encoding == MouseEncoding.Sgr || encoding == MouseEncoding.SgrPixels;
    const is_release = ev.kind == MouseEventKind.Release;
    const base = mouseButtonCode(ev.button, is_release, is_sgr) ?? return false;
    let cb: u32 = base;
    if (ev.kind == MouseEventKind.Move || ev.kind == MouseEventKind.Drag) {
        cb |= 32;
    }
    if (tracking != MouseTrackingMode.X10) {
        if (ev.mods.shift) cb |= 4;
        if (ev.mods.alt) cb |= 8;
        if (ev.mods.ctrl) cb |= 16;
    }

    const col1: u64 = ev.col + 1;
    const row1: u64 = ev.row + 1;

    if (encoding == MouseEncoding.Sgr) {
        const suffix: u8 = if (is_release) 109 else 77; // 'm' or 'M'
        out.appendFmt("\x1b[<{d};{d};{d}{c}", .{ cb, col1, row1, suffix })?;
        return true;
    }
    if (encoding == MouseEncoding.SgrPixels) {
        const suffix: u8 = if (is_release) 109 else 77;
        out.appendFmt("\x1b[<{d};{d};{d}{c}", .{ cb, ev.x_px, ev.y_px, suffix })?;
        return true;
    }
    if (encoding == MouseEncoding.Urxvt) {
        out.appendFmt("\x1b[{d};{d};{d}M", .{ cb + 32, col1, row1 })?;
        return true;
    }
    if (encoding == MouseEncoding.Utf8) {
        if (col1 > 2015 || row1 > 2015) return false;
        out.appendSlice("\x1b[M")?;
        out.appendByte((cb + 32) as u8)?;
        let u8_buf: [4]u8 = [0; 4];
        const l1 = encodeUtf8((col1 + 32) as u32, u8_buf[0..4]) catch return false;
        out.appendSlice(u8_buf[0..l1])?;
        const l2 = encodeUtf8((row1 + 32) as u32, u8_buf[0..4]) catch return false;
        out.appendSlice(u8_buf[0..l2])?;
        return true;
    }
    // Legacy X10/Normal encoding: coords clamped to 1..=223.
    if (col1 > 223 || row1 > 223) return false;
    out.appendSlice("\x1b[M")?;
    out.appendByte((cb + 32) as u8)?;
    out.appendByte((col1 + 32) as u8)?;
    out.appendByte((row1 + 32) as u8)?;
    return true;
}

/// Encodes clipboard paste bytes, wrapping with `\x1b[200~...\x1b[201~` when bracketed paste
/// (`?2004`) is active and stripping embedded `\x1b[201~` end markers to prevent escape injection.
pub fn encodeBracketedPaste(payload: []const u8, bracketed: bool, out: *OwnedBytes): void ! RaiiColError {
    if (!bracketed) {
        out.appendSlice(payload)?;
        return;
    }
    out.appendSlice("\x1b[200~")?;
    const end_seq = "\x1b[201~";
    let i: usize = 0;
    while (i < payload.len) {
        if (i + end_seq.len <= payload.len && std.mem.eql(u8, payload[i..i + end_seq.len], end_seq)) {
            i += end_seq.len;
            continue;
        }
        out.appendByte(payload[i])?;
        i += 1;
    }
    out.appendSlice("\x1b[201~")?;
}

/// Encodes DEC ?1004 focus-in (`\x1b[I`) or focus-out (`\x1b[O`).
pub fn encodeFocusEvent(focused: bool, out: *OwnedBytes): void ! RaiiColError {
    if (focused) out.appendSlice("\x1b[I")? else out.appendSlice("\x1b[O")?;
}

/// Encodes DEC ?2031 color-scheme report (`\x1b[?997;1n` dark, `\x1b[?997;2n` light).
pub fn encodeColorSchemeReport(is_dark: bool, out: *OwnedBytes): void ! RaiiColError {
    if (is_dark) out.appendSlice("\x1b[?997;1n")? else out.appendSlice("\x1b[?997;2n")?;
}

/// Encodes DEC ?2048 CSI 48 in-band resize notification.
pub fn encodeInBandResize(size: GridSize, pixels: PixelSize?, out: *OwnedBytes): void ! RaiiColError {
    const px_h: u32 = if (p := pixels) p.height else 0;
    const px_w: u32 = if (p := pixels) p.width else 0;
    out.appendFmt("\x1b[48;{d};{d};{d};{d}t", .{ size.rows, size.cols, px_h, px_w })?;
}
