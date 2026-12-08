// light-my-request multipart/form-data serializer (lib/form-data.js 1:1 port)
const std = @import("std");

/// Single multipart form-data field (either text or binary file upload).
pub struct FormDataEntry {
    pub name: []const u8,
    pub value: []const u8,
    pub filename: ([]const u8)? = null,
    pub content_type: ([]const u8)? = null,
    pub is_file: bool = false,

    pub static fn text(name: []const u8, value: []const u8): FormDataEntry {
        return FormDataEntry {
            name: name,
            value: value,
            is_file: false,
        };
    }

    pub static fn file(name: []const u8, filename: []const u8, content_type: []const u8, bytes: []const u8): FormDataEntry {
        return FormDataEntry {
            name: name,
            value: bytes,
            filename: filename,
            content_type: content_type,
            is_file: true,
        };
    }
}

/// Mutable `FormData` container matching the Web `FormData` API.
pub struct FormData {
    pub alloc: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(FormDataEntry),

    pub static fn init(alloc: std.mem.Allocator): FormData {
        return FormData {
            alloc: alloc,
            entries: std.ArrayListUnmanaged(FormDataEntry).empty,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.alloc);
    }

    pub fn append(*_, name: []const u8, value: []const u8): !void {
        try _.entries.append(_.alloc, FormDataEntry.text(name, value));
    }

    pub fn appendFile(*_, name: []const u8, filename: []const u8, content_type: []const u8, bytes: []const u8): !void {
        try _.entries.append(_.alloc, FormDataEntry.file(name, filename, content_type, bytes));
    }

    pub fn set(*_, name: []const u8, value: []const u8): !void {
        _.delete(name);
        try _.append(name, value);
    }

    pub fn delete(*_, name: []const u8) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                let * = _.entries.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn has(name: []const u8): bool {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, name)) return true;
        }
        return false;
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, name)) return e.value;
        }
        return null;
    }
}

/// Serialized multipart payload + `Content-Type` header.
pub struct SerializedFormData {
    pub alloc: std.mem.Allocator,
    pub body: []u8,
    pub content_type: []u8,

    pub fn deinit(*_) {
        _.alloc.free(_.body);
        _.alloc.free(_.content_type);
    }
}

/// Normalize bare `\r` or `\n` into `\r\n` (`normalizeLinefeeds`).
pub fn normalizeLinefeeds(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\r') {
            try out.appendSlice(alloc, "\r\n");
            if (i + 1 < s.len && s[i + 1] == '\n') {
                i += 2;
            } else {
                i += 1;
            }
        } else if (s[i] == '\n') {
            try out.appendSlice(alloc, "\r\n");
            i += 1;
        } else {
            try out.append(alloc, s[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Escape `\n`, `\r`, and `"` in multipart `Content-Disposition` parameter values (`escape`).
pub fn escapeMultipartAttr(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    for (ch of s) {
        if (ch == '\n') {
            try out.appendSlice(alloc, "%0A");
        } else if (ch == '\r') {
            try out.appendSlice(alloc, "%0D");
        } else if (ch == '"') {
            try out.appendSlice(alloc, "%22");
        } else {
            try out.append(alloc, ch);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Serialize `FormData` into RFC 7578 `multipart/form-data` bytes + boundary header (`formDataToStream`).
pub fn serializeFormData(
    alloc: std.mem.Allocator,
    fd: *const FormData,
    boundary_seed: u64,
): !SerializedFormData {
    const boundary = try std.fmt.allocPrint(alloc, "----formdata-lmr-{x}", .{boundary_seed});
    defer alloc.free(boundary);

    let body = std.ArrayListUnmanaged(u8).empty;
    errdefer body.deinit(alloc);

    for (entry of fd.entries.items) {
        try body.appendSlice(alloc, "--");
        try body.appendSlice(alloc, boundary);
        try body.appendSlice(alloc, "\r\nContent-Disposition: form-data; name=\"");
        const norm_name = try normalizeLinefeeds(alloc, entry.name);
        defer alloc.free(norm_name);
        const esc_name = try escapeMultipartAttr(alloc, norm_name);
        defer alloc.free(esc_name);
        try body.appendSlice(alloc, esc_name);
        try body.append(alloc, '"');

        if (!entry.is_file) {
            try body.appendSlice(alloc, "\r\n\r\n");
            const norm_val = try normalizeLinefeeds(alloc, entry.value);
            defer alloc.free(norm_val);
            try body.appendSlice(alloc, norm_val);
            try body.appendSlice(alloc, "\r\n");
        } else {
            if (fname := entry.filename) {
                try body.appendSlice(alloc, "; filename=\"");
                const esc_fn = try escapeMultipartAttr(alloc, fname);
                defer alloc.free(esc_fn);
                try body.appendSlice(alloc, esc_fn);
                try body.append(alloc, '"');
            }
            const ct = entry.content_type orelse "application/octet-stream";
            try body.appendSlice(alloc, "\r\nContent-Type: ");
            try body.appendSlice(alloc, ct);
            try body.appendSlice(alloc, "\r\n\r\n");
            try body.appendSlice(alloc, entry.value);
            try body.appendSlice(alloc, "\r\n");
        }
    }

    try body.appendSlice(alloc, "--");
    try body.appendSlice(alloc, boundary);
    try body.appendSlice(alloc, "--");

    const ct_header = try std.fmt.allocPrint(alloc, "multipart/form-data; boundary={s}", .{boundary});
    return SerializedFormData {
        alloc: alloc,
        body: try body.toOwnedSlice(alloc),
        content_type: ct_header,
    };
}
