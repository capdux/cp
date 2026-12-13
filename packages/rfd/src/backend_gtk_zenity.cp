// Linux GTK3 and GTK4 FileDialog / MessageDialog backends + Zenity CLI backend
// Ported from crates.io/rfd@0.18.0/src/backend/{gtk3,gtk4,linux/zenity.rs}
const std = @import("std");
import {
    RfdError,
    FileFilter,
    DialogOperation,
    MessageLevel,
    MessageButtonsKind,
    MessageDialogResult,
} from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";
import { MessageDialogConfig } from "./message_dialog.cp";

pub const GTK_RESPONSE_NONE: i32 = -1;
pub const GTK_RESPONSE_REJECT: i32 = -2;
pub const GTK_RESPONSE_ACCEPT: i32 = -3;
pub const GTK_RESPONSE_DELETE_EVENT: i32 = -4;
pub const GTK_RESPONSE_OK: i32 = -5;
pub const GTK_RESPONSE_CANCEL: i32 = -6;
pub const GTK_RESPONSE_CLOSE: i32 = -7;
pub const GTK_RESPONSE_YES: i32 = -8;
pub const GTK_RESPONSE_NO: i32 = -9;

pub enum GtkFileChooserAction: i32 {
    Open = 0,
    Save = 1,
    SelectFolder = 2,
    CreateFolder = 3,
}

pub enum GtkMessageType: i32 {
    Info = 0,
    Warning = 1,
    Question = 2,
    Error = 3,
    Other = 4,
}

pub struct GtkFilterSpec {
    pub name: []u8,
    pub patterns: std.ArrayList([]u8),

    pub static fn fromFileFilter(allocator: std.mem.Allocator, f: FileFilter): !GtkFilterSpec {
        const nm = try allocator.dupe(u8, f.name);
        errdefer allocator.free(nm);
        let pats: std.ArrayList([]u8) = .empty;
        errdefer {
            for (p of pats.items) allocator.free(p);
            pats.deinit(allocator);
        }
        for (ext of f.extensions.items) {
            const pat = if (std.mem.eql(u8, ext, "*"))
                try allocator.dupe(u8, "*")
            else
                try std.fmt.allocPrint(allocator, "*.{s}", .{ext});
            try pats.append(allocator, pat);
        }
        return GtkFilterSpec { name: nm, patterns: pats };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.name);
        for (p of _.patterns.items) allocator.free(p);
        _.patterns.deinit(allocator);
    }
}

/// GTK3 GtkFileChooserNative / GTK4 GtkFileDialog specification.
pub struct GtkFileDialogSpec {
    pub is_gtk4: bool,
    pub action: GtkFileChooserAction,
    pub title: []u8,
    pub accept_label: []const u8,
    pub cancel_label: []const u8,
    pub select_multiple: bool,
    pub modal: bool,
    pub create_folders: bool,
    pub show_hidden: bool,
    pub initial_folder: ([]u8)?,
    pub initial_name: ([]u8)?,
    pub filters: std.ArrayList(GtkFilterSpec),

    pub static fn build(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig, is_gtk4: bool): !GtkFileDialogSpec {
        const action: GtkFileChooserAction = switch (op) {
            .PickFile, .PickFiles => GtkFileChooserAction.Open,
            .SaveFile => GtkFileChooserAction.Save,
            .PickFolder, .PickFolders => GtkFileChooserAction.SelectFolder,
        };
        const accept_lbl: []const u8 = switch (op) {
            .SaveFile => "_Save",
            .PickFolder, .PickFolders => "_Select",
            else => "_Open",
        };
        const title_str = try allocator.dupe(u8, cfg.title orelse (if (op == DialogOperation.SaveFile) "Save File" else "Open File"));
        errdefer allocator.free(title_str);

        let folder: ([]u8)? = null;
        if (d := cfg.starting_directory) folder = try allocator.dupe(u8, d);
        errdefer if (s := folder) allocator.free(s);

        let name: ([]u8)? = null;
        if (n := cfg.file_name) name = try allocator.dupe(u8, n);
        errdefer if (s := name) allocator.free(s);

        let filters: std.ArrayList(GtkFilterSpec) = .empty;
        errdefer {
            for (*fs of filters.items) fs.deinit(allocator);
            filters.deinit(allocator);
        }
        for (f of cfg.filters.items) {
            try filters.append(allocator, try GtkFilterSpec.fromFileFilter(allocator, f));
        }

        return GtkFileDialogSpec {
            is_gtk4: is_gtk4,
            action: action,
            title: title_str,
            accept_label: accept_lbl,
            cancel_label: "_Cancel",
            select_multiple: op == DialogOperation.PickFiles or op == DialogOperation.PickFolders,
            modal: cfg.parent.isPresent(),
            create_folders: cfg.can_create_directories orelse true,
            show_hidden: cfg.show_hidden_files orelse false,
            initial_folder: folder,
            initial_name: name,
            filters: filters,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.title);
        if (s := _.initial_folder) allocator.free(s);
        if (s := _.initial_name) allocator.free(s);
        for (*fs of _.filters.items) fs.deinit(allocator);
        _.filters.deinit(allocator);
    }

    pub static fn mapMessageType(level: MessageLevel): GtkMessageType {
        return switch (level) {
            .Info => GtkMessageType.Info,
            .Warning => GtkMessageType.Warning,
            .Error => GtkMessageType.Error,
        };
    }

    pub static fn mapResponseToResult(allocator: std.mem.Allocator, response_id: i32, cfg: MessageDialogConfig): !MessageDialogResult {
        if (response_id == GTK_RESPONSE_OK or response_id == GTK_RESPONSE_ACCEPT) {
            if (cfg.buttons.kind == MessageButtonsKind.OkCustom or cfg.buttons.kind == MessageButtonsKind.OkCancelCustom) {
                return MessageDialogResult.custom(allocator, cfg.buttons.primaryLabel());
            }
            return MessageDialogResult.ok();
        }
        if (response_id == GTK_RESPONSE_YES) {
            if (cfg.buttons.kind == MessageButtonsKind.YesNoCancelCustom) {
                return MessageDialogResult.custom(allocator, cfg.buttons.primaryLabel());
            }
            return MessageDialogResult.yes();
        }
        if (response_id == GTK_RESPONSE_NO) {
            if (cfg.buttons.kind == MessageButtonsKind.YesNoCancelCustom) {
                return MessageDialogResult.custom(allocator, cfg.buttons.secondaryLabel() orelse "No");
            }
            return MessageDialogResult.no();
        }
        return MessageDialogResult.cancel();
    }
}

/// Linux Zenity CLI argument builder & output parser (`rfd/src/backend/linux/zenity.rs`).
pub struct ZenityCommand {
    pub args: std.ArrayList([]u8),

    pub static fn buildFileDialog(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig): !ZenityCommand {
        let args: std.ArrayList([]u8) = .empty;
        errdefer {
            for (a of args.items) allocator.free(a);
            args.deinit(allocator);
        }
        try args.append(allocator, try allocator.dupe(u8, "zenity"));
        try args.append(allocator, try allocator.dupe(u8, "--file-selection"));

        if (op == DialogOperation.SaveFile) {
            try args.append(allocator, try allocator.dupe(u8, "--save"));
            try args.append(allocator, try allocator.dupe(u8, "--confirm-overwrite"));
        }
        if (op == DialogOperation.PickFolder or op == DialogOperation.PickFolders) {
            try args.append(allocator, try allocator.dupe(u8, "--directory"));
        }
        if (op == DialogOperation.PickFiles or op == DialogOperation.PickFolders) {
            try args.append(allocator, try allocator.dupe(u8, "--multiple"));
            try args.append(allocator, try allocator.dupe(u8, "--separator=\n"));
        }
        if (t := cfg.title) {
            try args.append(allocator, try std.fmt.allocPrint(allocator, "--title={s}", .{t}));
        }
        if (cfg.starting_directory != null or cfg.file_name != null) {
            const full = try cfg.resolveDefaultSavePath(allocator);
            defer allocator.free(full);
            try args.append(allocator, try std.fmt.allocPrint(allocator, "--filename={s}", .{full}));
        }
        for (f of cfg.filters.items) {
            const globs = try f.formatGlobList(allocator, " ");
            defer allocator.free(globs);
            try args.append(allocator, try std.fmt.allocPrint(allocator, "--file-filter={s} | {s}", .{ f.name, globs }));
        }
        return ZenityCommand { args: args };
    }

    pub static fn buildMessageDialog(allocator: std.mem.Allocator, cfg: MessageDialogConfig): !ZenityCommand {
        let args: std.ArrayList([]u8) = .empty;
        errdefer {
            for (a of args.items) allocator.free(a);
            args.deinit(allocator);
        }
        try args.append(allocator, try allocator.dupe(u8, "zenity"));
        const mode_flag: []const u8 = switch (cfg.buttons.kind) {
            .YesNo, .YesNoCancel, .YesNoCancelCustom, .OkCancel, .OkCancelCustom => "--question",
            else => switch (cfg.level) {
                .Info => "--info",
                .Warning => "--warning",
                .Error => "--error",
            },
        };
        try args.append(allocator, try allocator.dupe(u8, mode_flag));
        if (cfg.title.len > 0) {
            try args.append(allocator, try std.fmt.allocPrint(allocator, "--title={s}", .{cfg.title}));
        }
        if (cfg.description.len > 0) {
            try args.append(allocator, try std.fmt.allocPrint(allocator, "--text={s}", .{cfg.description}));
        }
        return ZenityCommand { args: args };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (a of _.args.items) allocator.free(a);
        _.args.deinit(allocator);
    }

    pub fn argCount(): usize {
        return _.args.items.len;
    }

    /// Parse newline-delimited zenity stdout into individual paths.
    pub static fn parseStdoutPaths(allocator: std.mem.Allocator, stdout: []const u8): !std.ArrayList([]u8) {
        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (p of out.items) allocator.free(p);
            out.deinit(allocator);
        }
        let it = std.mem.splitScalar(u8, stdout, '\n');
        while (line := it.next()) {
            const trimmed = std.mem.trim(u8, line, " \r\t");
            if (trimmed.len > 0) {
                try out.append(allocator, try allocator.dupe(u8, trimmed));
            }
        }
        return out;
    }
}
