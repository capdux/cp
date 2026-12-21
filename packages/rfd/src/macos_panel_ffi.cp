// macOS AppKit panel_ffi: NSURL, NSPopUpButton accessory format selector, NSAlert, NSWindow sheets
// Ported from crates.io/rfd@0.18.0/src/backend/macos/{file_dialog/panel_ffi.rs,utils/user_alert.rs,message_dialog.rs}
const std = @import("std");
import { ManagedVec } from "cap:col";

import { RfdError, FileFilter, MessageLevel, MessageButtonsKind } from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";
import { MessageDialogConfig } from "./message_dialog.cp";
import { NSAlertStyle, extensionToUtType } from "./backend_macos.cp";

pub struct NsUrl {
    pub raw_path: []u8,
    pub is_file_url: bool,
    pub is_directory: bool,

    pub static fn fileUrlWithPath(allocator: std.mem.Allocator, path: []const u8, is_dir: bool): !NsUrl {
        if (path.len == 0) return RfdError.InvalidPath;
        return NsUrl {
            raw_path: try unsafe { allocator.dupe(u8, path) },
            is_file_url: true,
            is_directory: is_dir,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.raw_path); }
    }

    pub fn lastPathComponent(): []const u8 {
        let end = _.raw_path.len;
        while (end > 1 and _.raw_path[end - 1] == '/') end -= 1;
        let i = end;
        while (i > 0) {
            i -= 1;
            if (_.raw_path[i] == '/') return _.raw_path[i + 1 .. end];
        }
        return _.raw_path[0..end];
    }

    pub fn pathExtension(): ([]const u8)? {
        const comp = _.lastPathComponent();
        let i = comp.len;
        while (i > 0) {
            i -= 1;
            if (comp[i] == '.') {
                if (i == 0 or i + 1 >= comp.len) return null;
                return comp[i + 1 ..];
            }
        }
        return null;
    }

    pub fn toAbsoluteUri(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(allocator, "file://{s}", .{_.raw_path});
    }

    pub fn clone(allocator: std.mem.Allocator): !NsUrl {
        return NsUrl {
            raw_path: try unsafe { allocator.dupe(u8, _.raw_path) },
            is_file_url: _.is_file_url,
            is_directory: _.is_directory,
        };
    }
}

/// Option entry inside the macOS NSSavePanel format selector NSPopUpButton accessory view.
pub struct SaveFormatMenuItem {
    pub title: []u8,
    pub primary_ext: []u8,
    pub ut_type: []u8,

    pub static fn init(allocator: std.mem.Allocator, title: []const u8, ext: []const u8): !SaveFormatMenuItem {
        const t = try unsafe { allocator.dupe(u8, title) };
        errdefer { unsafe { allocator.free(t); } }
        const e = try unsafe { allocator.dupe(u8, ext) };
        errdefer { unsafe { allocator.free(e); } }
        const u = try unsafe { allocator.dupe(u8, extensionToUtType(ext)) };
        return SaveFormatMenuItem { title: t, primary_ext: e, ut_type: u };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.title); }
        unsafe { allocator.free(_.primary_ext); }
        unsafe { allocator.free(_.ut_type); }
    }
}

/// Accessory view controller for macOS NSSavePanel when 2+ filters are registered.
pub struct NsSaveFormatAccessory {
    pub label: []u8,
    pub items: std.ArrayList(SaveFormatMenuItem),
    pub selected_index: usize,
    pub current_file_name: []u8,

    pub static fn fromConfig(allocator: std.mem.Allocator, cfg: FileDialogConfig): !NsSaveFormatAccessory {
        const lbl = try unsafe { allocator.dupe(u8, cfg.format_label orelse "Format:") };
        errdefer { unsafe { allocator.free(lbl); } }
        const fname = try unsafe { allocator.dupe(u8, cfg.file_name orelse "Untitled") };
        errdefer { unsafe { allocator.free(fname); } }
        let items = ManagedVec<SaveFormatMenuItem>.init(allocator);
        errdefer {
            for (*it of items.items) it.deinit(allocator);
            items.deinit();
        }
        for (f of cfg.filters.items) {
            const primary = if (f.extensions.items.len > 0) f.extensions.items[0] else "*";
            try items.push(try SaveFormatMenuItem.init(allocator, f.name, primary));
        }
        return NsSaveFormatAccessory {
            label: lbl,
            items: items,
            selected_index: 0,
            current_file_name: fname,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.label); }
        unsafe { allocator.free(_.current_file_name); }
        for (*it of _.items.items) it.deinit(allocator);
        _.items.deinit(allocator);
    }

    /// Select a new format index and automatically rewrite the NSSavePanel filename extension.
    pub fn selectFormat(*_, allocator: std.mem.Allocator, index: usize): !void {
        if (index >= _.items.items.len) return RfdError.InvalidFilter;
        _.selected_index = index;
        const ext = _.items.items[index].primary_ext;
        if (std.mem.eql(u8, ext, "*")) return;

        let stem = _.current_file_name;
        let i = stem.len;
        while (i > 0) {
            i -= 1;
            if (stem[i] == '.') {
                if (i > 0) stem = stem[0..i];
                break;
            }
        }
        const updated = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ stem, ext });
        unsafe { allocator.free(_.current_file_name); }
        _.current_file_name = updated;
    }

    pub fn selectedExtension(): ([]const u8)? {
        if (_.selected_index >= _.items.items.len) return null;
        return _.items.items[_.selected_index].primary_ext;
    }
}

pub enum NsModalPresentation: u8 {
    StandaloneModal,
    WindowSheetModal,
}

/// Full macOS NSAlert builder mirroring `rfd/src/backend/macos/utils/user_alert.rs`.
pub struct NsAlertBuilder {
    pub style: NSAlertStyle,
    pub message_text: []u8,
    pub informative_text: []u8,
    pub buttons: std.ArrayList([]u8),
    pub presentation: NsModalPresentation,
    pub parent_ns_view: usize,
    pub shows_suppression_button: bool,

    pub static fn fromMessageConfig(allocator: std.mem.Allocator, cfg: MessageDialogConfig): !NsAlertBuilder {
        const msg = try unsafe { allocator.dupe(u8, cfg.title) };
        errdefer { unsafe { allocator.free(msg); } }
        const info = try unsafe { allocator.dupe(u8, cfg.description) };
        errdefer { unsafe { allocator.free(info); } }
        let btns = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (b of btns.items) unsafe { allocator.free(b); }
            btns.deinit();
        }
        try btns.push(try unsafe { allocator.dupe(u8, cfg.buttons.primaryLabel()) });
        if (sec := cfg.buttons.secondaryLabel()) {
            try btns.push(try unsafe { allocator.dupe(u8, sec) });
        }
        if (can := cfg.buttons.cancelLabel()) {
            try btns.push(try unsafe { allocator.dupe(u8, can) });
        }
        const style: NSAlertStyle = switch (cfg.level) {
            .Info => NSAlertStyle.Informational,
            .Warning => NSAlertStyle.Warning,
            .Error => NSAlertStyle.Critical,
        };
        return NsAlertBuilder {
            style: style,
            message_text: msg,
            informative_text: info,
            buttons: btns,
            presentation: if (cfg.parent.isPresent()) NsModalPresentation.WindowSheetModal else NsModalPresentation.StandaloneModal,
            parent_ns_view: cfg.parent.handle,
            shows_suppression_button: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.message_text); }
        unsafe { allocator.free(_.informative_text); }
        for (b of _.buttons.items) unsafe { allocator.free(b); }
        _.buttons.deinit(allocator);
    }

    pub fn buttonCount(): usize {
        return _.buttons.items.len;
    }

    pub fn buttonLabelAt(idx: usize): ([]const u8)? {
        if (idx >= _.buttons.items.len) return null;
        return _.buttons.items[idx];
    }
}

/// macOS App Sandbox security-scoped URL access guard.
pub struct SecurityScopedAccess {
    pub url: NsUrl,
    pub active: bool,
    pub start_count: usize,
    pub stop_count: usize,

    pub static fn init(allocator: std.mem.Allocator, path: []const u8): !SecurityScopedAccess {
        return SecurityScopedAccess {
            url: try NsUrl.fileUrlWithPath(allocator, path, false),
            active: false,
            start_count: 0,
            stop_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.active) {
            _.stopAccessing();
        }
        _.url.deinit(allocator);
    }

    pub fn startAccessing(*_): bool {
        if (!_.active) {
            _.active = true;
            _.start_count += 1;
        }
        return true;
    }

    pub fn stopAccessing(*_) {
        if (_.active) {
            _.active = false;
            _.stop_count += 1;
        }
    }
}
