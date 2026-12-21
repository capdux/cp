// Source: crates.io/cursor-icon@1.2.0 (https://github.com/rust-windowing/cursor-icon, MIT OR Apache-2.0 OR Zlib) | Upstream LOC: 460 -> CP LOC: 402 (87.4%)
//
// The cross platform cursor icon type.
//
// This type is intended to be used as a standard interoperability type between
// GUI frameworks in order to convey the cursor icon type.
//
// This file contains a portion of the CSS Basic User Interface Module Level 3
// specification (https://www.w3.org/TR/css-ui-3/#cursor).
// Copyright (c) 2018-2023 W3C (MIT, ERCIM, Keio, Beihang).
//
// Ported 1:1 from Rust `cursor-icon` 1.2.0 to pure CP.
const std = @import("std");

/// Error set returned when parsing a `CursorIcon` string fails.
pub error CursorIconError {
    /// Failed to parse cursor icon from string.
    ParseError,
}

/// An error value which could be returned when parsing `CursorIcon`.
///
/// Mirrors Rust `cursor_icon::ParseError`.
pub struct ParseError {
    /// Return the human-readable error message.
    pub static fn message(): []const u8 {
        return "failed to parse cursor icon";
    }

    /// Format this error into an allocated string.
    pub fn display(allocator: std.mem.Allocator): ![]u8 {
        return unsafe { allocator.dupe(u8, ParseError.message()) };
    }

    /// Equality comparison (all `ParseError` values are equal).
    pub fn eql(other: ParseError): bool {
        * = other;
        return true;
    }
}

// Static alternative-name tables for legacy Xcursor themes.
const ALT_EMPTY: [0][]const u8 = [];
const ALT_DEFAULT: [4][]const u8 = ["left_ptr", "arrow", "top_left_arrow", "left_arrow"];
const ALT_HELP: [2][]const u8 = ["question_arrow", "whats_this"];
const ALT_POINTER: [4][]const u8 = ["hand2", "hand1", "hand", "pointing_hand"];
const ALT_PROGRESS: [2][]const u8 = ["left_ptr_watch", "half-busy"];
const ALT_WAIT: [1][]const u8 = ["watch"];
const ALT_CELL: [1][]const u8 = ["plus"];
const ALT_CROSSHAIR: [1][]const u8 = ["cross"];
const ALT_TEXT: [2][]const u8 = ["xterm", "ibeam"];
const ALT_ALIAS: [1][]const u8 = ["link"];
const ALT_NO_DROP: [1][]const u8 = ["circle"];
const ALT_NOT_ALLOWED: [2][]const u8 = ["crossed_circle", "forbidden"];
const ALT_GRAB: [2][]const u8 = ["openhand", "fleur"];
const ALT_GRABBING: [1][]const u8 = ["closedhand"];
const ALT_E_RESIZE: [1][]const u8 = ["right_side"];
const ALT_N_RESIZE: [1][]const u8 = ["top_side"];
const ALT_NE_RESIZE: [1][]const u8 = ["top_right_corner"];
const ALT_NW_RESIZE: [1][]const u8 = ["top_left_corner"];
const ALT_S_RESIZE: [1][]const u8 = ["bottom_side"];
const ALT_SE_RESIZE: [1][]const u8 = ["bottom_right_corner"];
const ALT_SW_RESIZE: [1][]const u8 = ["bottom_left_corner"];
const ALT_W_RESIZE: [1][]const u8 = ["left_side"];
const ALT_EW_RESIZE: [2][]const u8 = ["h_double_arrow", "size_hor"];
const ALT_NS_RESIZE: [2][]const u8 = ["v_double_arrow", "size_ver"];
const ALT_NESW_RESIZE: [2][]const u8 = ["fd_double_arrow", "size_bdiag"];
const ALT_NWSE_RESIZE: [2][]const u8 = ["bd_double_arrow", "size_fdiag"];
const ALT_COL_RESIZE: [3][]const u8 = ["split_h", "h_double_arrow", "sb_h_double_arrow"];
const ALT_ROW_RESIZE: [3][]const u8 = ["split_v", "v_double_arrow", "sb_v_double_arrow"];
const ALT_ALL_SCROLL: [1][]const u8 = ["size_all"];
const ALT_DND_ASK: [1][]const u8 = ["copy"];
const ALT_ALL_RESIZE: [1][]const u8 = ["move"];

/// Describes the appearance of the (usually mouse) cursor icon.
///
/// The names are taken from the CSS W3C specification:
/// https://www.w3.org/TR/css-ui-3/#cursor
pub enum CursorIcon {
    /// The platform-dependent default cursor. Often rendered as arrow.
    Default,

    /// A context menu is available for the object under the cursor. Often
    /// rendered as an arrow with a small menu-like graphic next to it.
    ContextMenu,

    /// Help is available for the object under the cursor. Often rendered as a
    /// question mark or a balloon.
    Help,

    /// The cursor is a pointer that indicates a link. Often rendered as the
    /// backside of a hand with the index finger extended.
    Pointer,

    /// A progress indicator. The program is performing some processing, but is
    /// different from `CursorIcon.Wait` in that the user may still interact
    /// with the program.
    Progress,

    /// Indicates that the program is busy and the user should wait. Often
    /// rendered as a watch or hourglass.
    Wait,

    /// Indicates that a cell or set of cells may be selected. Often rendered as
    /// a thick plus-sign with a dot in the middle.
    Cell,

    /// A simple crosshair (e.g., short line segments resembling a "+" sign).
    /// Often used to indicate a two dimensional bitmap selection mode.
    Crosshair,

    /// Indicates text that may be selected. Often rendered as an I-beam.
    Text,

    /// Indicates vertical-text that may be selected. Often rendered as a
    /// horizontal I-beam.
    VerticalText,

    /// Indicates an alias of/shortcut to something is to be created. Often
    /// rendered as an arrow with a small curved arrow next to it.
    Alias,

    /// Indicates something is to be copied. Often rendered as an arrow with a
    /// small plus sign next to it.
    Copy,

    /// Indicates something is to be moved.
    Move,

    /// Indicates that the dragged item cannot be dropped at the current cursor
    /// location. Often rendered as a hand or pointer with a small circle with a
    /// line through it.
    NoDrop,

    /// Indicates that the requested action will not be carried out. Often
    /// rendered as a circle with a line through it.
    NotAllowed,

    /// Indicates that something can be grabbed (dragged to be moved). Often
    /// rendered as the backside of an open hand.
    Grab,

    /// Indicates that something is being grabbed (dragged to be moved). Often
    /// rendered as the backside of a hand with fingers closed mostly out of
    /// view.
    Grabbing,

    /// The east border to be moved.
    EResize,

    /// The north border to be moved.
    NResize,

    /// The north-east corner to be moved.
    NeResize,

    /// The north-west corner to be moved.
    NwResize,

    /// The south border to be moved.
    SResize,

    /// The south-east corner to be moved.
    SeResize,

    /// The south-west corner to be moved.
    SwResize,

    /// The west border to be moved.
    WResize,

    /// The east and west borders to be moved.
    EwResize,

    /// The south and north borders to be moved.
    NsResize,

    /// The north-east and south-west corners to be moved.
    NeswResize,

    /// The north-west and south-east corners to be moved.
    NwseResize,

    /// Indicates that the item/column can be resized horizontally. Often
    /// rendered as arrows pointing left and right with a vertical bar
    /// separating them.
    ColResize,

    /// Indicates that the item/row can be resized vertically. Often rendered as
    /// arrows pointing up and down with a horizontal bar separating them.
    RowResize,

    /// Indicates that something can be scrolled in any direction. Often
    /// rendered as arrows pointing up, down, left, and right with a dot in the
    /// middle.
    AllScroll,

    /// Indicates that something can be zoomed in. Often rendered as a
    /// magnifying glass with a "+" in the center of the glass.
    ZoomIn,

    /// Indicates that something can be zoomed out. Often rendered as a
    /// magnifying glass with a "-" in the center of the glass.
    ZoomOut,

    /// Indicates that the user will select the action that will be carried out.
    ///
    /// This is a non-standard extension of the W3C standard used in freedesktop
    /// cursor icon themes.
    DndAsk,

    /// Indicates that something can be moved or resized in any direction.
    ///
    /// This is a non-standard extension of the W3C standard used in freedesktop
    /// cursor icon themes.
    AllResize,

    /// Return the default cursor icon (`CursorIcon.Default`).
    pub static fn default(): CursorIcon {
        return CursorIcon.Default;
    }

    /// The name of the cursor icon as defined in the W3C standard.
    /// Non-standard cursors such as "DndAsk" and "AllResize" are translated as
    /// "dnd-ask" and "all-resize" respectively.
    ///
    /// This name most of the time could be passed as is to cursor loading
    /// libraries on X11/Wayland and could be used as-is on web.
    pub fn name(): []const u8 {
        switch (_) {
            .Default => return "default",
            .ContextMenu => return "context-menu",
            .Help => return "help",
            .Pointer => return "pointer",
            .Progress => return "progress",
            .Wait => return "wait",
            .Cell => return "cell",
            .Crosshair => return "crosshair",
            .Text => return "text",
            .VerticalText => return "vertical-text",
            .Alias => return "alias",
            .Copy => return "copy",
            .Move => return "move",
            .NoDrop => return "no-drop",
            .NotAllowed => return "not-allowed",
            .Grab => return "grab",
            .Grabbing => return "grabbing",
            .EResize => return "e-resize",
            .NResize => return "n-resize",
            .NeResize => return "ne-resize",
            .NwResize => return "nw-resize",
            .SResize => return "s-resize",
            .SeResize => return "se-resize",
            .SwResize => return "sw-resize",
            .WResize => return "w-resize",
            .EwResize => return "ew-resize",
            .NsResize => return "ns-resize",
            .NeswResize => return "nesw-resize",
            .NwseResize => return "nwse-resize",
            .ColResize => return "col-resize",
            .RowResize => return "row-resize",
            .AllScroll => return "all-scroll",
            .ZoomIn => return "zoom-in",
            .ZoomOut => return "zoom-out",
            .DndAsk => return "dnd-ask",
            .AllResize => return "all-resize",
        }
    }

    /// A list of alternative names for the cursor icon as commonly found in
    /// legacy Xcursor themes.
    ///
    /// This should only be used as a fallback in case the cursor theme does not
    /// adhere to the W3C standard.
    pub fn altNames(): []const []const u8 {
        switch (_) {
            .Default => return &ALT_DEFAULT,
            .ContextMenu => return &ALT_EMPTY,
            .Help => return &ALT_HELP,
            .Pointer => return &ALT_POINTER,
            .Progress => return &ALT_PROGRESS,
            .Wait => return &ALT_WAIT,
            .Cell => return &ALT_CELL,
            .Crosshair => return &ALT_CROSSHAIR,
            .Text => return &ALT_TEXT,
            .VerticalText => return &ALT_EMPTY,
            .Alias => return &ALT_ALIAS,
            .Copy => return &ALT_EMPTY,
            .Move => return &ALT_EMPTY,
            .NoDrop => return &ALT_NO_DROP,
            .NotAllowed => return &ALT_NOT_ALLOWED,
            .Grab => return &ALT_GRAB,
            .Grabbing => return &ALT_GRABBING,
            .EResize => return &ALT_E_RESIZE,
            .NResize => return &ALT_N_RESIZE,
            .NeResize => return &ALT_NE_RESIZE,
            .NwResize => return &ALT_NW_RESIZE,
            .SResize => return &ALT_S_RESIZE,
            .SeResize => return &ALT_SE_RESIZE,
            .SwResize => return &ALT_SW_RESIZE,
            .WResize => return &ALT_W_RESIZE,
            .EwResize => return &ALT_EW_RESIZE,
            .NsResize => return &ALT_NS_RESIZE,
            .NeswResize => return &ALT_NESW_RESIZE,
            .NwseResize => return &ALT_NWSE_RESIZE,
            .ColResize => return &ALT_COL_RESIZE,
            .RowResize => return &ALT_ROW_RESIZE,
            .AllScroll => return &ALT_ALL_SCROLL,
            .ZoomIn => return &ALT_EMPTY,
            .ZoomOut => return &ALT_EMPTY,
            .DndAsk => return &ALT_DND_ASK,
            .AllResize => return &ALT_ALL_RESIZE,
        }
    }

    /// Format this cursor icon as its W3C display name (allocated).
    pub fn display(allocator: std.mem.Allocator): ![]u8 {
        return unsafe { allocator.dupe(u8, _.name()) };
    }

    /// Parse a string slice into `CursorIcon`.
    ///
    /// The `icon_name` is a lower kebab case `CursorIcon` variant name, e.g.
    /// `nesw-resize`. Matches Rust `FromStr for CursorIcon`.
    pub static fn fromStr(icon_name: []const u8): !CursorIcon {
        if (std.mem.eql(u8, icon_name, "default")) return CursorIcon.Default;
        if (std.mem.eql(u8, icon_name, "context-menu")) return CursorIcon.ContextMenu;
        if (std.mem.eql(u8, icon_name, "help")) return CursorIcon.Help;
        if (std.mem.eql(u8, icon_name, "pointer")) return CursorIcon.Pointer;
        if (std.mem.eql(u8, icon_name, "progress")) return CursorIcon.Progress;
        if (std.mem.eql(u8, icon_name, "wait")) return CursorIcon.Wait;
        if (std.mem.eql(u8, icon_name, "cell")) return CursorIcon.Cell;
        if (std.mem.eql(u8, icon_name, "crosshair")) return CursorIcon.Crosshair;
        if (std.mem.eql(u8, icon_name, "text")) return CursorIcon.Text;
        if (std.mem.eql(u8, icon_name, "vertical-text")) return CursorIcon.VerticalText;
        if (std.mem.eql(u8, icon_name, "alias")) return CursorIcon.Alias;
        if (std.mem.eql(u8, icon_name, "copy")) return CursorIcon.Copy;
        if (std.mem.eql(u8, icon_name, "move")) return CursorIcon.Move;
        if (std.mem.eql(u8, icon_name, "no-drop")) return CursorIcon.NoDrop;
        if (std.mem.eql(u8, icon_name, "not-allowed")) return CursorIcon.NotAllowed;
        if (std.mem.eql(u8, icon_name, "grab")) return CursorIcon.Grab;
        if (std.mem.eql(u8, icon_name, "grabbing")) return CursorIcon.Grabbing;
        if (std.mem.eql(u8, icon_name, "e-resize")) return CursorIcon.EResize;
        if (std.mem.eql(u8, icon_name, "n-resize")) return CursorIcon.NResize;
        if (std.mem.eql(u8, icon_name, "ne-resize")) return CursorIcon.NeResize;
        if (std.mem.eql(u8, icon_name, "nw-resize")) return CursorIcon.NwResize;
        if (std.mem.eql(u8, icon_name, "s-resize")) return CursorIcon.SResize;
        if (std.mem.eql(u8, icon_name, "se-resize")) return CursorIcon.SeResize;
        if (std.mem.eql(u8, icon_name, "sw-resize")) return CursorIcon.SwResize;
        if (std.mem.eql(u8, icon_name, "w-resize")) return CursorIcon.WResize;
        if (std.mem.eql(u8, icon_name, "ew-resize")) return CursorIcon.EwResize;
        if (std.mem.eql(u8, icon_name, "ns-resize")) return CursorIcon.NsResize;
        if (std.mem.eql(u8, icon_name, "nesw-resize")) return CursorIcon.NeswResize;
        if (std.mem.eql(u8, icon_name, "nwse-resize")) return CursorIcon.NwseResize;
        if (std.mem.eql(u8, icon_name, "col-resize")) return CursorIcon.ColResize;
        if (std.mem.eql(u8, icon_name, "row-resize")) return CursorIcon.RowResize;
        if (std.mem.eql(u8, icon_name, "all-scroll")) return CursorIcon.AllScroll;
        if (std.mem.eql(u8, icon_name, "zoom-in")) return CursorIcon.ZoomIn;
        if (std.mem.eql(u8, icon_name, "zoom-out")) return CursorIcon.ZoomOut;
        return CursorIconError.ParseError;
    }
}

/// All 36 defined `CursorIcon` variants in declaration order.
pub const ALL_CURSOR_ICONS: [36]CursorIcon = [
    CursorIcon.Default,
    CursorIcon.ContextMenu,
    CursorIcon.Help,
    CursorIcon.Pointer,
    CursorIcon.Progress,
    CursorIcon.Wait,
    CursorIcon.Cell,
    CursorIcon.Crosshair,
    CursorIcon.Text,
    CursorIcon.VerticalText,
    CursorIcon.Alias,
    CursorIcon.Copy,
    CursorIcon.Move,
    CursorIcon.NoDrop,
    CursorIcon.NotAllowed,
    CursorIcon.Grab,
    CursorIcon.Grabbing,
    CursorIcon.EResize,
    CursorIcon.NResize,
    CursorIcon.NeResize,
    CursorIcon.NwResize,
    CursorIcon.SResize,
    CursorIcon.SeResize,
    CursorIcon.SwResize,
    CursorIcon.WResize,
    CursorIcon.EwResize,
    CursorIcon.NsResize,
    CursorIcon.NeswResize,
    CursorIcon.NwseResize,
    CursorIcon.ColResize,
    CursorIcon.RowResize,
    CursorIcon.AllScroll,
    CursorIcon.ZoomIn,
    CursorIcon.ZoomOut,
    CursorIcon.DndAsk,
    CursorIcon.AllResize,
];
