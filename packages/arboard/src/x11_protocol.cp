// arboard::x11_protocol — X11 ICCCM SelectionRequest/SelectionNotify/SelectionClear state machine & Atom interner
const std = @import("std");
import { ArboardError, LinuxClipboardKind } from "./common.cp";
import { X11Atoms } from "./linux_x11.cp";

/// X11 numeric Atom identifier (`xcb_atom_t`).
pub const X11Atom = u32;

/// Entry in an X11 atom intern table (`xcb_intern_atom`).
pub struct InternedAtom {
    pub id: X11Atom,
    pub name: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }
}

/// Deterministic X11 atom interner (`AtomTable`) pre-populated with ICCCM/EWMH clipboard atoms.
pub struct AtomTable {
    pub atoms: std.ArrayList(InternedAtom),
    pub next_id: X11Atom,

    pub static fn init(allocator: std.mem.Allocator): !AtomTable {
        let tbl = AtomTable{
            .atoms = .empty,
            .next_id = 1,
        };
        errdefer tbl.deinit(allocator);
        * = try tbl.intern(allocator, X11Atoms.CLIPBOARD);
        * = try tbl.intern(allocator, X11Atoms.PRIMARY);
        * = try tbl.intern(allocator, X11Atoms.SECONDARY);
        * = try tbl.intern(allocator, X11Atoms.TARGETS);
        * = try tbl.intern(allocator, X11Atoms.TIMESTAMP);
        * = try tbl.intern(allocator, X11Atoms.INCR);
        * = try tbl.intern(allocator, X11Atoms.UTF8_STRING);
        * = try tbl.intern(allocator, X11Atoms.STRING);
        * = try tbl.intern(allocator, X11Atoms.TEXT_PLAIN_UTF8);
        * = try tbl.intern(allocator, X11Atoms.TEXT_HTML);
        * = try tbl.intern(allocator, X11Atoms.IMAGE_PNG);
        * = try tbl.intern(allocator, X11Atoms.TEXT_URI_LIST);
        * = try tbl.intern(allocator, X11Atoms.PASSWORD_MANAGER_HINT);
        return tbl;
    }

    pub fn intern(*_, allocator: std.mem.Allocator, name: []const u8): !X11Atom {
        for (a of _.atoms.items) {
            if (std.mem.eql(u8, a.name, name)) return a.id;
        }
        const id = _.next_id;
        _.next_id += 1;
        try _.atoms.append(allocator, .{
            .id = id,
            .name = try unsafe { allocator.dupe(u8, name) },
        });
        return id;
    }

    pub fn getName(id: X11Atom): ([]const u8)? {
        for (a of _.atoms.items) {
            if (a.id == id) return a.name;
        }
        return null;
    }

    pub fn lookup(name: []const u8): X11Atom? {
        for (a of _.atoms.items) {
            if (std.mem.eql(u8, a.name, name)) return a.id;
        }
        return null;
    }

    pub fn count(): usize {
        return _.atoms.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.atoms.items.len) : (i += 1) _.atoms.items[i].deinit(allocator);
        _.atoms.deinit(allocator);
    }
}

/// X11 `SelectionRequestEvent` sent by a requestor window to the selection owner.
pub struct SelectionRequestEvent {
    pub time: u32,
    pub owner_window: u32,
    pub requestor_window: u32,
    pub selection: X11Atom,
    pub target: X11Atom,
    pub property: X11Atom,
}

/// X11 `SelectionNotifyEvent` reply sent back to the requestor window.
pub struct SelectionNotifyEvent {
    pub time: u32,
    pub requestor_window: u32,
    pub selection: X11Atom,
    pub target: X11Atom,
    pub property: X11Atom, // 0 (`XCB_ATOM_NONE`) indicates refusal

    pub fn succeeded(): bool {
        return _.property != 0;
    }
}

/// ICCCM selection target negotiation helper for text targets (prefers `UTF8_STRING` > `text/plain;charset=utf-8` > `STRING`).
pub fn negotiateX11TextTarget(available_targets: []const []const u8): ([]const u8)? {
    const preferred: [3][]const u8 = .{
        X11Atoms.UTF8_STRING,
        X11Atoms.TEXT_PLAIN_UTF8,
        X11Atoms.STRING,
    };
    for (pref of preferred) {
        for (avail of available_targets) {
            if (std.mem.eql(u8, avail, pref)) return pref;
        }
    }
    return null;
}

/// ICCCM selection target negotiation helper for image targets (`image/png` > `image/bmp` > `image/tiff`).
pub fn negotiateX11ImageTarget(available_targets: []const []const u8): ([]const u8)? {
    const preferred: [3][]const u8 = .{
        X11Atoms.IMAGE_PNG,
        "image/bmp",
        "image/tiff",
    };
    for (pref of preferred) {
        for (avail of available_targets) {
            if (std.mem.eql(u8, avail, pref)) return pref;
        }
    }
    return null;
}

/// Tracked selection ownership state for an X11 background clipboard daemon thread.
pub struct X11OwnerState {
    pub window_id: u32,
    pub kind: LinuxClipboardKind,
    pub owns_selection: bool,
    pub acquired_timestamp: u32,
    pub requests_served: u64,
    pub requests_refused: u64,

    pub static fn init(window_id: u32, kind: LinuxClipboardKind): X11OwnerState {
        return .{
            .window_id = window_id,
            .kind = kind,
            .owns_selection = false,
            .acquired_timestamp = 0,
            .requests_served = 0,
            .requests_refused = 0,
        };
    }

    pub fn acquire(*_, timestamp: u32) {
        _.owns_selection = true;
        _.acquired_timestamp = timestamp;
    }

    pub fn onSelectionClear(*_) {
        _.owns_selection = false;
    }

    pub fn handleRequest(*_, req: SelectionRequestEvent, target_supported: bool): SelectionNotifyEvent {
        if (!_.owns_selection or !target_supported) {
            _.requests_refused += 1;
            return .{
                .time = req.time,
                .requestor_window = req.requestor_window,
                .selection = req.selection,
                .target = req.target,
                .property = 0,
            };
        }
        _.requests_served += 1;
        return .{
            .time = req.time,
            .requestor_window = req.requestor_window,
            .selection = req.selection,
            .target = req.target,
            .property = if (req.property != 0) req.property else req.target,
        };
    }
}

/// Parse an X11 `DISPLAY` string (e.g. `":0"`, `":1.0"`, `"localhost:10.0"`) into display and screen numbers.
pub struct ParsedX11Display {
    pub display_num: u32,
    pub screen_num: u32,
}

pub fn parseX11DisplayString(display: []const u8): !ParsedX11Display {
    const colon = std.mem.lastIndexOfScalar(u8, display, ':') orelse return ArboardError.ClipboardNotSupported;
    const after = display[colon + 1 ..];
    if (after.len == 0) return ArboardError.ClipboardNotSupported;
    if (dot := std.mem.indexOfScalar(u8, after, '.')) {
        const d = std.fmt.parseInt(u32, after[0..dot], 10) catch return ArboardError.ClipboardNotSupported;
        const s = std.fmt.parseInt(u32, after[dot + 1 ..], 10) catch return ArboardError.ClipboardNotSupported;
        return .{ .display_num = d, .screen_num = s };
    }
    const d = std.fmt.parseInt(u32, after, 10) catch return ArboardError.ClipboardNotSupported;
    return .{ .display_num = d, .screen_num = 0 };
}
