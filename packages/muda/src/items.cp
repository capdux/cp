// Menu Items, PredefinedMenuItem, Submenu, Menu, ContextMenu, and MenuSnapshot
// Ported from crates.io/muda@0.22.2/src/{items/,context_menu.rs,snapshot.rs}
const std = @import("std");
import { MudaError, MenuId, MenuCounter, MenuEventChannel } from "./error.cp";
import { AboutMetadata, MudaRgbaIcon, NativeIcon } from "./about_metadata.cp";
import { Accelerator } from "./accelerator.cp";

let g_menu_counter = MenuCounter.init(1000);

pub enum MenuItemKind: u8 {
    Normal,
    Check,
    Icon,
    Predefined,
    Submenu,
}

pub enum PredefinedKind: u8 {
    Separator,
    Copy,
    Cut,
    Paste,
    SelectAll,
    Undo,
    Redo,
    Minimize,
    Maximize,
    Fullscreen,
    Hide,
    HideOthers,
    ShowAll,
    CloseWindow,
    Quit,
    About,
    Services,
    BringAllToFront,
}

pub fn defaultPredefinedText(kind: PredefinedKind): []const u8 {
    return switch (kind) {
        .Separator => "---",
        .Copy => "Copy",
        .Cut => "Cut",
        .Paste => "Paste",
        .SelectAll => "Select All",
        .Undo => "Undo",
        .Redo => "Redo",
        .Minimize => "Minimize",
        .Maximize => "Maximize",
        .Fullscreen => "Toggle Full Screen",
        .Hide => "Hide",
        .HideOthers => "Hide Others",
        .ShowAll => "Show All",
        .CloseWindow => "Close Window",
        .Quit => "Quit",
        .About => "About",
        .Services => "Services",
        .BringAllToFront => "Bring All to Front",
    };
}

/// Unified menu tree node supporting Normal, Check, Icon, Predefined, and nested Submenu items.
pub struct MenuNode {
    pub id: MenuId,
    pub kind: MenuItemKind,
    pub text: []u8,
    pub enabled: bool,
    pub checked: bool,
    pub accelerator: Accelerator?,
    pub predefined_kind: PredefinedKind?,
    pub native_icon: NativeIcon?,
    pub rgba_icon: MudaRgbaIcon?,
    pub about_metadata: AboutMetadata?,
    pub children: std.ArrayList(MenuNode),

    pub static fn normal(
        allocator: std.mem.Allocator,
        id: ([]const u8)?,
        text: []const u8,
        enabled: bool,
        accel: Accelerator?,
    ): !MenuNode {
        const mid = if (s := id) try MenuId.init(allocator, s) else try MenuId.fromCounter(allocator, &g_menu_counter);
        errdefer {
            let m = mid;
            m.deinit(allocator);
        }
        return MenuNode {
            id: mid,
            kind: MenuItemKind.Normal,
            text: try unsafe { allocator.dupe(u8, text) },
            enabled: enabled,
            checked: false,
            accelerator: accel,
            predefined_kind: null,
            native_icon: null,
            rgba_icon: null,
            about_metadata: null,
            children: .empty,
        };
    }

    pub static fn check(
        allocator: std.mem.Allocator,
        id: ([]const u8)?,
        text: []const u8,
        enabled: bool,
        checked: bool,
        accel: Accelerator?,
    ): !MenuNode {
        let node = try MenuNode.normal(allocator, id, text, enabled, accel);
        node.kind = MenuItemKind.Check;
        node.checked = checked;
        return node;
    }

    pub static fn iconItem(
        allocator: std.mem.Allocator,
        id: ([]const u8)?,
        text: []const u8,
        enabled: bool,
        icon: MudaRgbaIcon?,
        native: NativeIcon?,
        accel: Accelerator?,
    ): !MenuNode {
        let node = try MenuNode.normal(allocator, id, text, enabled, accel);
        node.kind = MenuItemKind.Icon;
        node.native_icon = native;
        if (ic := icon) {
            node.rgba_icon = try ic.clone(allocator);
        }
        return node;
    }

    pub static fn predefined(
        allocator: std.mem.Allocator,
        kind: PredefinedKind,
        custom_text: ([]const u8)?,
        about: AboutMetadata?,
    ): !MenuNode {
        const label = custom_text orelse defaultPredefinedText(kind);
        let node = try MenuNode.normal(allocator, null, label, true, null);
        node.kind = MenuItemKind.Predefined;
        node.predefined_kind = kind;
        if (ab := about) {
            node.about_metadata = try ab.clone(allocator);
        }
        return node;
    }

    pub static fn submenu(
        allocator: std.mem.Allocator,
        id: ([]const u8)?,
        text: []const u8,
        enabled: bool,
    ): !MenuNode {
        let node = try MenuNode.normal(allocator, id, text, enabled, null);
        node.kind = MenuItemKind.Submenu;
        return node;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.id.deinit(allocator);
        unsafe { allocator.free(_.text); }
        if (_.rgba_icon != null) _.rgba_icon.?.deinit(allocator);
        if (_.about_metadata != null) _.about_metadata.?.deinit(allocator);
        for (*ch of _.children.items) ch.deinit(allocator);
        _.children.deinit(allocator);
    }

    pub fn append(*_, allocator: std.mem.Allocator, child: MenuNode): !void {
        try _.children.append(allocator, child);
    }

    pub fn insert(*_, allocator: std.mem.Allocator, index: usize, child: MenuNode): !void {
        if (index > _.children.items.len) return MudaError.IndexOutOfBounds;
        try _.children.insert(allocator, index, child);
    }

    pub fn removeAt(*_, allocator: std.mem.Allocator, index: usize): !void {
        if (index >= _.children.items.len) return MudaError.IndexOutOfBounds;
        let removed = _.children.orderedRemove(index);
        removed.deinit(allocator);
    }

    pub fn setText(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, text) };
        unsafe { allocator.free(_.text); }
        _.text = dup;
    }

    pub fn setEnabled(*_, enabled: bool) {
        _.enabled = enabled;
    }

    pub fn setChecked(*_, checked: bool) {
        _.checked = checked;
    }

    pub fn setAccelerator(*_, accel: Accelerator?) {
        _.accelerator = accel;
    }

    pub fn totalItemCount(): usize {
        let count: usize = 1;
        for (ch of _.children.items) {
            count += ch.totalItemCount();
        }
        return count;
    }

    pub fn findByIdMut(*_, target_id: []const u8): (*MenuNode)? {
        if (_.id.eqlStr(target_id)) return _;
        let i: usize = 0;
        while (i < _.children.items.len) : (i += 1) {
            if (found := _.children.items[i].findByIdMut(target_id)) {
                return found;
            }
        }
        return null;
    }
}

/// Top-level application menu bar or context menu (`muda::Menu`).
pub struct Menu {
    pub id: MenuId,
    pub items: std.ArrayList(MenuNode),
    pub attached_hwnd: usize,
    pub is_macos_app_menu: bool,

    pub static fn init(allocator: std.mem.Allocator): !Menu {
        return Menu {
            id: try MenuId.fromCounter(allocator, &g_menu_counter),
            items: .empty,
            attached_hwnd: 0,
            is_macos_app_menu: false,
        };
    }

    pub static fn withId(allocator: std.mem.Allocator, id: []const u8): !Menu {
        return Menu {
            id: try MenuId.init(allocator, id),
            items: .empty,
            attached_hwnd: 0,
            is_macos_app_menu: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.id.deinit(allocator);
        for (*it of _.items.items) it.deinit(allocator);
        _.items.deinit(allocator);
    }

    pub fn append(*_, allocator: std.mem.Allocator, item: MenuNode): !void {
        try _.items.append(allocator, item);
    }

    pub fn prepend(*_, allocator: std.mem.Allocator, item: MenuNode): !void {
        try _.items.insert(allocator, 0, item);
    }

    pub fn insert(*_, allocator: std.mem.Allocator, index: usize, item: MenuNode): !void {
        if (index > _.items.items.len) return MudaError.IndexOutOfBounds;
        try _.items.insert(allocator, index, item);
    }

    pub fn removeAt(*_, allocator: std.mem.Allocator, index: usize): !void {
        if (index >= _.items.items.len) return MudaError.IndexOutOfBounds;
        let removed = _.items.orderedRemove(index);
        removed.deinit(allocator);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn totalNodes(): usize {
        let total: usize = 0;
        for (it of _.items.items) total += it.totalItemCount();
        return total;
    }

    pub fn findByIdMut(*_, target_id: []const u8): (*MenuNode)? {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (found := _.items.items[i].findByIdMut(target_id)) {
                return found;
            }
        }
        return null;
    }

    /// Trigger a menu item by ID (toggles Check items automatically and emits MenuEvent).
    pub fn activateItem(*_, allocator: std.mem.Allocator, target_id: []const u8, channel: *MenuEventChannel): !bool {
        if (node := _.findByIdMut(target_id)) {
            if (!node.enabled) return false;
            if (node.kind == MenuItemKind.Check) {
                node.checked = !node.checked;
            }
            try channel.send(allocator, node.id.asStr());
            return true;
        }
        return MudaError.ItemNotFound;
    }
}

/// Immutable snapshot entry of a menu hierarchy (`muda::snapshot`).
pub struct SnapshotEntry {
    pub id: []u8,
    pub kind: MenuItemKind,
    pub text: []u8,
    pub enabled: bool,
    pub checked: bool,
    pub depth: u32,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.id); }
        unsafe { allocator.free(_.text); }
    }
}

pub struct MenuSnapshot {
    pub entries: std.ArrayList(SnapshotEntry),

    pub static fn capture(allocator: std.mem.Allocator, menu: Menu): !MenuSnapshot {
        let out: std.ArrayList(SnapshotEntry) = .empty;
        errdefer {
            for (*e of out.items) e.deinit(allocator);
            out.deinit(allocator);
        }
        for (item of menu.items.items) {
            try captureRecursive(allocator, item, 0, &out);
        }
        return MenuSnapshot { entries: out };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(allocator);
        _.entries.deinit(allocator);
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}

fn captureRecursive(
    allocator: std.mem.Allocator,
    node: MenuNode,
    depth: u32,
    out: *std.ArrayList(SnapshotEntry),
): !void {
    try out.append(allocator, SnapshotEntry {
        id: try unsafe { allocator.dupe(u8, node.id.asStr()) },
        kind: node.kind,
        text: try unsafe { allocator.dupe(u8, node.text) },
        enabled: node.enabled,
        checked: node.checked,
        depth: depth,
    });
    for (ch of node.children.items) {
        try captureRecursive(allocator, ch, depth + 1, out);
    }
}
