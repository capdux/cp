// Origin: Ported from _ref/blood/pkg/ui/view.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Declarative View event types, input masks, drag gestures, key-chord bindings, field routes,
// engine-held SimpleFieldBook with transactional scope rollback, and control authority registry.

import std from "std";
import { ManagedVec, OwnedBytes, OwnedStr, RaiiColError } from "cap:col";
import {
    Id, NO_KEY, NO_NODE, Rect, clamp01, finiteRect, isFiniteF32, nonnegF32,
} from "../gpu/abi.cp";
import { Font, Sizing, StyleId } from "../style.cp";
import {
    EditKey, EditKeyKind, KeyIn, KeyKind, Mods, Selection, editKey, editKeyOn,
} from "../text/editCore.cp";
import {
    FieldAction, FieldChange, FieldOperation, GlyphStop, TextField,
} from "../field/textField.cp";

// --- Pointer Button, Drag Gestures & Input Event Model ---

/// Mouse button carried by `InputKind.Down` and `InputKind.Up`.
pub enum Button: u8 {
    Left = 0,
    Right = 1,
    Middle = 2,

    static fn fromBits(raw: u32): Button {
        if (raw == 1) return Button.Right;
        if (raw == 2) return Button.Middle;
        return Button.Left;
    }

    fn toBits(): u32 {
        return (@intFromEnum(_)) as u32;
    }
}

/// Bit shift for packing `Button` into `HostEvent.mods` bits 16..17.
pub const BUTTON_SHIFT: u5 = 16;
pub const BUTTON_MASK: u32 = 3;

/// Lifecycle stage of a pointer drag gesture delivered to `View.onDrag`.
pub enum DragKind: u8 {
    Start = 0,
    Move = 1,
    End = 2,
    Cancel = 3,
}

/// Snapshot of a pointer drag gesture passed to `View.onDrag`.
/// `rect` is the control's unclipped presented logical rect when the drag started.
pub struct DragEvent {
    kind: DragKind = DragKind.Start,
    x: f32 = 0.0,
    y: f32 = 0.0,
    start_x: f32 = 0.0,
    start_y: f32 = 0.0,
    dx: f32 = 0.0,
    dy: f32 = 0.0,
    rect: Rect = Rect{},

    static fn init(kind: DragKind, x: f32, y: f32, start_x: f32, start_y: f32, rect: Rect): DragEvent {
        return DragEvent{
            kind: kind,
            x: x,
            y: y,
            start_x: start_x,
            start_y: start_y,
            dx: x - start_x,
            dy: y - start_y,
            rect: rect,
        };
    }

    /// Horizontal pointer position normalized to `[0.0, 1.0]` across `rect.w`.
    fn ratioX(): f32 {
        if (isFiniteF32(_.rect.w) && _.rect.w > 0.0) {
            return clamp01((_.x - _.rect.x) / _.rect.w);
        }
        return 0.0;
    }

    /// Vertical pointer position normalized to `[0.0, 1.0]` across `rect.h`.
    fn ratioY(): f32 {
        if (isFiniteF32(_.rect.h) && _.rect.h > 0.0) {
            return clamp01((_.y - _.rect.y) / _.rect.h);
        }
        return 0.0;
    }

    fn eql(other: DragEvent): bool {
        return _.kind == other.kind && _.x == other.x && _.y == other.y
            && _.start_x == other.start_x && _.start_y == other.start_y
            && _.dx == other.dx && _.dy == other.dy && _.rect.eql(other.rect);
    }
}

/// Reply returned by `View.onInput` / `View.onInputMasked`.
pub enum ReplyTag: u8 {
    Send = 0,
    Take = 1,
    Pass = 2,
}

pub struct Reply<Msg> {
    tag: ReplyTag = ReplyTag.Pass,
    msg: Msg? = null,

    static fn send(msg: Msg): Reply<Msg> { return Reply<Msg>{ tag: ReplyTag.Send, msg: msg }; }
    static fn take(): Reply<Msg> { return Reply<Msg>{ tag: ReplyTag.Take, msg: null }; }
    static fn pass(): Reply<Msg> { return Reply<Msg>{ tag: ReplyTag.Pass, msg: null }; }
}

/// Discriminant for `InputKind` events delivered to `View.onInput`.
pub enum InputKindTag: u8 {
    Down = 0,
    Move = 1,
    Up = 2,
    Cancel = 3,
    Leave = 4,
    Wheel = 5,
    Key = 6,
    KeyUp = 7,
    Mods = 8,
    Text = 9,
    Composing = 10,
    Focus = 11,
    Blur = 12,
}

/// Input event payload delivered to `View.onInput` (POD-friendly with borrowed UTF-8 text slice).
pub struct InputKind {
    tag: InputKindTag = InputKindTag.Move,
    button: Button = Button.Left,
    clicks: u32 = 0,
    dx: f32 = 0.0,
    dy: f32 = 0.0,
    precise: bool = false,
    key: KeyIn = KeyIn{},
    repeat: bool = false,
    text: []const u8 = "",
    caret: usize = 0,

    static fn down(button: Button, clicks: u32): InputKind {
        return InputKind{ tag: InputKindTag.Down, button: button, clicks: clicks };
    }
    static fn moveEv(): InputKind { return InputKind{ tag: InputKindTag.Move }; }
    static fn up(button: Button): InputKind { return InputKind{ tag: InputKindTag.Up, button: button }; }
    static fn cancel(): InputKind { return InputKind{ tag: InputKindTag.Cancel }; }
    static fn leave(): InputKind { return InputKind{ tag: InputKindTag.Leave }; }
    static fn wheel(dx: f32, dy: f32, precise: bool): InputKind {
        return InputKind{ tag: InputKindTag.Wheel, dx: dx, dy: dy, precise: precise };
    }
    static fn keyDown(key: KeyIn, repeat: bool): InputKind {
        return InputKind{ tag: InputKindTag.Key, key: key, repeat: repeat };
    }
    static fn keyUp(key: KeyIn): InputKind { return InputKind{ tag: InputKindTag.KeyUp, key: key }; }
    static fn modsChanged(): InputKind { return InputKind{ tag: InputKindTag.Mods }; }
    static fn textInput(text: []const u8): InputKind { return InputKind{ tag: InputKindTag.Text, text: text }; }
    static fn composing(text: []const u8, caret: usize): InputKind {
        return InputKind{ tag: InputKindTag.Composing, text: text, caret: caret };
    }
    static fn focusGained(): InputKind { return InputKind{ tag: InputKindTag.Focus }; }
    static fn focusLost(): InputKind { return InputKind{ tag: InputKindTag.Blur }; }

    fn eql(other: InputKind): bool {
        return _.tag == other.tag && _.button == other.button && _.clicks == other.clicks
            && _.dx == other.dx && _.dy == other.dy && _.precise == other.precise
            && _.key.kind == other.key.kind && _.key.code == other.key.code
            && _.repeat == other.repeat && _.caret == other.caret
            && std.mem.eql(u8, _.text, other.text);
    }
}

/// Snapshot of one input event delivered to `View.onInput`.
/// `x` and `y` are in logical points relative to `rect` (unclipped presented rect).
pub struct InputEvent {
    kind: InputKind = InputKind{},
    x: f32 = 0.0,
    y: f32 = 0.0,
    rect: Rect = Rect{},
    mods: Mods = Mods{},
    time_ns: u64 = 0,

    fn eql(other: InputEvent): bool {
        return _.kind.eql(other.kind) && _.x == other.x && _.y == other.y
            && _.rect.eql(other.rect) && modsEql(_.mods, other.mods) && _.time_ns == other.time_ns;
    }
}

/// One `InputKind` event flag selectable in `InputMask`.
pub enum InputFlag: u4 {
    Down = 0,
    Move = 1,
    Up = 2,
    Cancel = 3,
    Leave = 4,
    Wheel = 5,
    Key = 6,
    KeyUp = 7,
    Mods = 8,
    Text = 9,
    Composing = 10,
    Focus = 11,
    Blur = 12,

    fn bit(): u16 {
        const shift: u4 = @intFromEnum(_);
        return (1 as u16) << shift;
    }
}

pub const INPUT_MASK_ALL_BITS: u16 = 0x1FFF;

/// 2-byte bitmask of `InputKind` events delivered to `View.onInputMasked`.
pub struct InputMask {
    raw: u16 = 0,

    static fn empty(): InputMask { return InputMask{ raw: 0 }; }
    static fn all(): InputMask { return InputMask{ raw: INPUT_MASK_ALL_BITS }; }
    static fn of(flag: InputFlag): InputMask { return InputMask{ raw: flag.bit() }; }

    static fn fromBits(raw_bits: u16): InputMask? {
        if ((raw_bits & (0xFFFF ^ INPUT_MASK_ALL_BITS)) != 0) return null;
        return InputMask{ raw: raw_bits };
    }

    static fn fromKind(kind: InputKind): InputMask {
        switch (kind.tag) {
            .Down => return InputMask.of(InputFlag.Down),
            .Move => return InputMask.of(InputFlag.Move),
            .Up => return InputMask.of(InputFlag.Up),
            .Cancel => return InputMask.of(InputFlag.Cancel),
            .Leave => return InputMask.of(InputFlag.Leave),
            .Wheel => return InputMask.of(InputFlag.Wheel),
            .Key => return InputMask.of(InputFlag.Key),
            .KeyUp => return InputMask.of(InputFlag.KeyUp),
            .Mods => return InputMask.of(InputFlag.Mods),
            .Text => return InputMask.of(InputFlag.Text),
            .Composing => return InputMask.of(InputFlag.Composing),
            .Focus => return InputMask.of(InputFlag.Focus),
            .Blur => return InputMask.of(InputFlag.Blur),
        }
    }

    /// Convenience mask covering `Down`, `Move`, `Up`, `Cancel`, and `Leave`.
    static fn pointer(): InputMask {
        return InputMask.of(InputFlag.Down)
            .with(InputFlag.Move)
            .with(InputFlag.Up)
            .with(InputFlag.Cancel)
            .with(InputFlag.Leave);
    }

    /// Convenience mask covering `Key`, `KeyUp`, and `Mods`.
    static fn keys(): InputMask {
        return InputMask.of(InputFlag.Key).with(InputFlag.KeyUp).with(InputFlag.Mods);
    }

    /// Convenience mask covering `Text` and `Composing`.
    static fn ime(): InputMask {
        return InputMask.of(InputFlag.Text).with(InputFlag.Composing);
    }

    /// Convenience mask covering `Focus` and `Blur`.
    static fn focusChange(): InputMask {
        return InputMask.of(InputFlag.Focus).with(InputFlag.Blur);
    }

    fn bits(): u16 { return _.raw; }
    fn isEmpty(): bool { return _.raw == 0; }
    fn with(flag: InputFlag): InputMask { return InputMask{ raw: _.raw | flag.bit() }; }
    fn without(flag: InputFlag): InputMask { return InputMask{ raw: _.raw & (INPUT_MASK_ALL_BITS ^ flag.bit()) }; }
    fn contains(flag: InputFlag): bool { return (_.raw & flag.bit()) != 0; }
    fn containsAll(other: InputMask): bool { return (_.raw & other.raw) == other.raw; }
    fn intersects(other: InputMask): bool { return (_.raw & other.raw) != 0; }
    fn unionMask(other: InputMask): InputMask { return InputMask{ raw: _.raw | other.raw }; }
    fn difference(other: InputMask): InputMask { return InputMask{ raw: _.raw & (INPUT_MASK_ALL_BITS ^ other.raw) }; }
    fn eql(other: InputMask): bool { return _.raw == other.raw; }
}

// --- Probe Request / Reply Payloads ---

pub const INPUT_REPLY_NONE: u8 = 0;
pub const INPUT_REPLY_SEND: u8 = 1;
pub const INPUT_REPLY_TAKE: u8 = 2;
pub const INPUT_REPLY_PASS: u8 = 3;
pub const INPUT_REPLY_MASKED: u8 = 4;

pub struct DragRequest {
    key: u64 = 0,
    event: DragEvent = DragEvent{},

    fn eql(other: DragRequest): bool { return _.key == other.key && _.event.eql(other.event); }
}

pub struct InputRequest {
    key: u64 = 0,
    event: InputEvent = InputEvent{},

    fn cloneReq(): InputRequest {
        return InputRequest{ key: _.key, event: _.event };
    }
}

/// Top-level scene input event fed to `Tape` and `HeadlessScene.input`.
pub enum SceneInputKind: u8 {
    Tick = 0,
    Resize = 1,
    Move = 2,
    Down = 3,
    Up = 4,
    Leave = 5,
    Cancel = 6,
    Wheel = 7,
    Key = 8,
    KeyUp = 9,
    Mods = 10,
    Text = 11,
    Composing = 12,
    Focus = 13,
    Blur = 14,
    Activate = 15,
    Quit = 16,
    Reopen = 17,
}

pub struct Input {
    kind: SceneInputKind = SceneInputKind.Tick,
    x: f32 = 0.0,
    y: f32 = 0.0,
    dx: f32 = 0.0,
    dy: f32 = 0.0,
    precise: bool = false,
    button: Button = Button.Left,
    key: KeyIn = KeyIn{},
    mods: Mods = Mods{},
    repeat: bool = false,
    text: []const u8 = "",
    caret: usize = 0,
    target: Id = NO_KEY,
    time_ns: u64 = 0,

    static fn tick(time_ns: u64): Input { return Input{ kind: SceneInputKind.Tick, time_ns: time_ns }; }
    static fn resize(w: f32, h: f32, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Resize, x: nonnegF32(w), y: nonnegF32(h), time_ns: time_ns };
    }
    static fn moveTo(x: f32, y: f32, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Move, x: x, y: y, time_ns: time_ns };
    }
    static fn down(x: f32, y: f32, button: Button, mods: Mods, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Down, x: x, y: y, button: button, mods: mods, time_ns: time_ns };
    }
    static fn up(x: f32, y: f32, button: Button, mods: Mods, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Up, x: x, y: y, button: button, mods: mods, time_ns: time_ns };
    }
    static fn leave(time_ns: u64): Input { return Input{ kind: SceneInputKind.Leave, time_ns: time_ns }; }
    static fn cancel(time_ns: u64): Input { return Input{ kind: SceneInputKind.Cancel, time_ns: time_ns }; }
    static fn wheel(x: f32, y: f32, dx: f32, dy: f32, precise: bool, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Wheel, x: x, y: y, dx: dx, dy: dy, precise: precise, time_ns: time_ns };
    }
    static fn keyPress(key: KeyIn, mods: Mods, repeat: bool, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Key, key: key, mods: mods, repeat: repeat, time_ns: time_ns };
    }
    static fn keyUp(key: KeyIn, mods: Mods, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.KeyUp, key: key, mods: mods, time_ns: time_ns };
    }
    static fn modsChange(mods: Mods, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Mods, mods: mods, time_ns: time_ns };
    }
    static fn textCommit(text: []const u8, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Text, text: text, time_ns: time_ns };
    }
    static fn compose(text: []const u8, caret: usize, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Composing, text: text, caret: caret, time_ns: time_ns };
    }
    static fn focusWindow(time_ns: u64): Input { return Input{ kind: SceneInputKind.Focus, time_ns: time_ns }; }
    static fn blurWindow(time_ns: u64): Input { return Input{ kind: SceneInputKind.Blur, time_ns: time_ns }; }
    static fn activate(target: Id, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Activate, target: target, time_ns: time_ns };
    }
    static fn quit(app_level: bool, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Quit, precise: app_level, time_ns: time_ns };
    }
    static fn reopen(has_visible: bool, time_ns: u64): Input {
        return Input{ kind: SceneInputKind.Reopen, precise: has_visible, time_ns: time_ns };
    }
}

// --- Key Hashing, Comparison & KeyBind Table ---

@inline pub fn keyInEql(a: KeyIn, b: KeyIn): bool {
    return a.kind == b.kind && a.code == b.code;
}

@inline pub fn modsEql(a: Mods, b: Mods): bool {
    return a.cmd == b.cmd && a.shift == b.shift && a.opt == b.opt && a.ctrl == b.ctrl;
}

@inline pub fn hashKeyIn(k: KeyIn): u64 {
    const tag: u64 = (@intFromEnum(k.kind)) as u64;
    return (tag << 32) | (k.code as u64);
}

@inline pub fn hashMods(m: Mods): u64 {
    let bits: u64 = 0;
    if (m.cmd) bits |= 1;
    if (m.shift) bits |= 2;
    if (m.opt) bits |= 4;
    if (m.ctrl) bits |= 8;
    return bits;
}

/// Key binding attached via `View.key` (window/scope shortcut) or `View.onKey` (focus-owned).
pub struct KeyBind {
    key: KeyIn = KeyIn{},
    mods: Mods = Mods{},
    msg: u32 = 0,
    id: Id = NO_KEY,
    scope: Id = NO_KEY,
    owner: Id = NO_KEY,

    fn isFocusOwned(): bool { return !_.owner.isNone(); }

    fn matches(k: KeyIn, m: Mods): bool {
        return keyInEql(_.key, k) && modsEql(_.mods, m);
    }

    fn eql(other: KeyBind): bool {
        return keyInEql(_.key, other.key) && modsEql(_.mods, other.mods)
            && _.msg == other.msg && _.id.eql(other.id)
            && _.scope.eql(other.scope) && _.owner.eql(other.owner);
    }
}

/// True when a focused editable single-line field claims `(key, mods)` ahead of `View.key`.
pub fn fieldClaimsKey(key: KeyIn, mods: Mods, has_selection: bool, mac: bool): bool {
    if (key.kind == KeyKind.Hotkey || key.kind == KeyKind.FnKey) return false;
    if (key.kind == KeyKind.Tab || key.kind == KeyKind.Enter || key.kind == KeyKind.Escape) return false;
    // Unmodified or shifted Space and printable Char are claimed for typing.
    if (!mods.cmd && !mods.opt && !mods.ctrl) {
        if (key.kind == KeyKind.Space || key.kind == KeyKind.Char) return true;
        if (key.kind == KeyKind.Backspace || key.kind == KeyKind.Delete) return true;
    }
    if (mac && (key.kind == KeyKind.Up || key.kind == KeyKind.Down)) return true;
    const ek = editKeyOn(key, mods, mac);
    switch (ek.kind) {
        .Pass => return false,
        .Copy, .Cut => return has_selection,
        .Move, .Delete, .SelectAll, .Paste, .Undo, .Redo => return true,
    }
}

// --- Control Authority Registry & Field Routing ---

pub enum FieldKind: u8 {
    SingleLine = 0,
    MultiLine = 1,
}

pub enum FieldInputOwner: u8 {
    Scene = 0,
    Platform = 1,
}

pub struct ControlOwner {
    key: u64 = 0,
    gen: u64 = 0,
}

pub struct ControlTarget {
    window: u64 = 1,
    owner: ControlOwner = ControlOwner{},
}

pub struct ControlRight {
    id: u64 = 0,
    target: ControlTarget = ControlTarget{},
    alive: bool = true,
}

/// Authority ledger tracking live mounted control generations for `SimpleFieldBook.syncOwners`.
pub struct ControlRegistry {
    rights: ManagedVec<ControlRight>,
    next_gen: u64 = 1,

    static fn init(alloc: std.mem.Allocator): ControlRegistry {
        return ControlRegistry{ rights: ManagedVec<ControlRight>.init(alloc), next_gen: 1 };
    }

    fn right(id: u64): ControlRight? {
        const s = _.rights.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].id == id && s[i].alive) return s[i];
        }
        return null;
    }

    fn mount(*_, window: u64, id: u64): u64 ! RaiiColError {
        let s = _.rights.asMutSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].id == id && s[i].target.window == window) {
                if (!s[i].alive) {
                    const g = _.next_gen;
                    _.next_gen +%= 1;
                    if (_.next_gen == 0) _.next_gen = 1;
                    s[i].target.owner.gen = g;
                    s[i].alive = true;
                }
                return s[i].target.owner.gen;
            }
        }
        const g = _.next_gen;
        _.next_gen +%= 1;
        if (_.next_gen == 0) _.next_gen = 1;
        _.rights.push(ControlRight{
            id: id,
            target: ControlTarget{ window: window, owner: ControlOwner{ key: id, gen: g } },
            alive: true,
        })?;
        return g;
    }

    fn retire(*_, window: u64, id: u64): bool {
        let s = _.rights.asMutSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].id == id && s[i].target.window == window && s[i].alive) {
                s[i].alive = false;
                return true;
            }
        }
        return false;
    }

    fn clear(*_) { _.rights.clearRetainingCapacity(); }
    fn deinit(*_) { _.rights.deinit(); }
    ~init() { _.deinit(); }
}

pub struct FieldRoute {
    target: ControlTarget = ControlTarget{},
    kind: FieldKind = FieldKind.SingleLine,
    text_rev: u64 = 0,
}

pub struct FieldBinding {
    node: u32 = 0,
    id: Id = NO_KEY,
    selection: Selection = Selection{},
    text_rev: u64 = 0,
    first_stop: u32 = 0,
    stop_count: u32 = 0,
    kind: FieldKind = FieldKind.SingleLine,
    value_len: u32 = 0,
    read_only: bool = false,
    input_owner: FieldInputOwner = FieldInputOwner.Scene,
    top_inset: f32 = 0.0,
    scroll_y: f32 = 0.0,
    swipe_dismiss: bool = false,
    follow_caret: bool = false,
    smooth_ime_step: bool = false,
}

pub struct FieldRequest {
    route: FieldRoute = FieldRoute{},
    change: FieldChange = FieldChange{},
}

/// Flat layout and styling descriptor passed to `View.field` and `View.textField`.
pub struct FieldSpec {
    w: Sizing = Sizing.Fill,
    h: Sizing = Sizing{ .Fixed = 34.0 },
    font: Font? = null,
    style: StyleId = StyleId{ raw: 0 },
    top_inset: f32 = 0.0,
    scroll_y: f32 = 0.0,
    swipe_dismiss: bool = false,
    follow_caret: bool = false,
    smooth_ime_step: bool = false,

    static fn defaultSpec(): FieldSpec { return FieldSpec{}; }
    fn withW(w: Sizing): FieldSpec { let s = _; s.w = w; return s; }
    fn withH(h: Sizing): FieldSpec { let s = _; s.h = h; return s; }
    fn withFont(font: Font): FieldSpec { let s = _; s.font = font; return s; }
    fn withStyle(style: StyleId): FieldSpec { let s = _; s.style = style; return s; }
}

// --- Single-Line Sanitization & Engine-Held `SimpleFieldBook` ---

/// Sanitizes UTF-8 `text` into single-line field content (replacing CR/LF with space).
pub fn fieldSingleLine(alloc: std.mem.Allocator, text: []const u8): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    out.reserve(text.len)?;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const b = text[i];
        if (b == 0x0D) {
            if (i + 1 < text.len && text[i + 1] == 0x0A) i += 1;
            out.appendByte(' ')?;
        } else if (b == 0x0A) {
            out.appendByte(' ')?;
        } else {
            out.appendByte(b)?;
        }
    }
    return out;
}

/// Saved `SimpleFieldBook` watermark taken when entering `View.scope`.
pub struct SimpleFieldScope {
    len: usize = 0,
    active: usize = 0,
    next: usize = 0,
    rb_len: usize = 0,
    rb_floor: usize = 0,
    armed: bool = true,
}

/// Pre-mutation snapshot of one `SimpleFieldEntry` saved before its first destructive edit.
pub struct SimpleFieldRollback {
    id: u64 = 0,
    value: OwnedBytes,
    selection: Selection = Selection{},
    rev: u64 = 0,
    read_only: bool = false,
    seen: u64 = 0,
    seen_order: usize = 0,
    owner_gen: u64 = 0,

    static fn capture(alloc: std.mem.Allocator, entry: &SimpleFieldEntry): SimpleFieldRollback ! RaiiColError {
        let val = OwnedBytes.init(alloc);
        val.appendSlice(entry.state.text())?;
        return SimpleFieldRollback{
            id: entry.id,
            value: move val,
            selection: entry.state.selection,
            rev: entry.state.rev,
            read_only: entry.state.read_only,
            seen: entry.seen,
            seen_order: entry.seen_order,
            owner_gen: entry.owner_gen,
        };
    }

    fn deinit(*_) { _.value.deinit(); }
    ~init() { _.deinit(); }
}

/// Retained editing state for one string-backed `View.field` instance, keyed by `Id.bits`.
pub struct SimpleFieldEntry {
    id: u64 = 0,
    state: TextField,
    seen: u64 = 0,
    seen_order: usize = 0,
    owner_gen: u64 = 0,

    static fn init(alloc: std.mem.Allocator, id: u64, value: []const u8): SimpleFieldEntry ! RaiiColError {
        let tf = TextField.init(alloc);
        if (value.len > 0) tf.set(value)?;
        return SimpleFieldEntry{
            id: id,
            state: move tf,
            seen: 0,
            seen_order: 0,
            owner_gen: 0,
        };
    }

    fn deinit(*_) { _.state.deinit(); }
    ~init() { _.deinit(); }
}

/// Engine-held store of `TextField` state for `View.field`, preserving caret, selection,
/// undo/redo history, and revision across unchanged frames with transactional scope rollback.
pub struct SimpleFieldBook {
    alloc: std.mem.Allocator,
    entries: ManagedVec<SimpleFieldEntry>,
    draw: u64 = 1,
    active: usize = 0,
    next: usize = 0,
    tx_len: usize = 0,
    scope_depth: usize = 0,
    rb_floor: usize = 0,
    armed: bool = true,
    rollback: ManagedVec<SimpleFieldRollback>,

    static fn init(alloc: std.mem.Allocator): SimpleFieldBook {
        return SimpleFieldBook{
            alloc: alloc,
            entries: ManagedVec<SimpleFieldEntry>.init(alloc),
            rollback: ManagedVec<SimpleFieldRollback>.init(alloc),
        };
    }

    fn len(): usize { return _.entries.len; }

    fn findIndex(id: u64): usize? {
        const s = _.entries.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].id == id) return i;
        }
        return null;
    }

    fn clearRollback(*_) {
        let s = _.rollback.asMutSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { s[i].deinit(); }
        _.rollback.clearRetainingCapacity();
    }

    fn truncateEntries(*_, target_len: usize) {
        if (_.entries.len <= target_len) return;
        let s = _.entries.asMutSlice();
        let i: usize = target_len;
        while (i < s.len) : (i += 1) { s[i].deinit(); }
        _.entries.len = target_len;
    }

    fn prune(*_) {
        _.next = 0;
        if (!_.armed) return;
        _.armed = false;
        if (_.entries.len == 0 || _.active == _.entries.len) return;
        if (_.active == 0) {
            _.truncateEntries(0);
            _.tx_len = 0;
            return;
        }
        const cur_draw = _.draw;
        let s = _.entries.asMutSlice();
        let write: usize = 0;
        let read: usize = 0;
        while (read < s.len) : (read += 1) {
            if (s[read].seen == cur_draw) {
                if (write != read) s[write] = s[read];
                write += 1;
            } else {
                s[read].deinit();
            }
        }
        _.entries.len = write;
        if (_.tx_len > _.entries.len) _.tx_len = _.entries.len;
    }

    fn beginFrame(*_) {
        if (_.armed) _.prune();
        if (_.entries.len > 0) {
            _.draw +%= 1;
            if (_.draw == 0) {
                let s = _.entries.asMutSlice();
                let i: usize = 0;
                while (i < s.len) : (i += 1) { s[i].seen = 0; }
                _.draw = 1;
            }
        }
        _.active = 0;
        _.next = 0;
        _.tx_len = _.entries.len;
        _.scope_depth = 0;
        _.rb_floor = 0;
        _.clearRollback();
        _.armed = true;
    }

    fn markSeen(*_, idx: usize) {
        if (_.armed && idx < _.entries.len) {
            let s = _.entries.asMutSlice();
            if (s[idx].seen != _.draw) {
                s[idx].seen = _.draw;
                s[idx].seen_order = _.active;
                _.active += 1;
            }
        }
    }

    fn ensure(*_, id: u64, value: []const u8): usize ! RaiiColError {
        const n = _.entries.len;
        const s = _.entries.asSlice();
        if (_.next < n && s[_.next].id == id) {
            const idx = _.next;
            _.next = idx + 1;
            return idx;
        }
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (s[i].id == id) {
                _.next = i + 1;
                return i;
            }
        }
        const entry = SimpleFieldEntry.init(_.alloc, id, value)?;
        _.entries.push(move entry)?;
        _.next = n + 1;
        return n;
    }

    fn recordRollback(*_, idx: usize): void ! RaiiColError {
        if (idx >= _.entries.len) return;
        const id = _.entries.asSlice()[idx].id;
        const rb = _.rollback.asSlice();
        let i: usize = _.rb_floor;
        while (i < rb.len) : (i += 1) {
            if (rb[i].id == id) return;
        }
        const snap = SimpleFieldRollback.capture(_.alloc, &_.entries.asSlice()[idx])?;
        _.rollback.push(move snap)?;
    }

    fn enterScope(*_): SimpleFieldScope {
        _.scope_depth += 1;
        const rb_len = _.rollback.len;
        const snap = SimpleFieldScope{
            len: _.entries.len,
            active: _.active,
            next: _.next,
            rb_len: rb_len,
            rb_floor: _.rb_floor,
            armed: _.armed,
        };
        _.rb_floor = rb_len;
        return snap;
    }

    fn leaveScope(*_, snap: SimpleFieldScope) {
        if (_.scope_depth > 0) _.scope_depth -= 1;
        _.rb_floor = snap.rb_floor;
    }

    fn rollbackTo(*_, target: usize) {
        while (_.rollback.len > target) {
            const last_idx = _.rollback.len - 1;
            let rb_slice = _.rollback.asMutSlice();
            const entry_id = rb_slice[last_idx].id;
            const n = _.entries.len;
            let hit = n;
            let i: usize = 0;
            while (i < n) : (i += 1) {
                if (_.entries.asSlice()[i].id == entry_id) {
                    hit = i;
                    break;
                }
            }
            if (hit < n) {
                let es = _.entries.asMutSlice();
                * = es[hit].state.set(rb_slice[last_idx].value.asSlice()) catch {};
                es[hit].state.selection = rb_slice[last_idx].selection;
                es[hit].state.rev = rb_slice[last_idx].rev;
                es[hit].state.read_only = rb_slice[last_idx].read_only;
                es[hit].seen = rb_slice[last_idx].seen;
                es[hit].seen_order = rb_slice[last_idx].seen_order;
                es[hit].owner_gen = rb_slice[last_idx].owner_gen;
            }
            rb_slice[last_idx].deinit();
            _.rollback.len = last_idx;
        }
    }

    fn rollbackScope(*_, snap: SimpleFieldScope, was_probe: bool) {
        if (_.scope_depth > 0) _.scope_depth -= 1;
        _.truncateEntries(snap.len);
        _.rollbackTo(snap.rb_len);
        if (snap.armed) {
            const cur_draw = _.draw;
            const floor = snap.active;
            let es = _.entries.asMutSlice();
            let i: usize = 0;
            while (i < es.len) : (i += 1) {
                if (es[i].seen == cur_draw && es[i].seen_order >= floor) {
                    es[i].seen = 0;
                }
            }
        }
        _.active = snap.active;
        _.next = snap.next;
        _.rb_floor = snap.rb_floor;
        _.armed = if (was_probe) false else snap.armed;
    }

    fn purgeRetired(*_, reg: &ControlRegistry, window: u64) {
        if (_.entries.len == 0) return;
        const before = _.entries.len;
        let es = _.entries.asMutSlice();
        let write: usize = 0;
        let read: usize = 0;
        while (read < es.len) : (read += 1) {
            let keep = true;
            if (es[read].owner_gen != 0) {
                if (r := reg.right(es[read].id)) {
                    keep = r.target.window == window && r.target.owner.gen == es[read].owner_gen;
                } else {
                    keep = false;
                }
            }
            if (keep) {
                if (write != read) es[write] = es[read];
                write += 1;
            } else {
                es[read].deinit();
            }
        }
        _.entries.len = write;
        if (_.entries.len != before) {
            _.next = 0;
            if (_.tx_len > _.entries.len) _.tx_len = _.entries.len;
            if (_.armed) {
                const cur_draw = _.draw;
                let act: usize = 0;
                let j: usize = 0;
                while (j < _.entries.len) : (j += 1) {
                    if (_.entries.asSlice()[j].seen == cur_draw) act += 1;
                }
                _.active = act;
            }
        }
    }

    fn syncOwners(*_, reg: &ControlRegistry, window: u64) {
        if (_.entries.len == 0) return;
        let drop_any = false;
        let es = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (r := reg.right(es[i].id)) {
                if (r.target.window == window) {
                    es[i].owner_gen = r.target.owner.gen;
                    continue;
                }
            }
            if (es[i].owner_gen != 0) drop_any = true;
        }
        if (drop_any) _.purgeRetired(reg, window);
    }

    fn deinit(*_) {
        _.clearRollback();
        _.rollback.deinit();
        _.truncateEntries(0);
        _.entries.deinit();
    }
    ~init() { _.deinit(); }
}

// --- Focus Traversal & Key-Chord Priority Router ---

/// Resolution outcome when routing a keyboard event against a declared view.
pub enum KeyRouteKind: u8 {
    None = 0,
    FocusKeyBind = 1,
    InputHandler = 2,
    FieldEdit = 3,
    WindowKeyBind = 4,
    FocusNext = 5,
    FocusPrev = 6,
    ActivateFocused = 7,
    ClearSelection = 8,
}

pub struct KeyRouteResult {
    kind: KeyRouteKind = KeyRouteKind.None,
    msg_slot: u32 = 0,
    target: Id = NO_KEY,
    node: u32 = NO_NODE,
}

/// Candidate focusable control descriptor collected from a laid-out declaration.
pub struct FocusCandidate {
    node: u32 = 0,
    id: Id = NO_KEY,
    overlay: bool = false,
    disabled: bool = false,
    is_field: bool = false,
    has_selection: bool = false,
    has_input: bool = false,
    input_mask: u16 = 0,
    rect: Rect = Rect{},
    alpha: f32 = 1.0,
}

/// Computes next or previous focusable `Id` in declaration order (wrapping around).
pub fn stepFocusOrder(cands: []const FocusCandidate, current: Id, reverse: bool, modal_overlay_only: bool): Id {
    if (cands.len == 0) return NO_KEY;
    let eligible_count: usize = 0;
    let cur_pos: usize = cands.len;
    let i: usize = 0;
    while (i < cands.len) : (i += 1) {
        const c = cands[i];
        if (c.disabled || c.id.isNone() || !(c.alpha > 0.02)) continue;
        if (modal_overlay_only && !c.overlay) continue;
        if (!finiteRect(c.rect) || !(c.rect.w > 0.0 && c.rect.h > 0.0)) continue;
        if (c.id.eql(current)) cur_pos = i;
        eligible_count += 1;
    }
    if (eligible_count == 0) return NO_KEY;
    if (cur_pos == cands.len) {
        if (!reverse) {
            let j: usize = 0;
            while (j < cands.len) : (j += 1) {
                const c = cands[j];
                if (!c.disabled && !c.id.isNone() && c.alpha > 0.02 && (!modal_overlay_only || c.overlay) && finiteRect(c.rect) && c.rect.w > 0.0 && c.rect.h > 0.0) {
                    return c.id;
                }
            }
        } else {
            let j: usize = cands.len;
            while (j > 0) {
                j -= 1;
                const c = cands[j];
                if (!c.disabled && !c.id.isNone() && c.alpha > 0.02 && (!modal_overlay_only || c.overlay) && finiteRect(c.rect) && c.rect.w > 0.0 && c.rect.h > 0.0) {
                    return c.id;
                }
            }
        }
        return NO_KEY;
    }
    let steps: usize = 0;
    let idx = cur_pos;
    while (steps < cands.len) : (steps += 1) {
        idx = if (reverse) (if (idx == 0) cands.len - 1 else idx - 1) else ((idx + 1) % cands.len);
        const c = cands[idx];
        if (!c.disabled && !c.id.isNone() && c.alpha > 0.02 && (!modal_overlay_only || c.overlay) && finiteRect(c.rect) && c.rect.w > 0.0 && c.rect.h > 0.0) {
            return c.id;
        }
    }
    return current;
}

/// Resolves key priority matching Blood `View.key` / `View.on_key` / `View.on_input` specification:
/// 1) Focus-owned `View.onKey` on focused enabled visible control
/// 2) Non-Hotkey `View.onInput` covering `InputFlag.Key` on focused control
/// 3) Focused editable single-line field claimed keys
/// 4) Window/scope `View.key` (overlay bindings preferred over base bindings)
/// 5) Toolkit defaults (`Tab`/`Shift+Tab` focus traversal, `Enter`/`Space` activate, `Escape` clear)
pub fn resolveKeyChord(
    keys: []const KeyBind,
    cands: []const FocusCandidate,
    focused: Id,
    key: KeyIn,
    mods: Mods,
    modal_overlay_only: bool,
    mac: bool,
): KeyRouteResult {
    // Find focused candidate if live & unblocked
    let focused_cand: FocusCandidate? = null;
    if (!focused.isNone()) {
        let i: usize = 0;
        while (i < cands.len) : (i += 1) {
            const c = cands[i];
            if (c.id.eql(focused)) {
                const blocked = modal_overlay_only && !c.overlay;
                if (!c.disabled && !blocked && c.alpha > 0.0 && finiteRect(c.rect) && c.rect.w > 0.0 && c.rect.h > 0.0) {
                    focused_cand = c;
                }
                break;
            }
        }
    }
    // 1. Focus-owned `on_key` (first declared wins)
    if (fc := focused_cand) {
        let i: usize = 0;
        while (i < keys.len) : (i += 1) {
            const kb = keys[i];
            if (kb.owner.eql(fc.id) && kb.matches(key, mods)) {
                return KeyRouteResult{ kind: KeyRouteKind.FocusKeyBind, msg_slot: kb.msg, target: fc.id, node: fc.node };
            }
        }
        // 2. Non-Hotkey `on_input` covering `Key`
        if (key.kind != KeyKind.Hotkey && fc.has_input && (fc.input_mask & InputFlag.Key.bit()) != 0) {
            return KeyRouteResult{ kind: KeyRouteKind.InputHandler, msg_slot: 0, target: fc.id, node: fc.node };
        }
        // 3. Focused editable single-line field claims typing & edit keys
        if (fc.is_field && fieldClaimsKey(key, mods, fc.has_selection, mac)) {
            return KeyRouteResult{ kind: KeyRouteKind.FieldEdit, msg_slot: 0, target: fc.id, node: fc.node };
        }
    }
    // 4. Window/scope `View.key` (prefer overlay scope when present, otherwise base)
    let base_match: KeyBind? = null;
    let i: usize = 0;
    while (i < keys.len) : (i += 1) {
        const kb = keys[i];
        if (!kb.owner.isNone()) continue;
        if (!kb.matches(key, mods)) continue;
        let is_overlay_scope = false;
        if (!kb.scope.isNone()) {
            let j: usize = 0;
            while (j < cands.len) : (j += 1) {
                if (cands[j].id.eql(kb.scope) && cands[j].overlay) {
                    is_overlay_scope = true;
                    break;
                }
            }
        }
        if (is_overlay_scope) {
            return KeyRouteResult{ kind: KeyRouteKind.WindowKeyBind, msg_slot: kb.msg, target: kb.scope, node: NO_NODE };
        }
        if (!modal_overlay_only && base_match == null) {
            base_match = kb;
        }
    }
    if (bm := base_match) {
        return KeyRouteResult{ kind: KeyRouteKind.WindowKeyBind, msg_slot: bm.msg, target: bm.scope, node: NO_NODE };
    }
    // 5. Toolkit defaults
    if (key.kind == KeyKind.Tab && !mods.cmd && !mods.opt && !mods.ctrl) {
        const next_id = stepFocusOrder(cands, focused, mods.shift, modal_overlay_only);
        return KeyRouteResult{
            kind: if (mods.shift) KeyRouteKind.FocusPrev else KeyRouteKind.FocusNext,
            target: next_id,
        };
    }
    if (fc := focused_cand) {
        if ((key.kind == KeyKind.Enter || key.kind == KeyKind.Space) && !mods.cmd && !mods.opt && !mods.ctrl) {
            return KeyRouteResult{ kind: KeyRouteKind.ActivateFocused, target: fc.id, node: fc.node };
        }
        if (key.kind == KeyKind.Escape) {
            return KeyRouteResult{ kind: KeyRouteKind.ClearSelection, target: fc.id, node: fc.node };
        }
    }
    return KeyRouteResult{};
}
