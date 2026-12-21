// macOS AppKit NSOpenPanel / NSSavePanel / NSAlert / UTType extension mapping
// Ported from crates.io/rfd@0.18.0/src/backend/macos/
const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    DialogOperation,
    MessageLevel,
    MessageButtonsKind,
    MessageDialogResult,
} from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";
import { MessageDialogConfig } from "./message_dialog.cp";

pub const NS_MODAL_RESPONSE_OK: i64 = 1;
pub const NS_MODAL_RESPONSE_CANCEL: i64 = 0;
pub const NS_ALERT_FIRST_BUTTON_RETURN: i64 = 1000;
pub const NS_ALERT_SECOND_BUTTON_RETURN: i64 = 1001;
pub const NS_ALERT_THIRD_BUTTON_RETURN: i64 = 1002;

pub enum NSAlertStyle: u8 {
    Warning = 0,
    Informational = 1,
    Critical = 2,
}

/// Map common file extensions to Apple Uniform Type Identifiers (UTType).
pub fn extensionToUtType(ext: []const u8): []const u8 {
    if (std.ascii.eqlIgnoreCase(ext, "txt")) return "public.plain-text";
    if (std.ascii.eqlIgnoreCase(ext, "md") or std.ascii.eqlIgnoreCase(ext, "markdown")) return "net.daringfireball.markdown";
    if (std.ascii.eqlIgnoreCase(ext, "json")) return "public.json";
    if (std.ascii.eqlIgnoreCase(ext, "xml")) return "public.xml";
    if (std.ascii.eqlIgnoreCase(ext, "html") or std.ascii.eqlIgnoreCase(ext, "htm")) return "public.html";
    if (std.ascii.eqlIgnoreCase(ext, "css")) return "public.css";
    if (std.ascii.eqlIgnoreCase(ext, "js") or std.ascii.eqlIgnoreCase(ext, "mjs")) return "com.netscape.javascript-source";
    if (std.ascii.eqlIgnoreCase(ext, "ts")) return "public.source-code";
    if (std.ascii.eqlIgnoreCase(ext, "rs") or std.ascii.eqlIgnoreCase(ext, "cp") or std.ascii.eqlIgnoreCase(ext, "zig")) return "public.source-code";
    if (std.ascii.eqlIgnoreCase(ext, "c") or std.ascii.eqlIgnoreCase(ext, "h")) return "public.c-source";
    if (std.ascii.eqlIgnoreCase(ext, "cpp") or std.ascii.eqlIgnoreCase(ext, "hpp")) return "public.c-plus-plus-source";
    if (std.ascii.eqlIgnoreCase(ext, "py")) return "public.python-script";
    if (std.ascii.eqlIgnoreCase(ext, "sh")) return "public.shell-script";
    if (std.ascii.eqlIgnoreCase(ext, "yaml") or std.ascii.eqlIgnoreCase(ext, "yml")) return "public.yaml";
    if (std.ascii.eqlIgnoreCase(ext, "toml")) return "public.data";
    if (std.ascii.eqlIgnoreCase(ext, "csv")) return "public.comma-separated-values-text";
    if (std.ascii.eqlIgnoreCase(ext, "pdf")) return "com.adobe.pdf";
    if (std.ascii.eqlIgnoreCase(ext, "png")) return "public.png";
    if (std.ascii.eqlIgnoreCase(ext, "jpg") or std.ascii.eqlIgnoreCase(ext, "jpeg")) return "public.jpeg";
    if (std.ascii.eqlIgnoreCase(ext, "gif")) return "com.compuserve.gif";
    if (std.ascii.eqlIgnoreCase(ext, "webp")) return "org.webmproject.webp";
    if (std.ascii.eqlIgnoreCase(ext, "svg")) return "public.svg-image";
    if (std.ascii.eqlIgnoreCase(ext, "bmp")) return "com.microsoft.bmp";
    if (std.ascii.eqlIgnoreCase(ext, "ico")) return "com.microsoft.ico";
    if (std.ascii.eqlIgnoreCase(ext, "tiff") or std.ascii.eqlIgnoreCase(ext, "tif")) return "public.tiff";
    if (std.ascii.eqlIgnoreCase(ext, "heic")) return "public.heic";
    if (std.ascii.eqlIgnoreCase(ext, "mp3")) return "public.mp3";
    if (std.ascii.eqlIgnoreCase(ext, "wav")) return "com.microsoft.waveform-audio";
    if (std.ascii.eqlIgnoreCase(ext, "flac")) return "org.xiph.flac";
    if (std.ascii.eqlIgnoreCase(ext, "ogg")) return "org.xiph.ogg";
    if (std.ascii.eqlIgnoreCase(ext, "mp4") or std.ascii.eqlIgnoreCase(ext, "m4v")) return "public.mpeg-4";
    if (std.ascii.eqlIgnoreCase(ext, "mov")) return "com.apple.quicktime-movie";
    if (std.ascii.eqlIgnoreCase(ext, "avi")) return "public.avi";
    if (std.ascii.eqlIgnoreCase(ext, "zip")) return "public.zip-archive";
    if (std.ascii.eqlIgnoreCase(ext, "gz")) return "org.gnu.gnu-zip-archive";
    if (std.ascii.eqlIgnoreCase(ext, "tar")) return "public.tar-archive";
    if (std.ascii.eqlIgnoreCase(ext, "wasm")) return "org.webassembly.wasm";
    if (std.ascii.eqlIgnoreCase(ext, "*")) return "public.item";
    return "public.data";
}

/// Configured macOS NSOpenPanel / NSSavePanel specification.
pub struct MacOsPanelSpec {
    pub is_save_panel: bool,
    pub can_choose_files: bool,
    pub can_choose_directories: bool,
    pub allows_multiple_selection: bool,
    pub can_create_directories: bool,
    pub shows_hidden_files: bool,
    pub uses_format_accessory_popup: bool,
    pub title: ([]u8)?,
    pub directory_url: ([]u8)?,
    pub name_field_string: ([]u8)?,
    pub allowed_content_types: std.ArrayList([]u8),

    pub static fn build(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig): !MacOsPanelSpec {
        const is_save = op == DialogOperation.SaveFile;
        const can_files = op == DialogOperation.PickFile or op == DialogOperation.PickFiles or is_save;
        const can_dirs = op == DialogOperation.PickFolder or op == DialogOperation.PickFolders;
        const multi = op == DialogOperation.PickFiles or op == DialogOperation.PickFolders;

        let title: ([]u8)? = null;
        if (t := cfg.title) title = try unsafe { allocator.dupe(u8, t) };
        errdefer if (s := title) unsafe { allocator.free(s); }

        let dir_url: ([]u8)? = null;
        if (d := cfg.starting_directory) dir_url = try unsafe { allocator.dupe(u8, d) };
        errdefer if (s := dir_url) unsafe { allocator.free(s); }

        let name_str: ([]u8)? = null;
        if (n := cfg.file_name) name_str = try unsafe { allocator.dupe(u8, n) };
        errdefer if (s := name_str) unsafe { allocator.free(s); }

        let utis = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (u of utis.items) unsafe { allocator.free(u); }
            utis.deinit();
        }
        for (f of cfg.filters.items) {
            for (ext of f.extensions.items) {
                const uti = extensionToUtType(ext);
                try utis.push(try unsafe { allocator.dupe(u8, uti) });
            }
        }

        return MacOsPanelSpec {
            is_save_panel: is_save,
            can_choose_files: can_files,
            can_choose_directories: can_dirs,
            allows_multiple_selection: multi,
            can_create_directories: cfg.can_create_directories orelse is_save,
            shows_hidden_files: cfg.show_hidden_files orelse false,
            uses_format_accessory_popup: is_save and cfg.filters.items.len >= 2,
            title: title,
            directory_url: dir_url,
            name_field_string: name_str,
            allowed_content_types: utis,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.title) unsafe { allocator.free(s); }
        if (s := _.directory_url) unsafe { allocator.free(s); }
        if (s := _.name_field_string) unsafe { allocator.free(s); }
        for (u of _.allowed_content_types.items) unsafe { allocator.free(u); }
        _.allowed_content_types.deinit(allocator);
    }

    pub static fn mapAlertStyle(level: MessageLevel): NSAlertStyle {
        return switch (level) {
            .Info => NSAlertStyle.Informational,
            .Warning => NSAlertStyle.Warning,
            .Error => NSAlertStyle.Critical,
        };
    }

    pub static fn mapAlertResponse(allocator: std.mem.Allocator, response: i64, cfg: MessageDialogConfig): !MessageDialogResult {
        const idx: u32 = if (response == NS_ALERT_FIRST_BUTTON_RETURN)
            0
        else if (response == NS_ALERT_SECOND_BUTTON_RETURN)
            1
        else
            2;
        return cfg.resolveButtonIndex(allocator, idx);
    }
}
