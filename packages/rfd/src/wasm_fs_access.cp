// Web/WASM File System Access API, Blob/FileReader, and Filter/Filename Presets
// Ported from crates.io/rfd@0.18.0/src/backend/wasm.rs & file_handle/wasm.rs
const std = @import("std");
import { RfdError, FileFilter, DialogOperation } from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";
import { extensionToMimeType } from "./backend_wasm_dispatch.cp";

/// Virtual Web `FileSystemFileHandle` + `Blob` representation for WASM targets.
pub struct WebFileBlob {
    pub name: []u8,
    pub mime_type: []u8,
    pub data: []u8,
    pub last_modified_ms: u64,

    pub static fn init(allocator: std.mem.Allocator, name: []const u8, data: []const u8, last_mod: u64): !WebFileBlob {
        const nm = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(nm); } }
        let ext: []const u8 = "";
        let i = name.len;
        while (i > 0) {
            i -= 1;
            if (name[i] == '.' and i + 1 < name.len) {
                ext = name[i + 1 ..];
                break;
            }
        }
        const mime = try unsafe { allocator.dupe(u8, extensionToMimeType(ext)) };
        errdefer { unsafe { allocator.free(mime); } }
        const bytes = try unsafe { allocator.dupe(u8, data) };
        return WebFileBlob {
            name: nm,
            mime_type: mime,
            data: bytes,
            last_modified_ms: last_mod,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.mime_type); }
        unsafe { allocator.free(_.data); }
    }

    pub fn size(): usize {
        return _.data.len;
    }

    pub fn sliceBytes(start: usize, end: usize): []const u8 {
        if (start >= _.data.len) return &.{};
        const clamped = if (end > _.data.len) _.data.len else end;
        if (clamped <= start) return &.{};
        return _.data[start..clamped];
    }

    pub fn overwrite(*_, allocator: std.mem.Allocator, new_data: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, new_data) };
        unsafe { allocator.free(_.data); }
        _.data = dup;
    }
}

/// Serialize File System Access API options JSON for `window.showOpenFilePicker` / `window.showSaveFilePicker`.
pub fn serializeWebPickerOptionsJson(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "{");
    if (op == DialogOperation.SaveFile) {
        try out.appendSlice(allocator, "\"suggestedName\":\"");
        try out.appendSlice(allocator, cfg.file_name orelse "untitled");
        try out.appendSlice(allocator, "\"");
    } else {
        try out.appendSlice(allocator, "\"multiple\":");
        const is_multi = op == DialogOperation.PickFiles or op == DialogOperation.PickFolders;
        try out.appendSlice(allocator, if (is_multi) "true" else "false");
    }

    if (cfg.filters.items.len > 0) {
        try out.appendSlice(allocator, ",\"excludeAcceptAllOption\":false,\"types\":[");
        let fi: usize = 0;
        while (fi < cfg.filters.items.len) : (fi += 1) {
            if (fi > 0) try out.append(allocator, ',');
            const f = cfg.filters.items[fi];
            try out.appendSlice(allocator, "{\"description\":\"");
            try out.appendSlice(allocator, f.name);
            try out.appendSlice(allocator, "\",\"accept\":{\"application/octet-stream\":[");
            let ei: usize = 0;
            while (ei < f.extensions.items.len) : (ei += 1) {
                if (ei > 0) try out.append(allocator, ',');
                try out.appendSlice(allocator, "\".");
                try out.appendSlice(allocator, f.extensions.items[ei]);
                try out.append(allocator, '"');
            }
            try out.appendSlice(allocator, "]}}");
        }
        try out.append(allocator, ']');
    }
    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}

/// Cross-platform filename sanitizer & extension enforcer for SaveFile dialogs.
pub fn isWindowsReservedDeviceName(name: []const u8): bool {
    let stem = name;
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        if (name[i] == '.') {
            stem = name[0..i];
            break;
        }
    }
    if (std.ascii.eqlIgnoreCase(stem, "CON")) return true;
    if (std.ascii.eqlIgnoreCase(stem, "PRN")) return true;
    if (std.ascii.eqlIgnoreCase(stem, "AUX")) return true;
    if (std.ascii.eqlIgnoreCase(stem, "NUL")) return true;
    if (stem.len == 4) {
        if (std.ascii.eqlIgnoreCase(stem[0..3], "COM") and stem[3] >= '1' and stem[3] <= '9') return true;
        if (std.ascii.eqlIgnoreCase(stem[0..3], "LPT") and stem[3] >= '1' and stem[3] <= '9') return true;
    }
    return false;
}

pub fn sanitizeFileName(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (ch of raw) {
        const illegal = ch < 0x20 or ch == '<' or ch == '>' or ch == ':' or ch == '"' or
            ch == '/' or ch == '\\' or ch == '|' or ch == '?' or ch == '*';
        try out.append(allocator, if (illegal) '_' else ch);
    }
    if (out.items.len == 0) {
        try out.appendSlice(allocator, "untitled");
    }
    if (isWindowsReservedDeviceName(out.items)) {
        try out.insert(allocator, 0, '_');
    }
    return out.toOwnedSlice(allocator);
}

pub fn ensureSaveExtension(allocator: std.mem.Allocator, filename: []const u8, default_ext: []const u8): ![]u8 {
    if (default_ext.len == 0 or std.mem.eql(u8, default_ext, "*")) {
        return unsafe { allocator.dupe(u8, filename) };
    }
    const clean_ext = std.mem.trimStart(u8, default_ext, ".");
    if (filename.len > clean_ext.len + 1) {
        const dot_idx = filename.len - clean_ext.len - 1;
        if (filename[dot_idx] == '.' and std.ascii.eqlIgnoreCase(filename[dot_idx + 1 ..], clean_ext)) {
            return unsafe { allocator.dupe(u8, filename) };
        }
    }
    return std.fmt.allocPrint(allocator, "{s}.{s}", .{ filename, clean_ext });
}
