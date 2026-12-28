// Origin: Ported from _ref/blood/pkg/ui/menu.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Declarative pure-CP menu builder (`Menu<Msg>`), keyboard shortcut chord helpers (`cmd`,
// `cmdShift`, `alt`, `keys`), strict little-endian binary wire codec (`encode`/`decodeMenu`),
// and complete interactive Context Menu / Submenu / Keyboard Navigation state machine
// (`ContextMenuState`, `MenuPanelState`, `MenuNavOutcome`). 100% Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { decodeUtf8Lossy } from "cap:unicode";
import { Id, NO_KEY, Rect, isFiniteF32, maxF32, minF32, nonnegF32 } from "../gpu/abi.cp";
import { KeyIn, KeyKind, Mods } from "../text/editCore.cp";
import { KEY_BACKSPACE, KEY_ENTER, KEY_ESCAPE, KEY_TAB, MOD_ALT, MOD_CTRL, MOD_SHIFT, MOD_SUPER } from "../tokens/types.cp";
import { DismissReason, Ephemera, PopupKind, PopupLayer } from "../routing/ephemera.cp";

// ============================================================================
// Wire Format Constants & Bounds (1:1 parity with menu.blood)
// ============================================================================

/// Current binary wire format version emitted by `Menu.encode` and accepted by `decodeMenu`.
pub const MENU_WIRE_VERSION: u8 = 1;
/// Wire tag for an actionable menu item (`MenuNodeKind.Item`).
pub const MENU_TAG_ITEM: u8 = 1;
/// Wire tag for a visual separator line (`MenuNodeKind.Line`).
pub const MENU_TAG_LINE: u8 = 2;
/// Wire tag opening a nested submenu (`MenuNodeKind.SubmenuStart`).
pub const MENU_TAG_SUBMENU_START: u8 = 3;
/// Wire tag closing the innermost open submenu (`MenuNodeKind.SubmenuEnd`).
pub const MENU_TAG_SUBMENU_END: u8 = 4;

/// Item flag indicating the item can be activated.
pub const MENU_FLAG_ENABLED: u8 = 1;
/// Item flag indicating the item displays a checked/selected mark.
pub const MENU_FLAG_CHECKED: u8 = 2;
/// Item flag indicating a `[key_code: u32 LE][mods: u16 LE]` suffix follows the label bytes.
pub const MENU_FLAG_HAS_KEY: u8 = 4;

/// Maximum allowed submenu nesting depth (root is depth `0`).
pub const MAX_MENU_DEPTH: u8 = 8;
/// Maximum total `MenuNode` count in a single `Menu` or decoded wire stream.
pub const MAX_MENU_NODES: usize = 512;
/// Maximum UTF-8 byte length of any single item or submenu label.
pub const MAX_MENU_LABEL_BYTES: usize = 256;
/// Maximum wire payload byte length accepted by `decodeMenu`:
/// 1 version byte + `MAX_MENU_NODES * (14 + MAX_MENU_LABEL_BYTES)`.
pub const MAX_MENU_WIRE_BYTES: usize = 1 + MAX_MENU_NODES * (14 + MAX_MENU_LABEL_BYTES);

const MENU_MODS_MASK: u16 = 0x000F;
const MENU_INVALID_MODS_MASK: u16 = 0xFFF0;
const MENU_INVALID_FLAGS_MASK: u8 = 0xF8;

// ============================================================================
// Shortcut Chords, Scalar Validation & Label Sanitization
// ============================================================================

/// Packed keyboard shortcut chord (`key_code` + 4-bit modifier mask).
pub struct KeyChord {
    key_code: u32 = 0,
    mods: u16 = 0,

    static fn none(): KeyChord { return KeyChord{ key_code: 0, mods: 0 }; }

    fn isNone(): bool { return _.key_code == 0; }

    fn eql(other: KeyChord): bool {
        return _.key_code == other.key_code && _.mods == other.mods;
    }

    static fn fromKeyIn(key: KeyIn, mods: Mods): KeyChord? {
        const mb = modsToBits(mods);
        switch (key.kind) {
            .Tab => return KeyChord{ key_code: KEY_TAB, mods: mb },
            .Enter => return KeyChord{ key_code: KEY_ENTER, mods: mb },
            .Escape => return KeyChord{ key_code: KEY_ESCAPE, mods: mb },
            .Backspace => return KeyChord{ key_code: KEY_BACKSPACE, mods: mb },
            .Space => return KeyChord{ key_code: 0x20, mods: mb },
            .Char => {
                const norm = menuNormalizeCharCode(key.code);
                if (norm == 0) return null;
                return KeyChord{ key_code: norm, mods: mb };
            },
            else => return null,
        }
    }
}

/// Encodes `Mods` into wire modifier bits (`MOD_SHIFT | MOD_ALT | MOD_CTRL | MOD_SUPER`).
/// Maps `mods.cmd` to `MOD_SUPER` (Command on macOS / primary accelerator bit).
@inline
pub fn modsToBits(m: Mods): u16 {
    let bits: u16 = 0;
    if (m.shift) bits |= MOD_SHIFT as u16;
    if (m.opt) bits |= MOD_ALT as u16;
    if (m.ctrl) bits |= MOD_CTRL as u16;
    if (m.cmd) bits |= MOD_SUPER as u16;
    return bits & MENU_MODS_MASK;
}

/// True when `cp` is a C0/DEL/C1 control, line/paragraph separator, BiDi override/isolate,
/// or invisible/spoofing format scalar (matching `ui.tokens.is_hidden_or_control`).
pub fn isHiddenOrControl(cp: u32): bool {
    if (cp < 0x20 || (cp >= 0x7F && cp <= 0x9F)) return true;
    if (cp == 0x00AD || cp == 0x034F || cp == 0x061C || cp == 0x115F || cp == 0x1160) return true;
    if (cp == 0x17B4 || cp == 0x17B5 || cp == 0x180E) return true;
    if (cp >= 0x200B && cp <= 0x200F) return true;
    if (cp >= 0x2028 && cp <= 0x202E) return true;
    if (cp >= 0x2060 && cp <= 0x206F) return true;
    if (cp == 0x3164 || cp == 0xFEFF || cp == 0xFFA0) return true;
    if (cp >= 0xFFF9 && cp <= 0xFFFB) return true;
    if (cp >= 0x1D173 && cp <= 0x1D17A) return true;
    if (cp >= 0xE0000 && cp <= 0xE007F) return true;
    return false;
}

@inline
pub fn menuIsValidCharScalar(cp: u32): bool {
    return cp <= 0x10_FFFF
        && !(cp >= 0xD800 && cp <= 0xDFFF)
        && !isHiddenOrControl(cp);
}

@inline
pub fn menuIsValidKeyCode(cp: u32): bool {
    return cp == KEY_TAB
        || cp == KEY_ENTER
        || cp == KEY_ESCAPE
        || cp == KEY_BACKSPACE
        || menuIsValidCharScalar(cp);
}

@inline
pub fn menuNormalizeCharCode(cp: u32): u32 {
    if (!menuIsValidCharScalar(cp)) return 0;
    return if (cp >= 0x41 && cp <= 0x5A) (cp + 32) else cp;
}

fn menuSingleScalarChord(ch: []const u8, mods: Mods): KeyChord {
    if (ch.len == 0) return KeyChord.none();
    const step = decodeUtf8Lossy(ch, 0);
    if ((step.len as usize) != ch.len) return KeyChord.none();
    const norm = menuNormalizeCharCode(step.codepoint);
    if (norm == 0) return KeyChord.none();
    return KeyChord{ key_code: norm, mods: modsToBits(mods) };
}

/// Primary-modifier shortcut for single printable scalar `ch` (ASCII uppercase folded).
pub fn cmd(ch: []const u8): KeyChord {
    return menuSingleScalarChord(ch, Mods{ cmd: true });
}

/// Primary-modifier + Shift shortcut for single printable scalar `ch`.
pub fn cmdShift(ch: []const u8): KeyChord {
    return menuSingleScalarChord(ch, Mods{ cmd: true, shift: true });
}

/// Option/Alt shortcut for single printable scalar `ch`.
pub fn alt(ch: []const u8): KeyChord {
    return menuSingleScalarChord(ch, Mods{ opt: true });
}

/// Builds a shortcut chord from `KeyIn` and `Mods`, folding ASCII uppercase and returning
/// `KeyChord.none()` for invalid or unsupported key kinds.
pub fn keys(key: KeyIn, mods: Mods): KeyChord {
    if (key.kind == KeyKind.Char) {
        const norm = menuNormalizeCharCode(key.code);
        if (norm == 0) return KeyChord.none();
        return KeyChord{ key_code: norm, mods: modsToBits(mods) };
    }
    return KeyChord.fromKeyIn(key, mods) ?? KeyChord.none();
}

/// Sanitizes `label` into `out`: strips controls/BiDi/invisible format scalars and truncates
/// at a valid UTF-8 scalar boundary to at most `MAX_MENU_LABEL_BYTES`.
pub fn menuSanitizeLabelInto(label: []const u8, out: *OwnedBytes): void ! RaiiColError {
    out.clearRetainingCapacity();
    if (label.len == 0) return;
    if (label.len <= MAX_MENU_LABEL_BYTES) {
        let all_ascii_clean = true;
        let i: usize = 0;
        while (i < label.len) : (i += 1) {
            const b = label[i];
            if (b < 0x20 || b >= 0x7F) {
                all_ascii_clean = false;
                break;
            }
        }
        if (all_ascii_clean) {
            out.appendSlice(label)?;
            return;
        }
    }
    const cap: usize = if (label.len < MAX_MENU_LABEL_BYTES) label.len else MAX_MENU_LABEL_BYTES;
    out.reserve(cap)?;
    let at: usize = 0;
    let written: usize = 0;
    let enc_buf: [4]u8 = [0, 0, 0, 0];
    while (at < label.len) {
        const step = decodeUtf8Lossy(label, at);
        const step_len: usize = step.len as usize;
        if (step_len == 0) break;
        const cp = step.codepoint;
        if (!isHiddenOrControl(cp) && cp <= 0x10_FFFF) {
            const enc_n: usize = std.unicode.utf8Encode(cp as u21, enc_buf[0..4]) catch 0;
            if (enc_n > 0) {
                if (enc_n > MAX_MENU_LABEL_BYTES - written) break;
                out.appendSlice(enc_buf[0..enc_n])?;
                written += enc_n;
            }
        }
        at += step_len;
    }
}

// ============================================================================
// Declarative Menu Node & Builder (`Menu<Msg>`)
// ============================================================================

/// Kind of node in a linear pre-order menu stream.
pub enum MenuNodeKind: u8 {
    Item = 1,
    Line = 2,
    SubmenuStart = 3,
    SubmenuEnd = 4,
}

/// One node in a linear pre-order menu stream emitted by `Menu<Msg>` or returned by `decodeMenu`.
/// Label bytes are stored in the owning `Menu` or `DecodedMenu` byte arena (`label_at..label_at+label_len`).
pub struct MenuNode {
    kind: MenuNodeKind = MenuNodeKind.Line,
    id: u32 = 0,
    label_at: u32 = 0,
    label_len: u32 = 0,
    chord: KeyChord? = null,
    enabled: bool = true,
    checked: bool = false,

    fn isItem(): bool { return _.kind == MenuNodeKind.Item; }
    fn isLine(): bool { return _.kind == MenuNodeKind.Line; }
    fn isSubmenuStart(): bool { return _.kind == MenuNodeKind.SubmenuStart; }
    fn isSubmenuEnd(): bool { return _.kind == MenuNodeKind.SubmenuEnd; }

    fn labelIn(arena_bytes: []const u8): []const u8 {
        const start: usize = _.label_at as usize;
        const n: usize = _.label_len as usize;
        if (n == 0 || start > arena_bytes.len || n > arena_bytes.len - start) return "";
        return arena_bytes[start..start + n];
    }

    fn eqlWithBytes(other: MenuNode, a_bytes: []const u8, b_bytes: []const u8): bool {
        if (_.kind != other.kind || _.id != other.id
            || _.enabled != other.enabled || _.checked != other.checked) return false;
        if (ca := _.chord) {
            if (cb := other.chord) {
                if (!ca.eql(cb)) return false;
            } else return false;
        } else if (other.chord != null) {
            return false;
        }
        return std.mem.eql(u8, _.labelIn(a_bytes), other.labelIn(b_bytes));
    }
}

/// Declarative menu builder pairing sanitized, bounded `MenuNode` records with move-once `Msg`
/// payloads keyed by non-zero `u32` command IDs.
pub struct Menu<Msg> {
    nodes: ManagedVec<MenuNode>,
    label_bytes: OwnedBytes,
    scratch_label: OwnedBytes,
    msgs: ManagedVec<Msg?>,
    last_item: usize? = null,
    depth: u8 = 0,
    base_id: u32 = 1,
    reserved_ends: usize = 0,
    overflowed_flag: bool = false,

    static fn init(alloc: std.mem.Allocator): Menu<Msg> {
        return Menu<Msg>.withBaseId(alloc, 1);
    }

    static fn withBaseId(alloc: std.mem.Allocator, first_id: u32): Menu<Msg> {
        const base: u32 = if (first_id == 0) 1 else first_id;
        return Menu<Msg>{
            nodes: ManagedVec<MenuNode>.init(alloc),
            label_bytes: OwnedBytes.init(alloc),
            scratch_label: OwnedBytes.init(alloc),
            msgs: ManagedVec<Msg?>.init(alloc),
            last_item: null,
            depth: 0,
            base_id: base,
            reserved_ends: 0,
            overflowed_flag: false,
        };
    }

    fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.label_bytes.clearRetainingCapacity();
        _.scratch_label.clearRetainingCapacity();
        _.msgs.clearRetainingCapacity();
        _.last_item = null;
        _.depth = 0;
        _.reserved_ends = 0;
        _.overflowed_flag = false;
    }

    fn isEmpty(): bool { return _.nodes.len == 0; }
    fn nodeCount(): usize { return _.nodes.len; }
    fn itemCount(): usize { return _.msgs.len; }
    fn overflowed(): bool { return _.overflowed_flag; }
    fn nodeSlice(): []const MenuNode { return _.nodes.asSlice(); }
    fn labelBytes(): []const u8 { return _.label_bytes.asSlice(); }

    fn labelOf(node_idx: usize): []const u8 {
        if (node_idx >= _.nodes.len) return "";
        return _.nodes.buf[node_idx].labelIn(_.label_bytes.asSlice());
    }

    /// Returns the next command ID `item()` will assign, or `null` when at capacity or `u32.max`.
    fn nextId(): u32? {
        const count: usize = _.msgs.len;
        const max_span: u64 = (std.math.maxInt(u32) - _.base_id) as u64;
        if (_.nodes.len + _.reserved_ends >= MAX_MENU_NODES || (count as u64) > max_span) {
            return null;
        }
        return _.base_id + (count as u32);
    }

    fn internSanitizedLabel(*_, label: []const u8): u32 ! RaiiColError {
        menuSanitizeLabelInto(label, *_.scratch_label)?;
        const start: u32 = _.label_bytes.len as u32;
        if (_.scratch_label.len > 0) {
            _.label_bytes.appendSlice(_.scratch_label.asSlice())?;
        }
        return start;
    }

    /// Appends an enabled, unchecked item with sanitized `label` and move-once payload `msg`.
    fn item(*_, label: []const u8, move msg: Msg): u32? ! RaiiColError {
        const id_opt = _.nextId();
        if (id_opt == null) {
            _.overflowed_flag = true;
            _.last_item = null;
            return null;
        }
        const id = id_opt.?;
        const label_at = _.internSanitizedLabel(label)?;
        const label_len: u32 = _.scratch_label.len as u32;
        const idx = _.nodes.len;
        _.nodes.push(MenuNode{
            kind: MenuNodeKind.Item,
            id: id,
            label_at: label_at,
            label_len: label_len,
            chord: null,
            enabled: true,
            checked: false,
        })?;
        _.msgs.push(move msg)?;
        _.last_item = idx;
        return id;
    }

    /// Sets or clears the shortcut chord on the immediately preceding item.
    fn key(*_, chord: KeyChord) {
        const idx = _.last_item ?? return;
        if (idx >= _.nodes.len || !_.nodes.buf[idx].isItem()) return;
        if (menuIsValidKeyCode(chord.key_code)) {
            _.nodes.buf[idx].chord = KeyChord{
                key_code: chord.key_code,
                mods: chord.mods & MENU_MODS_MASK,
            };
        } else {
            _.nodes.buf[idx].chord = null;
        }
    }

    /// Sets whether the immediately preceding item is enabled.
    fn enabled(*_, on: bool) {
        const idx = _.last_item ?? return;
        if (idx >= _.nodes.len || !_.nodes.buf[idx].isItem()) return;
        _.nodes.buf[idx].enabled = on;
    }

    /// Sets whether the immediately preceding item is checked.
    fn checked(*_, on: bool) {
        const idx = _.last_item ?? return;
        if (idx >= _.nodes.len || !_.nodes.buf[idx].isItem()) return;
        _.nodes.buf[idx].checked = on;
    }

    /// Appends a separator line and clears the active modifier target.
    fn line(*_): bool ! RaiiColError {
        _.last_item = null;
        if (_.nodes.len + _.reserved_ends >= MAX_MENU_NODES) {
            _.overflowed_flag = true;
            return false;
        }
        _.nodes.push(MenuNode{ kind: MenuNodeKind.Line })?;
        return true;
    }

    /// Opens a nested submenu with sanitized `label`, reserving its closing `SubmenuEnd`.
    fn beginSubmenu(*_, label: []const u8): bool ! RaiiColError {
        _.last_item = null;
        if (_.depth >= MAX_MENU_DEPTH || _.nodes.len + _.reserved_ends + 2 > MAX_MENU_NODES) {
            _.overflowed_flag = true;
            return false;
        }
        const label_at = _.internSanitizedLabel(label)?;
        const label_len: u32 = _.scratch_label.len as u32;
        _.nodes.push(MenuNode{
            kind: MenuNodeKind.SubmenuStart,
            label_at: label_at,
            label_len: label_len,
        })?;
        _.depth += 1;
        _.reserved_ends += 1;
        return true;
    }

    /// Closes the innermost open submenu and clears the active modifier target.
    fn endSubmenu(*_): bool ! RaiiColError {
        _.last_item = null;
        if (_.depth == 0) return false;
        _.depth -= 1;
        if (_.reserved_ends > 0) _.reserved_ends -= 1;
        _.nodes.push(MenuNode{ kind: MenuNodeKind.SubmenuEnd })?;
        return true;
    }

    /// Removes and returns the move-once message associated with command `id`, or `null`.
    fn take(*_, id: u32): Msg? {
        if (id < _.base_id) return null;
        const idx: usize = (id - _.base_id) as usize;
        if (idx >= _.msgs.len) return null;
        if (_.msgs.buf[idx] == null) return null;
        const out = move _.msgs.buf[idx];
        _.msgs.buf[idx] = null;
        return move out;
    }

    /// Returns `true` iff `id` matches an `Item` node in this menu with `enabled == true`.
    fn isEnabled(id: u32): bool {
        if (id < _.base_id) return false;
        if (((id - _.base_id) as usize) >= _.msgs.len) return false;
        const ns = _.nodes.asSlice();
        let i: usize = 0;
        while (i < ns.len) : (i += 1) {
            if (ns[i].isItem() && ns[i].id == id) return ns[i].enabled;
        }
        return false;
    }

    /// Encodes a balanced snapshot of this menu into `out` (little-endian wire format).
    fn encode(out: *OwnedBytes): void ! RaiiColError {
        out.clearRetainingCapacity();
        out.appendByte(MENU_WIRE_VERSION)?;
        const ns = _.nodes.asSlice();
        const bytes = _.label_bytes.asSlice();
        let i: usize = 0;
        while (i < ns.len) : (i += 1) {
            const node = ns[i];
            switch (node.kind) {
                .Item => {
                    let flags: u8 = 0;
                    if (node.enabled) flags |= MENU_FLAG_ENABLED;
                    if (node.checked) flags |= MENU_FLAG_CHECKED;
                    let valid_chord: KeyChord? = null;
                    if (c := node.chord) {
                        if (menuIsValidKeyCode(c.key_code)) valid_chord = c;
                    }
                    if (valid_chord != null) flags |= MENU_FLAG_HAS_KEY;
                    const lbl = node.labelIn(bytes);
                    out.appendByte(MENU_TAG_ITEM)?;
                    out.appendByte(flags)?;
                    pushU32Le(out, node.id)?;
                    pushU16Le(out, lbl.len as u16)?;
                    if (lbl.len > 0) out.appendSlice(lbl)?;
                    if (c := valid_chord) {
                        pushU32Le(out, c.key_code)?;
                        pushU16Le(out, c.mods & MENU_MODS_MASK)?;
                    }
                },
                .Line => {
                    out.appendByte(MENU_TAG_LINE)?;
                },
                .SubmenuStart => {
                    const lbl = node.labelIn(bytes);
                    out.appendByte(MENU_TAG_SUBMENU_START)?;
                    pushU16Le(out, lbl.len as u16)?;
                    if (lbl.len > 0) out.appendSlice(lbl)?;
                },
                .SubmenuEnd => {
                    out.appendByte(MENU_TAG_SUBMENU_END)?;
                },
            }
        }
        let rem = _.depth;
        while (rem > 0) : (rem -= 1) {
            out.appendByte(MENU_TAG_SUBMENU_END)?;
        }
    }

    /// Encodes into a freshly allocated `OwnedBytes` buffer.
    fn encodeBytes(alloc: std.mem.Allocator): OwnedBytes ! RaiiColError {
        let out = OwnedBytes.init(alloc);
        let ok = false;
        defer if (!ok) out.~init();
        _.encode(*out)?;
        ok = true;
        return move out;
    }

    /// Encodes into reusable `scratch` and compares byte-for-byte with `prev`.
    fn matchesWire(prev: []const u8, scratch: *OwnedBytes): bool ! RaiiColError {
        _.encode(scratch)?;
        return std.mem.eql(u8, scratch.asSlice(), prev);
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.nodes.~init();
        _.label_bytes.~init();
        _.scratch_label.~init();
        _.msgs.~init();
    }
}

fn pushU16Le(out: *OwnedBytes, v: u16): void ! RaiiColError {
    const b: [2]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
    ];
    out.appendSlice(b[0..2])?;
}

fn pushU32Le(out: *OwnedBytes, v: u32): void ! RaiiColError {
    const b: [4]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
    out.appendSlice(b[0..4])?;
}

@inline
fn readU16Le(bytes: []const u8, pos: usize): u16 {
    return (bytes[pos] as u16) | ((bytes[pos + 1] as u16) << 8);
}

@inline
fn readU32Le(bytes: []const u8, pos: usize): u32 {
    return (bytes[pos] as u32)
        | ((bytes[pos + 1] as u32) << 8)
        | ((bytes[pos + 2] as u32) << 16)
        | ((bytes[pos + 3] as u32) << 24);
}

// ============================================================================
// Strict Binary Wire Decoder (`MenuDecodeError`, `DecodedMenu`, `decodeMenu`)
// ============================================================================

/// Recoverable validation or framing error returned by `decodeMenu`.
pub err MenuDecodeError {
    Empty,
    UnsupportedVersion,
    TooLarge,
    Truncated,
    UnknownTag,
    InvalidFlags,
    ZeroItemId,
    DuplicateItemId,
    InvalidKeyChord,
    LabelTooLong,
    InvalidUtf8,
    InvalidLabel,
    TooDeep,
    UnmatchedSubmenuEnd,
    UnclosedSubmenu,
    TooManyNodes,
    OutOfMemory,
}

fn mapMenuColErr(e: RaiiColError): MenuDecodeError {
    * = e;
    return MenuDecodeError.OutOfMemory;
}

/// Decoded, validated menu node stream + contiguous UTF-8 label arena.
pub struct DecodedMenu {
    nodes: ManagedVec<MenuNode>,
    label_bytes: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): DecodedMenu {
        return DecodedMenu{
            nodes: ManagedVec<MenuNode>.init(alloc),
            label_bytes: OwnedBytes.init(alloc),
        };
    }

    fn len(): usize { return _.nodes.len; }
    fn isEmpty(): bool { return _.nodes.len == 0; }
    fn nodeSlice(): []const MenuNode { return _.nodes.asSlice(); }
    fn labelBytes(): []const u8 { return _.label_bytes.asSlice(); }

    fn labelOf(idx: usize): []const u8 {
        if (idx >= _.nodes.len) return "";
        return _.nodes.buf[idx].labelIn(_.label_bytes.asSlice());
    }

    fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.label_bytes.clearRetainingCapacity();
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.nodes.~init();
        _.label_bytes.~init();
    }
}

fn menuContainsId(ids: []const u32, target: u32): bool {
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        if (ids[i] == target) return true;
    }
    return false;
}

/// Validates strict UTF-8 and rejects any control, BiDi, or invisible format scalar.
fn validateMenuLabelSlice(slice: []const u8): void ! MenuDecodeError {
    if (slice.len == 0) return;
    if (!std.unicode.utf8ValidateSlice(slice)) return MenuDecodeError.InvalidUtf8;
    let i: usize = 0;
    while (i < slice.len) {
        const b = slice[i];
        if (b < 0x80) {
            if (b < 0x20 || b == 0x7F) return MenuDecodeError.InvalidLabel;
            i += 1;
        } else {
            const step = decodeUtf8Lossy(slice, i);
            if (step.len == 0) return MenuDecodeError.InvalidUtf8;
            if (isHiddenOrControl(step.codepoint)) return MenuDecodeError.InvalidLabel;
            i += step.len as usize;
        }
    }
}

/// Strictly validates and decodes a binary menu wire stream into `DecodedMenu`.
pub fn decodeMenu(alloc: std.mem.Allocator, bytes: []const u8): DecodedMenu ! MenuDecodeError {
    const n = bytes.len;
    if (n == 0) return MenuDecodeError.Empty;
    if (n > MAX_MENU_WIRE_BYTES) return MenuDecodeError.TooLarge;
    if (bytes[0] != MENU_WIRE_VERSION) return MenuDecodeError.UnsupportedVersion;

    let out = DecodedMenu.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    let seen_ids = ManagedVec<u32>.init(alloc);
    defer seen_ids.~init();

    let pos: usize = 1;
    let depth: u8 = 0;
    while (pos < n) {
        if (out.nodes.len >= MAX_MENU_NODES) return MenuDecodeError.TooManyNodes;
        const tag = bytes[pos];
        pos += 1;
        if (tag == MENU_TAG_ITEM) {
            if (n - pos < 7) return MenuDecodeError.Truncated;
            const flags = bytes[pos];
            if ((flags & MENU_INVALID_FLAGS_MASK) != 0) return MenuDecodeError.InvalidFlags;
            const id = readU32Le(bytes, pos + 1);
            if (id == 0) return MenuDecodeError.ZeroItemId;
            if (menuContainsId(seen_ids.asSlice(), id)) return MenuDecodeError.DuplicateItemId;
            const label_len: usize = readU16Le(bytes, pos + 5) as usize;
            pos += 7;
            if (label_len > MAX_MENU_LABEL_BYTES) return MenuDecodeError.LabelTooLong;
            if (n - pos < label_len) return MenuDecodeError.Truncated;
            const lbl_slice = bytes[pos..pos + label_len];
            validateMenuLabelSlice(lbl_slice)?;
            const label_at: u32 = out.label_bytes.len as u32;
            if (label_len > 0) out.label_bytes.appendSlice(lbl_slice) catch |e| return mapMenuColErr(e);
            pos += label_len;
            const is_enabled = (flags & MENU_FLAG_ENABLED) != 0;
            const is_checked = (flags & MENU_FLAG_CHECKED) != 0;
            const has_key = (flags & MENU_FLAG_HAS_KEY) != 0;
            let chord: KeyChord? = null;
            if (has_key) {
                if (n - pos < 6) return MenuDecodeError.Truncated;
                const key_code = readU32Le(bytes, pos);
                const mods_bits = readU16Le(bytes, pos + 4);
                pos += 6;
                if (!menuIsValidKeyCode(key_code) || (mods_bits & MENU_INVALID_MODS_MASK) != 0) {
                    return MenuDecodeError.InvalidKeyChord;
                }
                chord = KeyChord{ key_code: key_code, mods: mods_bits };
            }
            seen_ids.push(id) catch |e| return mapMenuColErr(e);
            out.nodes.push(MenuNode{
                kind: MenuNodeKind.Item,
                id: id,
                label_at: label_at,
                label_len: label_len as u32,
                chord: chord,
                enabled: is_enabled,
                checked: is_checked,
            }) catch |e| return mapMenuColErr(e);
        } else if (tag == MENU_TAG_LINE) {
            out.nodes.push(MenuNode{ kind: MenuNodeKind.Line }) catch |e| return mapMenuColErr(e);
        } else if (tag == MENU_TAG_SUBMENU_START) {
            if (depth >= MAX_MENU_DEPTH) return MenuDecodeError.TooDeep;
            if (n - pos < 2) return MenuDecodeError.Truncated;
            const label_len: usize = readU16Le(bytes, pos) as usize;
            pos += 2;
            if (label_len > MAX_MENU_LABEL_BYTES) return MenuDecodeError.LabelTooLong;
            if (n - pos < label_len) return MenuDecodeError.Truncated;
            const lbl_slice = bytes[pos..pos + label_len];
            validateMenuLabelSlice(lbl_slice)?;
            const label_at: u32 = out.label_bytes.len as u32;
            if (label_len > 0) out.label_bytes.appendSlice(lbl_slice) catch |e| return mapMenuColErr(e);
            pos += label_len;
            depth += 1;
            out.nodes.push(MenuNode{
                kind: MenuNodeKind.SubmenuStart,
                label_at: label_at,
                label_len: label_len as u32,
            }) catch |e| return mapMenuColErr(e);
        } else if (tag == MENU_TAG_SUBMENU_END) {
            if (depth == 0) return MenuDecodeError.UnmatchedSubmenuEnd;
            depth -= 1;
            out.nodes.push(MenuNode{ kind: MenuNodeKind.SubmenuEnd }) catch |e| return mapMenuColErr(e);
        } else {
            return MenuDecodeError.UnknownTag;
        }
    }
    if (depth != 0) return MenuDecodeError.UnclosedSubmenu;
    ok = true;
    return move out;
}

// ============================================================================
// Interactive Context Menu, Submenu Stack & Keyboard Navigation State Machine
// ============================================================================

/// Layout & anchoring configuration when opening a context menu.
pub struct MenuOpenSpec {
    menu_id: Id = NO_KEY,
    anchor_x: f32 = 0.0,
    anchor_y: f32 = 0.0,
    viewport_w: f32 = 800.0,
    viewport_h: f32 = 600.0,
    menu_width: f32 = 220.0,
    item_height: f32 = 28.0,
    line_height: f32 = 9.0,
    pad_y: f32 = 6.0,
    sub_overlap_x: f32 = 4.0,
    restore_focus: Id = NO_KEY,
}

/// One open panel on the context-menu stack (index 0 = root menu, 1.. = nested submenus).
pub struct MenuPanelState {
    /// Index of the `SubmenuStart` node that opened this panel (`NO_MENU_NODE` for root).
    opener_node: u32 = NO_MENU_NODE,
    /// Half-open node range `[range_start, range_end)` belonging to this panel (direct children
    /// step across nested submenus via `skipSubmenu`).
    range_start: usize = 0,
    range_end: usize = 0,
    /// Currently highlighted node index inside `[range_start, range_end)`, or `NO_MENU_NODE`.
    active_node: u32 = NO_MENU_NODE,
    /// Placed viewport rectangle of this panel.
    bounds: Rect = Rect{},
    /// Number of direct entries (items + submenus + separators) in this panel.
    entry_count: usize = 0,
}

pub const NO_MENU_NODE: u32 = 0xFFFF_FFFF;
const MAX_OPEN_PANELS: usize = 9; // root + MAX_MENU_DEPTH (8)

/// Kind of outcome returned by a ContextMenuState interaction step.
pub enum MenuNavKind: u8 {
    None = 0,
    Moved = 1,
    OpenedSubmenu = 2,
    ClosedSubmenu = 3,
    Activated = 4,
    Dismissed = 5,
}

/// Structured result of navigating, hovering, clicking, or dismissing `ContextMenuState`.
pub struct MenuNavOutcome {
    kind: MenuNavKind = MenuNavKind.None,
    item_id: u32 = 0,
    active_node: u32 = NO_MENU_NODE,
    panel_depth: usize = 0,
    dismiss_reason: DismissReason = DismissReason.None,
    consumed: bool = false,

    static fn none(): MenuNavOutcome { return MenuNavOutcome{}; }
}

/// Finds the matching `SubmenuEnd` index for `SubmenuStart` at `start_idx`, or `nodes.len`.
pub fn findSubmenuEnd(nodes: []const MenuNode, start_idx: usize): usize {
    if (start_idx >= nodes.len || !nodes[start_idx].isSubmenuStart()) return start_idx;
    let depth: usize = 1;
    let i = start_idx + 1;
    while (i < nodes.len) : (i += 1) {
        if (nodes[i].isSubmenuStart()) {
            depth += 1;
        } else if (nodes[i].isSubmenuEnd()) {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return nodes.len;
}

/// Advances `cur` to the next direct sibling within `[range_start, range_end)`.
fn nextDirectEntry(nodes: []const MenuNode, cur: usize, range_end: usize): usize {
    if (cur >= range_end) return range_end;
    if (nodes[cur].isSubmenuStart()) {
        const end_i = findSubmenuEnd(nodes, cur);
        return if (end_i < range_end) (end_i + 1) else range_end;
    }
    return cur + 1;
}

/// True when a direct entry node can receive keyboard focus/highlight.
fn isFocusableMenuNode(node: MenuNode): bool {
    if (node.isItem()) return node.enabled;
    if (node.isSubmenuStart()) return true;
    return false;
}

/// Computes the vertical height of a menu panel spanning `[start, end_idx)` direct entries.
fn computePanelHeight(nodes: []const MenuNode, start: usize, end_idx: usize, spec: MenuOpenSpec): f32 {
    let h: f32 = spec.pad_y * 2.0;
    let i = start;
    while (i < end_idx) {
        const node = nodes[i];
        if (node.isLine()) {
            h += spec.line_height;
        } else if (node.isItem() || node.isSubmenuStart()) {
            h += spec.item_height;
        }
        i = nextDirectEntry(nodes, i, end_idx);
    }
    return h;
}

/// Counts direct entries in `[start, end_idx)`.
fn countDirectEntries(nodes: []const MenuNode, start: usize, end_idx: usize): usize {
    let c: usize = 0;
    let i = start;
    while (i < end_idx) {
        if (nodes[i].isItem() || nodes[i].isSubmenuStart() || nodes[i].isLine()) c += 1;
        i = nextDirectEntry(nodes, i, end_idx);
    }
    return c;
}

/// Computes the y-offset of direct entry `target_node` inside `[start, end_idx)`.
fn directEntryOffsetY(nodes: []const MenuNode, start: usize, end_idx: usize, target_node: usize, spec: MenuOpenSpec): f32 {
    let y: f32 = spec.pad_y;
    let i = start;
    while (i < end_idx) {
        if (i == target_node) return y;
        if (nodes[i].isLine()) {
            y += spec.line_height;
        } else if (nodes[i].isItem() || nodes[i].isSubmenuStart()) {
            y += spec.item_height;
        }
        i = nextDirectEntry(nodes, i, end_idx);
    }
    return y;
}

/// Clamps a panel rectangle inside `[0, vp_w] x [0, vp_h]`.
fn clampPanelRect(x: f32, y: f32, w: f32, h: f32, vp_w: f32, vp_h: f32): Rect {
    const sw = nonnegF32(w);
    const sh = nonnegF32(h);
    const max_x = maxF32(0.0, nonnegF32(vp_w) - sw);
    const max_y = maxF32(0.0, nonnegF32(vp_h) - sh);
    const cx = minF32(maxF32(0.0, if (isFiniteF32(x)) x else 0.0), max_x);
    const cy = minF32(maxF32(0.0, if (isFiniteF32(y)) y else 0.0), max_y);
    return Rect.init(cx, cy, sw, sh);
}

/// Complete interactive Context Menu & Submenu Stack state machine.
/// Owns a validated `DecodedMenu` snapshot, open panel stack (up to 9 levels), keyboard
/// navigation (Up/Down/Home/End/Left/Right/Enter/Space/Escape + typeahead + shortcut matching),
/// pointer hit-testing/hover/click/outside-dismiss, and `Ephemera` popup-layer sync.
pub struct ContextMenuState {
    open_flag: bool = false,
    spec: MenuOpenSpec = MenuOpenSpec{},
    snapshot: DecodedMenu,
    panels: [9]MenuPanelState = [MenuPanelState{}; 9],
    panel_len: usize = 0,
    last_activated_id: u32 = 0,
    open_serial: u64 = 0,

    static fn init(alloc: std.mem.Allocator): ContextMenuState {
        return ContextMenuState{
            snapshot: DecodedMenu.init(alloc),
        };
    }

    fn isOpen(): bool { return _.open_flag && _.panel_len > 0; }
    fn panelDepth(): usize { return _.panel_len; }
    fn menuId(): Id { return _.spec.menu_id; }

    fn topPanel(): MenuPanelState? {
        if (!_.isOpen()) return null;
        return _.panels[_.panel_len - 1];
    }

    fn panelAt(depth: usize): MenuPanelState? {
        if (depth >= _.panel_len) return null;
        return _.panels[depth];
    }

    fn activeNode(): u32 {
        if (top := _.topPanel()) return top.active_node;
        return NO_MENU_NODE;
    }

    fn activeItemId(): u32 {
        const idx = _.activeNode();
        if (idx == NO_MENU_NODE || (idx as usize) >= _.snapshot.nodes.len) return 0;
        const n = _.snapshot.nodes.buf[idx as usize];
        return if (n.isItem() && n.enabled) n.id else 0;
    }

    /// Opens the context menu from a `Menu<Msg>` wire snapshot and anchors its root panel.
    fn openFromWire(*_, wire_bytes: []const u8, spec: MenuOpenSpec): bool ! MenuDecodeError {
        let decoded = decodeMenu(_.snapshot.nodes.alloc, wire_bytes)?;
        _.snapshot.~init();
        _.snapshot = move decoded;
        return _.openSnapshot(spec);
    }

    /// Opens directly from a built `Menu<Msg>` without extra allocations beyond wire encoding.
    fn openFromMenu(*_, comptime Msg: type, menu: &Menu<Msg>, spec: MenuOpenSpec, scratch: *OwnedBytes): bool ! MenuDecodeError {
        menu.encode(scratch) catch |e| return mapMenuColErr(e);
        return _.openFromWire(scratch.asSlice(), spec);
    }

    fn openSnapshot(*_, spec: MenuOpenSpec): bool {
        _.spec = spec;
        _.panel_len = 0;
        _.last_activated_id = 0;
        if (_.snapshot.nodes.len == 0) {
            _.open_flag = false;
            return false;
        }
        const nodes = _.snapshot.nodes.asSlice();
        const h = computePanelHeight(nodes, 0, nodes.len, spec);
        const bounds = clampPanelRect(spec.anchor_x, spec.anchor_y, spec.menu_width, h, spec.viewport_w, spec.viewport_h);
        _.panels[0] = MenuPanelState{
            opener_node: NO_MENU_NODE,
            range_start: 0,
            range_end: nodes.len,
            active_node: NO_MENU_NODE,
            bounds: bounds,
            entry_count: countDirectEntries(nodes, 0, nodes.len),
        };
        _.panel_len = 1;
        _.open_flag = true;
        _.open_serial += 1;
        return true;
    }

    /// Dismisses the entire menu stack and returns the outcome.
    fn dismiss(*_, reason: DismissReason): MenuNavOutcome {
        if (!_.isOpen()) return MenuNavOutcome.none();
        _.open_flag = false;
        _.panel_len = 0;
        return MenuNavOutcome{
            kind: MenuNavKind.Dismissed,
            dismiss_reason: reason,
            consumed: true,
        };
    }

    /// Synchronizes this context menu's open root bounds with `Ephemera`'s popup stack.
    fn syncPopupLayer(eph: *Ephemera): bool {
        if (!_.isOpen()) {
            if (!_.spec.menu_id.isNone()) {
                return eph.dismissPopup(_.spec.menu_id).dismissed_count > 0;
            }
            return false;
        }
        // Compute union bounds across all open panels so outside-click dismissal covers submenus.
        let r = _.panels[0].bounds;
        let i: usize = 1;
        while (i < _.panel_len) : (i += 1) {
            const p = _.panels[i].bounds;
            const x0 = minF32(r.x, p.x);
            const y0 = minF32(r.y, p.y);
            const x1 = maxF32(r.x + r.w, p.x + p.w);
            const y1 = maxF32(r.y + r.h, p.y + p.h);
            r = Rect.init(x0, y0, x1 - x0, y1 - y0);
        }
        return eph.pushPopup(PopupLayer{
            id: _.spec.menu_id,
            kind: PopupKind.Menu,
            bounds: r,
            anchor_bounds: Rect.zero(),
            modal: false,
            dismiss_on_escape: true,
            dismiss_on_outside: true,
            restore_focus: _.spec.restore_focus,
        });
    }

    /// Moves highlight forward (`down = true`) or backward (`down = false`) in the active panel,
    /// skipping separators and disabled items and wrapping around.
    fn moveHighlight(*_, down: bool): MenuNavOutcome {
        if (!_.isOpen()) return MenuNavOutcome.none();
        const pi = _.panel_len - 1;
        const p = _.panels[pi];
        const nodes = _.snapshot.nodes.asSlice();
        // Collect focusable direct indices into a small stack buffer (bounded by MAX_MENU_NODES).
        let focusables: [512]u32 = [0; 512];
        let f_len: usize = 0;
        let cur_pos: usize? = null;
        let i = p.range_start;
        while (i < p.range_end) {
            if (isFocusableMenuNode(nodes[i])) {
                if (f_len < 512) {
                    if (p.active_node == (i as u32)) cur_pos = f_len;
                    focusables[f_len] = i as u32;
                    f_len += 1;
                }
            }
            i = nextDirectEntry(nodes, i, p.range_end);
        }
        if (f_len == 0) return MenuNavOutcome{ consumed: true, panel_depth: _.panel_len };
        let next_pos: usize = 0;
        if (cp := cur_pos) {
            next_pos = if (down) ((cp + 1) % f_len) else ((cp + f_len - 1) % f_len);
        } else {
            next_pos = if (down) 0 else (f_len - 1);
        }
        const chosen = focusables[next_pos];
        _.panels[pi].active_node = chosen;
        return MenuNavOutcome{
            kind: MenuNavKind.Moved,
            active_node: chosen,
            panel_depth: _.panel_len,
            consumed: true,
        };
    }

    /// Highlights the first (`first = true`) or last (`first = false`) focusable entry.
    fn moveEdge(*_, first: bool): MenuNavOutcome {
        if (!_.isOpen()) return MenuNavOutcome.none();
        const pi = _.panel_len - 1;
        const p = _.panels[pi];
        const nodes = _.snapshot.nodes.asSlice();
        let chosen: u32 = NO_MENU_NODE;
        let i = p.range_start;
        while (i < p.range_end) {
            if (isFocusableMenuNode(nodes[i])) {
                chosen = i as u32;
                if (first) break;
            }
            i = nextDirectEntry(nodes, i, p.range_end);
        }
        if (chosen == NO_MENU_NODE) return MenuNavOutcome{ consumed: true, panel_depth: _.panel_len };
        _.panels[pi].active_node = chosen;
        return MenuNavOutcome{
            kind: MenuNavKind.Moved,
            active_node: chosen,
            panel_depth: _.panel_len,
            consumed: true,
        };
    }

    /// Opens a submenu for the currently active `SubmenuStart` node (if any).
    fn openActiveSubmenu(*_, select_first: bool): MenuNavOutcome {
        if (!_.isOpen() || _.panel_len >= MAX_OPEN_PANELS) return MenuNavOutcome.none();
        const pi = _.panel_len - 1;
        const p = _.panels[pi];
        if (p.active_node == NO_MENU_NODE) return MenuNavOutcome.none();
        const idx: usize = p.active_node as usize;
        const nodes = _.snapshot.nodes.asSlice();
        if (idx >= nodes.len || !nodes[idx].isSubmenuStart()) return MenuNavOutcome.none();
        const end_idx = findSubmenuEnd(nodes, idx);
        const child_start = idx + 1;
        const child_end = if (end_idx <= nodes.len) end_idx else nodes.len;
        const off_y = directEntryOffsetY(nodes, p.range_start, p.range_end, idx, _.spec);
        const sub_h = computePanelHeight(nodes, child_start, child_end, _.spec);
        // Flip submenu to left of parent panel if right side overflows viewport.
        let sub_x = p.bounds.x + p.bounds.w - _.spec.sub_overlap_x;
        if (sub_x + _.spec.menu_width > _.spec.viewport_w) {
            sub_x = p.bounds.x - _.spec.menu_width + _.spec.sub_overlap_x;
        }
        const sub_y = p.bounds.y + off_y - _.spec.pad_y;
        const sub_bounds = clampPanelRect(sub_x, sub_y, _.spec.menu_width, sub_h, _.spec.viewport_w, _.spec.viewport_h);
        let initial_active: u32 = NO_MENU_NODE;
        if (select_first) {
            let j = child_start;
            while (j < child_end) {
                if (isFocusableMenuNode(nodes[j])) {
                    initial_active = j as u32;
                    break;
                }
                j = nextDirectEntry(nodes, j, child_end);
            }
        }
        _.panels[_.panel_len] = MenuPanelState{
            opener_node: p.active_node,
            range_start: child_start,
            range_end: child_end,
            active_node: initial_active,
            bounds: sub_bounds,
            entry_count: countDirectEntries(nodes, child_start, child_end),
        };
        _.panel_len += 1;
        return MenuNavOutcome{
            kind: MenuNavKind.OpenedSubmenu,
            active_node: initial_active,
            panel_depth: _.panel_len,
            consumed: true,
        };
    }

    /// Closes the innermost submenu panel, returning focus to its opener node.
    fn closeSubmenu(*_): MenuNavOutcome {
        if (!_.isOpen() || _.panel_len <= 1) return MenuNavOutcome.none();
        _.panel_len -= 1;
        const top = _.panels[_.panel_len - 1];
        return MenuNavOutcome{
            kind: MenuNavKind.ClosedSubmenu,
            active_node: top.active_node,
            panel_depth: _.panel_len,
            consumed: true,
        };
    }

    /// Activates the currently highlighted item (dismissing the menu) or opens its submenu.
    fn activateActive(*_): MenuNavOutcome {
        if (!_.isOpen()) return MenuNavOutcome.none();
        const top = _.panels[_.panel_len - 1];
        if (top.active_node == NO_MENU_NODE) return MenuNavOutcome{ consumed: true, panel_depth: _.panel_len };
        const idx: usize = top.active_node as usize;
        const nodes = _.snapshot.nodes.asSlice();
        if (idx >= nodes.len) return MenuNavOutcome{ consumed: true, panel_depth: _.panel_len };
        const node = nodes[idx];
        if (node.isSubmenuStart()) {
            return _.openActiveSubmenu(true);
        }
        if (node.isItem() && node.enabled) {
            _.last_activated_id = node.id;
            _.open_flag = false;
            _.panel_len = 0;
            return MenuNavOutcome{
                kind: MenuNavKind.Activated,
                item_id: node.id,
                active_node: idx as u32,
                panel_depth: 0,
                consumed: true,
            };
        }
        return MenuNavOutcome{ consumed: true, panel_depth: _.panel_len };
    }

    /// Matches a keyboard shortcut chord against all enabled items in the menu snapshot.
    fn matchShortcut(chord: KeyChord): u32? {
        if (chord.isNone()) return null;
        const nodes = _.snapshot.nodes.asSlice();
        let i: usize = 0;
        while (i < nodes.len) : (i += 1) {
            const n = nodes[i];
            if (!n.isItem() || !n.enabled) continue;
            if (c := n.chord) {
                if (c.eql(chord)) return n.id;
            }
        }
        return null;
    }

    /// Typeahead jump: finds the next focusable entry in the active panel whose label starts
    /// with ASCII case-folded `ch`.
    fn jumpTypeahead(*_, ch: u32): MenuNavOutcome {
        if (!_.isOpen() || ch == 0 || ch > 0x7F) return MenuNavOutcome.none();
        const needle: u8 = if (ch >= 0x41 && ch <= 0x5A) ((ch + 32) as u8) else (ch as u8);
        const pi = _.panel_len - 1;
        const p = _.panels[pi];
        const nodes = _.snapshot.nodes.asSlice();
        const bytes = _.snapshot.label_bytes.asSlice();
        let first_match: u32 = NO_MENU_NODE;
        let after_active: u32 = NO_MENU_NODE;
        let passed_active = p.active_node == NO_MENU_NODE;
        let i = p.range_start;
        while (i < p.range_end) {
            if (isFocusableMenuNode(nodes[i])) {
                const lbl = nodes[i].labelIn(bytes);
                if (lbl.len > 0) {
                    const c0 = lbl[0];
                    const folded: u8 = if (c0 >= 0x41 && c0 <= 0x5A) (c0 + 32) else c0;
                    if (folded == needle) {
                        if (first_match == NO_MENU_NODE) first_match = i as u32;
                        if (passed_active && after_active == NO_MENU_NODE) after_active = i as u32;
                    }
                }
            }
            if ((i as u32) == p.active_node) passed_active = true;
            i = nextDirectEntry(nodes, i, p.range_end);
        }
        const chosen = if (after_active != NO_MENU_NODE) after_active else first_match;
        if (chosen == NO_MENU_NODE) return MenuNavOutcome{ consumed: true, panel_depth: _.panel_len };
        _.panels[pi].active_node = chosen;
        return MenuNavOutcome{
            kind: MenuNavKind.Moved,
            active_node: chosen,
            panel_depth: _.panel_len,
            consumed: true,
        };
    }

    /// Processes a keyboard event while the context menu is open.
    fn onKey(*_, key: KeyIn, mods: Mods): MenuNavOutcome {
        if (!_.isOpen()) return MenuNavOutcome.none();
        if (key.kind == KeyKind.Escape) {
            if (_.panel_len > 1) return _.closeSubmenu();
            return _.dismiss(DismissReason.Escape);
        }
        if (key.kind == KeyKind.Down) return _.moveHighlight(true);
        if (key.kind == KeyKind.Up) return _.moveHighlight(false);
        if (key.kind == KeyKind.Home) return _.moveEdge(true);
        if (key.kind == KeyKind.End) return _.moveEdge(false);
        if (key.kind == KeyKind.Right) return _.openActiveSubmenu(true);
        if (key.kind == KeyKind.Left) {
            if (_.panel_len > 1) return _.closeSubmenu();
            return MenuNavOutcome{ consumed: true, panel_depth: _.panel_len };
        }
        if (key.kind == KeyKind.Enter || key.kind == KeyKind.Space) {
            return _.activateActive();
        }
        // Check registered menu shortcuts when modifiers are held.
        if (mods.cmd || mods.ctrl || mods.opt) {
            const chord = keys(key, mods);
            if (hit_id := _.matchShortcut(chord)) {
                _.last_activated_id = hit_id;
                _.open_flag = false;
                _.panel_len = 0;
                return MenuNavOutcome{
                    kind: MenuNavKind.Activated,
                    item_id: hit_id,
                    panel_depth: 0,
                    consumed: true,
                };
            }
        }
        if (key.kind == KeyKind.Char && !mods.cmd && !mods.ctrl && !mods.opt) {
            return _.jumpTypeahead(key.code);
        }
        return MenuNavOutcome{ consumed: true, panel_depth: _.panel_len };
    }

    /// Hit-tests `(px, py)` against open panels top-down and returns `(panel_idx, node_idx)`.
    fn hitPanel(px: f32, py: f32): usize? {
        if (!_.isOpen() || !isFiniteF32(px) || !isFiniteF32(py)) return null;
        let i = _.panel_len;
        while (i > 0) {
            i -= 1;
            if (_.panels[i].bounds.contains(px, py)) return i;
        }
        return null;
    }

    fn hitEntryInPanel(panel_idx: usize, py: f32): u32 {
        const p = _.panels[panel_idx];
        const nodes = _.snapshot.nodes.asSlice();
        let y = p.bounds.y + _.spec.pad_y;
        let i = p.range_start;
        while (i < p.range_end) {
            const h: f32 = if (nodes[i].isLine()) _.spec.line_height else _.spec.item_height;
            if (py >= y && py < y + h) {
                return if (isFocusableMenuNode(nodes[i])) (i as u32) else NO_MENU_NODE;
            }
            y += h;
            i = nextDirectEntry(nodes, i, p.range_end);
        }
        return NO_MENU_NODE;
    }

    /// Updates hover highlight and opens/closes child submenus on pointer motion.
    fn onPointerMove(*_, px: f32, py: f32): MenuNavOutcome {
        if (!_.isOpen()) return MenuNavOutcome.none();
        const pi_opt = _.hitPanel(px, py);
        if (pi_opt == null) return MenuNavOutcome.none();
        const pi = pi_opt.?;
        const hit_node = _.hitEntryInPanel(pi, py);
        // Trim any deeper submenu panels if hovering a different row in an ancestor panel.
        if (pi + 1 < _.panel_len && _.panels[pi + 1].opener_node != hit_node) {
            _.panel_len = pi + 1;
        }
        const prev = _.panels[pi].active_node;
        _.panels[pi].active_node = hit_node;
        if (hit_node != NO_MENU_NODE && _.snapshot.nodes.buf[hit_node as usize].isSubmenuStart()) {
            const already_open = pi + 1 < _.panel_len && _.panels[pi + 1].opener_node == hit_node;
            if (!already_open) {
                return _.openActiveSubmenu(false);
            }
        }
        if (prev != hit_node) {
            return MenuNavOutcome{
                kind: MenuNavKind.Moved,
                active_node: hit_node,
                panel_depth: _.panel_len,
                consumed: true,
            };
        }
        return MenuNavOutcome{ consumed: true, active_node: hit_node, panel_depth: _.panel_len };
    }

    /// Handles pointer press: clicks an entry, opens a submenu, or dismisses on outside click.
    fn onPointerDown(*_, px: f32, py: f32): MenuNavOutcome {
        if (!_.isOpen()) return MenuNavOutcome.none();
        const pi_opt = _.hitPanel(px, py);
        if (pi_opt == null) {
            return _.dismiss(DismissReason.OutsidePointer);
        }
        const pi = pi_opt.?;
        const hit_node = _.hitEntryInPanel(pi, py);
        if (pi + 1 < _.panel_len && _.panels[pi + 1].opener_node != hit_node) {
            _.panel_len = pi + 1;
        }
        _.panels[pi].active_node = hit_node;
        if (hit_node == NO_MENU_NODE) {
            return MenuNavOutcome{ consumed: true, panel_depth: _.panel_len };
        }
        return _.activateActive();
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.snapshot.~init(); }
}

/// Convenience factory for `Menu<Msg>`.
pub fn createMenu<Msg>(alloc: std.mem.Allocator): Menu<Msg> {
    return Menu<Msg>.init(alloc);
}
