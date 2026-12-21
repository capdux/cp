// Linux KSNI StatusNotifierItem & com.canonical.dbusmenu D-Bus protocol layer
// Ported from crates.io/tray-icon@0.28.0/src/platform_impl/ksni/{mod.rs,menu.rs,util.rs}
const std = @import("std");
import { TrayIconError } from "./error.cp";
import { DbusMenuItem, DbusMenuItemKind } from "./platform_linux.cp";

pub const SNI_BUS_INTERFACE: []const u8 = "org.kde.StatusNotifierItem";
pub const SNI_WATCHER_BUS: []const u8 = "org.kde.StatusNotifierWatcher";
pub const SNI_WATCHER_PATH: []const u8 = "/StatusNotifierWatcher";
pub const SNI_OBJECT_PATH: []const u8 = "/StatusNotifierItem";
pub const DBUSMENU_INTERFACE: []const u8 = "com.canonical.dbusmenu";
pub const DBUSMENU_OBJECT_PATH: []const u8 = "/MenuBar";

pub enum KsniSignalKind: u8 {
    NewTitle,
    NewIcon,
    NewAttentionIcon,
    NewOverlayIcon,
    NewToolTip,
    NewStatus,
    LayoutUpdated,
    ItemsPropertiesUpdated,
}

pub enum KsniStatus: u8 {
    Passive,
    Active,
    NeedsAttention,
}

pub fn ksniStatusStr(status: KsniStatus): []const u8 {
    return switch (status) {
        .Passive => "Passive",
        .Active => "Active",
        .NeedsAttention => "NeedsAttention",
    };
}

pub enum KsniCategory: u8 {
    ApplicationStatus,
    Communications,
    SystemServices,
    Hardware,
}

pub fn ksniCategoryStr(cat: KsniCategory): []const u8 {
    return switch (cat) {
        .ApplicationStatus => "ApplicationStatus",
        .Communications => "Communications",
        .SystemServices => "SystemServices",
        .Hardware => "Hardware",
    };
}

pub struct KsniToolTip {
    pub icon_name: []u8,
    pub title: []u8,
    pub description: []u8,

    pub static fn init(allocator: std.mem.Allocator, title: []const u8, description: []const u8): !KsniToolTip {
        const iname = try unsafe { allocator.dupe(u8, "") };
        errdefer { unsafe { allocator.free(iname); } }
        const t = try unsafe { allocator.dupe(u8, title) };
        errdefer { unsafe { allocator.free(t); } }
        const d = try unsafe { allocator.dupe(u8, description) };
        return KsniToolTip {
            icon_name: iname,
            title: t,
            description: d,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.icon_name); }
        unsafe { allocator.free(_.title); }
        unsafe { allocator.free(_.description); }
    }
}

pub struct KsniSignal {
    pub kind: KsniSignalKind,
    pub revision: u32,
    pub parent_id: i32,
    pub payload: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.payload); }
    }
}

/// D-Bus `com.canonical.dbusmenu` GetLayout projection node.
pub struct DbusLayoutNode {
    pub id: i32,
    pub kind_str: []const u8,
    pub label: []u8,
    pub enabled: bool,
    pub visible: bool,
    pub toggle_type: []const u8,
    pub toggle_state: i32,
    pub depth: u32,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.label); }
    }
}

/// Full KSNI D-Bus service protocol state machine (Watcher registration, signals, GetLayout, Event).
pub struct KsniProtocolService {
    pub service_name: []u8,
    pub category: KsniCategory,
    pub status: KsniStatus,
    pub id_prop: []u8,
    pub title_prop: []u8,
    pub tooltip: KsniToolTip,
    pub menu_revision: u32,
    pub registered_with_watcher: bool,
    pub signals: std.ArrayList(KsniSignal),
    pub clicked_menu_ids: std.ArrayList(i32),

    pub static fn init(allocator: std.mem.Allocator, pid: u32, index: u32, id: []const u8): !KsniProtocolService {
        const sname = try std.fmt.allocPrint(allocator, "org.kde.StatusNotifierItem-{d}-{d}", .{ pid, index });
        errdefer { unsafe { allocator.free(sname); } }
        const idp = try unsafe { allocator.dupe(u8, id) };
        errdefer { unsafe { allocator.free(idp); } }
        const titlep = try unsafe { allocator.dupe(u8, "") };
        errdefer { unsafe { allocator.free(titlep); } }
        const tip = try KsniToolTip.init(allocator, "", "");
        return KsniProtocolService {
            service_name: sname,
            category: KsniCategory.ApplicationStatus,
            status: KsniStatus.Active,
            id_prop: idp,
            title_prop: titlep,
            tooltip: tip,
            menu_revision: 1,
            registered_with_watcher: false,
            signals: .empty,
            clicked_menu_ids: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.service_name); }
        unsafe { allocator.free(_.id_prop); }
        unsafe { allocator.free(_.title_prop); }
        _.tooltip.deinit(allocator);
        for (*sig of _.signals.items) {
            sig.deinit(allocator);
        }
        _.signals.deinit(allocator);
        _.clicked_menu_ids.deinit(allocator);
    }

    pub fn registerWithWatcher(*_, allocator: std.mem.Allocator): !void {
        _.registered_with_watcher = true;
        try _.emitSignal(allocator, KsniSignalKind.NewStatus, 0, ksniStatusStr(_.status));
    }

    pub fn emitSignal(*_, allocator: std.mem.Allocator, kind: KsniSignalKind, parent_id: i32, payload: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, payload) };
        try _.signals.append(allocator, KsniSignal {
            kind: kind,
            revision: _.menu_revision,
            parent_id: parent_id,
            payload: dup,
        });
    }

    pub fn setStatus(*_, allocator: std.mem.Allocator, status: KsniStatus): !void {
        _.status = status;
        try _.emitSignal(allocator, KsniSignalKind.NewStatus, 0, ksniStatusStr(status));
    }

    pub fn setTitle(*_, allocator: std.mem.Allocator, title: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, title) };
        unsafe { allocator.free(_.title_prop); }
        _.title_prop = dup;
        try _.emitSignal(allocator, KsniSignalKind.NewTitle, 0, title);
    }

    pub fn setToolTip(*_, allocator: std.mem.Allocator, title: []const u8, description: []const u8): !void {
        const next_tip = try KsniToolTip.init(allocator, title, description);
        _.tooltip.deinit(allocator);
        _.tooltip = next_tip;
        try _.emitSignal(allocator, KsniSignalKind.NewToolTip, 0, title);
    }

    pub fn notifyLayoutUpdated(*_, allocator: std.mem.Allocator, parent_id: i32): !void {
        _.menu_revision += 1;
        try _.emitSignal(allocator, KsniSignalKind.LayoutUpdated, parent_id, "layout");
    }

    /// Handle D-Bus `com.canonical.dbusmenu.Event(id, event_id, data, timestamp)`.
    pub fn handleMenuEvent(*_, allocator: std.mem.Allocator, item_id: i32, event_id: []const u8): !bool {
        if (std.mem.eql(u8, event_id, "clicked")) {
            try _.clicked_menu_ids.append(allocator, item_id);
            return true;
        }
        return false;
    }

    /// Flatten a DbusMenuItem hierarchy up to `max_depth` for `GetLayout` serialization.
    pub static fn collectLayout(
        allocator: std.mem.Allocator,
        items: []const DbusMenuItem,
        max_depth: u32,
    ): !std.ArrayList(DbusLayoutNode) {
        let out: std.ArrayList(DbusLayoutNode) = .empty;
        errdefer {
            for (*n of out.items) {
                n.deinit(allocator);
            }
            out.deinit(allocator);
        }
        try collectLayoutRecursive(allocator, items, 0, max_depth, &out);
        return out;
    }

    pub fn signalCount(): usize {
        return _.signals.items.len;
    }
}

fn collectLayoutRecursive(
    allocator: std.mem.Allocator,
    items: []const DbusMenuItem,
    depth: u32,
    max_depth: u32,
    out: *std.ArrayList(DbusLayoutNode),
): !void {
    if (depth > max_depth) return;
    for (item of items) {
        const kind_str: []const u8 = switch (item.kind) {
            .Separator => "separator",
            else => "standard",
        };
        const toggle_type: []const u8 = if (item.kind == DbusMenuItemKind.Checkmark) "checkmark" else "";
        const toggle_state: i32 = if (item.kind == DbusMenuItemKind.Checkmark) (if (item.checked) 1 else 0) else -1;
        try out.append(allocator, DbusLayoutNode {
            id: item.id,
            kind_str: kind_str,
            label: try unsafe { allocator.dupe(u8, item.label) },
            enabled: item.enabled,
            visible: item.visible,
            toggle_type: toggle_type,
            toggle_state: toggle_state,
            depth: depth,
        });
        if (item.children.items.len > 0 and depth < max_depth) {
            try collectLayoutRecursive(allocator, item.children.items, depth + 1, max_depth, out);
        }
    }
}
