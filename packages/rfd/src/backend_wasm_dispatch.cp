// Web/WASM File System Access API & <input type="file"> backend + Unified Dispatcher
// Ported from crates.io/rfd@0.18.0/src/backend/{wasm.rs,mod.rs}
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    RfdError,
    DialogOperation,
    FileHandle,
    MessageDialogResult,
} from "./common.cp";
import { FileDialogConfig, FileDialog, AsyncFileDialog } from "./file_dialog.cp";
import { MessageDialogConfig, MessageDialog } from "./message_dialog.cp";
import { XdgPortalFileRequest } from "./backend_xdg_portal.cp";
import { GtkFileDialogSpec, ZenityCommand } from "./backend_gtk_zenity.cp";
import { Win32FileDialogSpec } from "./backend_win_cid.cp";
import { MacOsPanelSpec } from "./backend_macos.cp";

/// Map file extension to standard MIME type for Web `<input accept="...">` and File System Access API.
pub fn extensionToMimeType(ext: []const u8): []const u8 {
    if (std.ascii.eqlIgnoreCase(ext, "txt")) return "text/plain";
    if (std.ascii.eqlIgnoreCase(ext, "html") or std.ascii.eqlIgnoreCase(ext, "htm")) return "text/html";
    if (std.ascii.eqlIgnoreCase(ext, "css")) return "text/css";
    if (std.ascii.eqlIgnoreCase(ext, "js") or std.ascii.eqlIgnoreCase(ext, "mjs")) return "application/javascript";
    if (std.ascii.eqlIgnoreCase(ext, "json")) return "application/json";
    if (std.ascii.eqlIgnoreCase(ext, "xml")) return "application/xml";
    if (std.ascii.eqlIgnoreCase(ext, "csv")) return "text/csv";
    if (std.ascii.eqlIgnoreCase(ext, "md")) return "text/markdown";
    if (std.ascii.eqlIgnoreCase(ext, "pdf")) return "application/pdf";
    if (std.ascii.eqlIgnoreCase(ext, "png")) return "image/png";
    if (std.ascii.eqlIgnoreCase(ext, "jpg") or std.ascii.eqlIgnoreCase(ext, "jpeg")) return "image/jpeg";
    if (std.ascii.eqlIgnoreCase(ext, "gif")) return "image/gif";
    if (std.ascii.eqlIgnoreCase(ext, "webp")) return "image/webp";
    if (std.ascii.eqlIgnoreCase(ext, "svg")) return "image/svg+xml";
    if (std.ascii.eqlIgnoreCase(ext, "mp3")) return "audio/mpeg";
    if (std.ascii.eqlIgnoreCase(ext, "wav")) return "audio/wav";
    if (std.ascii.eqlIgnoreCase(ext, "mp4")) return "video/mp4";
    if (std.ascii.eqlIgnoreCase(ext, "zip")) return "application/zip";
    if (std.ascii.eqlIgnoreCase(ext, "wasm")) return "application/wasm";
    return "application/octet-stream";
}

/// Web/WASM `<input type="file">` & File System Access API configuration.
pub struct WasmFileDialogSpec {
    pub accept_attr: []u8,
    pub multiple: bool,
    pub suggested_name: ([]u8)?,
    pub is_save: bool,
    pub is_directory: bool,

    pub static fn build(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig): !WasmFileDialogSpec {
        let accept = OwnedBytes.init(allocator);
        let first = true;
        for (f of cfg.filters.items) {
            for (ext of f.extensions.items) {
                if (!first) try accept.appendByte(',');
                first = false;
                if (std.mem.eql(u8, ext, "*")) {
                    try accept.appendSlice("*/*");
                } else {
                    try accept.appendByte('.');
                    try accept.appendSlice(ext);
                }
            }
        }
        let sname: ([]u8)? = null;
        if (n := cfg.file_name) sname = try unsafe { allocator.dupe(u8, n) };
        return WasmFileDialogSpec {
            accept_attr: try accept.toOwnedSlice(),
            multiple: op == DialogOperation.PickFiles or op == DialogOperation.PickFolders,
            suggested_name: sname,
            is_save: op == DialogOperation.SaveFile,
            is_directory: op == DialogOperation.PickFolder or op == DialogOperation.PickFolders,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.accept_attr); }
        if (s := _.suggested_name) unsafe { allocator.free(s); }
    }
}

pub enum RfdBackendKind: u8 {
    WinCid,
    MacOsAppKit,
    LinuxXdgPortal,
    LinuxGtk3,
    LinuxGtk4,
    LinuxZenity,
    WebWasm,
}

/// Unified cross-platform dispatcher with scriptable mock responses for headless testing.
pub struct RfdDispatcher {
    pub backend: RfdBackendKind,
    pub scripted_paths: std.ArrayList([]u8),
    pub scripted_button_index: u32,
    pub cancel_next: bool,
    pub invocations: usize,
    pub next_portal_token: u64,

    pub static fn init(backend: RfdBackendKind): RfdDispatcher {
        return RfdDispatcher {
            backend: backend,
            scripted_paths: .empty,
            scripted_button_index: 0,
            cancel_next: false,
            invocations: 0,
            next_portal_token: 1,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.scripted_paths.items) unsafe { allocator.free(p); }
        _.scripted_paths.deinit(allocator);
    }

    pub fn setScriptedPaths(*_, allocator: std.mem.Allocator, paths: []const []const u8): !void {
        for (p of _.scripted_paths.items) unsafe { allocator.free(p); }
        _.scripted_paths.clearRetainingCapacity();
        for (p of paths) {
            try _.scripted_paths.append(allocator, try unsafe { allocator.dupe(u8, p) });
        }
    }

    pub fn setScriptedButtonIndex(*_, idx: u32) {
        _.scripted_button_index = idx;
    }

    pub fn setCancelNext(*_, cancel: bool) {
        _.cancel_next = cancel;
    }

    /// Execute a FileDialog operation through the active backend pipeline and return selected FileHandles.
    pub fn runFileDialog(
        *_,
        allocator: std.mem.Allocator,
        op: DialogOperation,
        dialog: FileDialog,
    ): !std.ArrayList(FileHandle) {
        _.invocations += 1;
        // Validate backend-specific spec construction
        switch (_.backend) {
            .WinCid => {
                let spec = try Win32FileDialogSpec.build(allocator, op, dialog.config);
                spec.deinit(allocator);
            },
            .MacOsAppKit => {
                let spec = try MacOsPanelSpec.build(allocator, op, dialog.config);
                spec.deinit(allocator);
            },
            .LinuxXdgPortal => {
                const tok = _.next_portal_token;
                _.next_portal_token += 1;
                let req = try XdgPortalFileRequest.fromConfig(allocator, op, dialog.config, tok);
                req.deinit(allocator);
            },
            .LinuxGtk3 => {
                let spec = try GtkFileDialogSpec.build(allocator, op, dialog.config, false);
                spec.deinit(allocator);
            },
            .LinuxGtk4 => {
                let spec = try GtkFileDialogSpec.build(allocator, op, dialog.config, true);
                spec.deinit(allocator);
            },
            .LinuxZenity => {
                let cmd = try ZenityCommand.buildFileDialog(allocator, op, dialog.config);
                cmd.deinit(allocator);
            },
            .WebWasm => {
                let spec = try WasmFileDialogSpec.build(allocator, op, dialog.config);
                spec.deinit(allocator);
            },
        }

        let results: std.ArrayList(FileHandle) = .empty;
        errdefer {
            for (*h of results.items) h.deinit(allocator);
            results.deinit(allocator);
        }
        if (_.cancel_next) {
            _.cancel_next = false;
            return results;
        }
        if (_.scripted_paths.items.len > 0) {
            const is_multi = op == DialogOperation.PickFiles or op == DialogOperation.PickFolders;
            for (p of _.scripted_paths.items) {
                try results.append(allocator, try FileHandle.fromPath(allocator, p));
                if (!is_multi) break;
            }
        } else if (op == DialogOperation.SaveFile) {
            const def = try dialog.config.resolveDefaultSavePath(allocator);
            defer { unsafe { allocator.free(def); } }
            try results.append(allocator, try FileHandle.fromPath(allocator, def));
        }
        return results;
    }

    pub fn runMessageDialog(*_, allocator: std.mem.Allocator, dialog: MessageDialog): !MessageDialogResult {
        _.invocations += 1;
        if (_.cancel_next) {
            _.cancel_next = false;
            return MessageDialogResult.cancel();
        }
        return dialog.config.resolveButtonIndex(allocator, _.scripted_button_index);
    }
}
