// attohttpc/src/multipart.cp
// RFC 7578 multipart/form-data builder and wire encoder
// matching crates.io/attohttpc@0.32.0 (src/multipart.rs & src/multipart_crate/).

const std = @import("std");
import { AttoErrorSet } from "./error.cp";

/// A file upload part for `MultipartBuilder` (`attohttpc::MultipartFile`).
pub struct MultipartFile {
    pub field_name: []const u8,
    pub filename: []const u8,
    pub mime_type: []const u8,
    pub data: []const u8,

    pub static fn init(field_name: []const u8, data: []const u8): MultipartFile {
        return MultipartFile {
            field_name: field_name,
            filename: "",
            mime_type: "application/octet-stream",
            data: data,
        };
    }

    pub fn withFilename(filename: []const u8): MultipartFile {
        return MultipartFile {
            field_name: _.field_name,
            filename: filename,
            mime_type: _.mime_type,
            data: _.data,
        };
    }

    pub fn withType(mime_type: []const u8): !MultipartFile {
        if (!isValidMimeType(mime_type)) {
            return AttoErrorSet.InvalidMimeType;
        }
        return MultipartFile {
            field_name: _.field_name,
            filename: _.filename,
            mime_type: mime_type,
            data: _.data,
        };
    }
}

/// Validates a MIME type (`type/subtype`, no CR/LF/whitespace).
pub fn isValidMimeType(mime: []const u8): bool {
    const slash = std.mem.indexOfScalar(u8, mime, '/') ?? return false;
    if (slash == 0 or slash + 1 >= mime.len) return false;
    for (b of mime) {
        if (b <= 0x20 or b >= 0x7F) return false;
    }
    return true;
}

/// Kind of multipart part.
pub enum MultipartPartKind: u8 {
    Text = 0,
    File = 1,
}

/// Owned entry stored inside `MultipartBuilder`.
pub struct MultipartPart {
    pub kind: MultipartPartKind,
    pub name: []u8,
    pub filename: []u8,
    pub mime_type: []u8,
    pub data: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        if (_.filename.len > 0) unsafe { allocator.free(_.filename); }
        if (_.mime_type.len > 0) unsafe { allocator.free(_.mime_type); }
        unsafe { allocator.free(_.data); }
    }
}

/// Compiled `multipart/form-data` payload (`attohttpc::Multipart`).
pub struct Multipart {
    pub allocator: std.mem.Allocator,
    pub boundary: []u8,
    pub body: []u8,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.boundary); }
        unsafe { _.allocator.free(_.body); }
    }

    /// Formats the `Content-Type: multipart/form-data; boundary=...` header value.
    pub fn contentTypeAlloc(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(allocator, "multipart/form-data; boundary={s}", .{ _.boundary });
    }

    pub fn contentLength(): usize {
        return _.body.len;
    }

    pub fn bytes(): []const u8 {
        return _.body;
    }
}

/// Builder for `multipart/form-data` bodies (`attohttpc::MultipartBuilder`).
pub struct MultipartBuilder {
    pub allocator: std.mem.Allocator,
    pub boundary: []u8,
    pub parts: std.ArrayList(MultipartPart),

    pub static fn init(allocator: std.mem.Allocator): !MultipartBuilder {
        return MultipartBuilder.withBoundary(allocator, "----AttoHttpcBoundary7MA4YWxkTrZu0gW");
    }

    pub static fn withBoundary(allocator: std.mem.Allocator, boundary: []const u8): !MultipartBuilder {
        return MultipartBuilder {
            allocator: allocator,
            boundary: try unsafe { allocator.dupe(u8, boundary) },
            parts: .empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.boundary); }
        let i: usize = 0;
        while (i < _.parts.items.len) {
            _.parts.items[i].deinit(_.allocator);
            i += 1;
        }
        _.parts.deinit(_.allocator);
    }

    /// Adds a plain text form field.
    pub fn text(*_, name: []const u8, value: []const u8): !void {
        const n = try unsafe { _.allocator.dupe(u8, name) };
        errdefer { unsafe { _.allocator.free(n); } }
        const v = try unsafe { _.allocator.dupe(u8, value) };
        errdefer { unsafe { _.allocator.free(v); } }
        try _.parts.append(_.allocator, MultipartPart {
            kind: MultipartPartKind.Text,
            name: n,
            filename: &.{},
            mime_type: &.{},
            data: v,
        });
    }

    /// Adds a binary/file part (`MultipartFile`).
    pub fn file(*_, mf: MultipartFile): !void {
        const n = try unsafe { _.allocator.dupe(u8, mf.field_name) };
        errdefer { unsafe { _.allocator.free(n); } }
        const fn_dup = try unsafe { _.allocator.dupe(u8, mf.filename) };
        errdefer { unsafe { _.allocator.free(fn_dup); } }
        const mt_dup = try unsafe { _.allocator.dupe(u8, mf.mime_type) };
        errdefer { unsafe { _.allocator.free(mt_dup); } }
        const d = try unsafe { _.allocator.dupe(u8, mf.data) };
        errdefer { unsafe { _.allocator.free(d); } }
        try _.parts.append(_.allocator, MultipartPart {
            kind: MultipartPartKind.File,
            name: n,
            filename: fn_dup,
            mime_type: mt_dup,
            data: d,
        });
    }

    /// Encodes all added parts into a finalized `Multipart` body.
    pub fn build(allocator: std.mem.Allocator): !Multipart {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);

        for (p of _.parts.items) {
            try out.appendSlice(allocator, "--");
            try out.appendSlice(allocator, _.boundary);
            try out.appendSlice(allocator, "\r\nContent-Disposition: form-data; name=\"");
            try appendEscapedParam(allocator, &out, p.name);
            try out.append(allocator, '"');
            if (p.filename.len > 0) {
                try out.appendSlice(allocator, "; filename=\"");
                try appendEscapedParam(allocator, &out, p.filename);
                try out.append(allocator, '"');
            }
            try out.appendSlice(allocator, "\r\n");
            if (p.mime_type.len > 0) {
                try out.appendSlice(allocator, "Content-Type: ");
                try out.appendSlice(allocator, p.mime_type);
                try out.appendSlice(allocator, "\r\n");
            }
            try out.appendSlice(allocator, "\r\n");
            try out.appendSlice(allocator, p.data);
            try out.appendSlice(allocator, "\r\n");
        }

        try out.appendSlice(allocator, "--");
        try out.appendSlice(allocator, _.boundary);
        try out.appendSlice(allocator, "--\r\n");

        return Multipart {
            allocator: allocator,
            boundary: try unsafe { allocator.dupe(u8, _.boundary) },
            body: try out.toOwnedSlice(allocator),
        };
    }
}

fn appendEscapedParam(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    for (b of s) {
        if (b == '"') {
            try out.appendSlice(allocator, "%22");
        } else if (b == '\r') {
            try out.appendSlice(allocator, "%0D");
        } else if (b == '\n') {
            try out.appendSlice(allocator, "%0A");
        } else {
            try out.append(allocator, b);
        }
    }
}

export {
    MultipartFile,
    isValidMimeType,
    MultipartPartKind,
    MultipartPart,
    Multipart,
    MultipartBuilder,
};
