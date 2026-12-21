// Multipart form-data payload builder for needle.
const std = @import("std");
import { encodeURIComponent } from "./querystring.cp";

pub const MultipartError = error{
    EmptyMultipartBody,
};

pub struct MultipartPart {
    name: []const u8,
    value: []const u8,
    filename: ([]const u8)? = null,
    content_type: ([]const u8)? = null,
    is_binary: bool = false,
}

pub const DEFAULT_BOUNDARY = "--------------------NODENEEDLEHTTPCLIENT";

/// Build a complete `multipart/form-data` body from parts using `boundary`.
pub fn buildMultipart(
    allocator: std.mem.Allocator,
    parts: []const MultipartPart,
    boundary: []const u8,
): ![]u8 {
    if (parts.len == 0) return MultipartError.EmptyMultipartBody;
    const bnd = if (boundary.len > 0) boundary else DEFAULT_BOUNDARY;

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    for (part of parts) {
        try out.appendSlice(allocator, "--");
        try out.appendSlice(allocator, bnd);
        try out.appendSlice(allocator, "\r\nContent-Disposition: form-data; name=\"");
        try out.appendSlice(allocator, part.name);
        try out.append(allocator, '"');

        if (part.filename != null or part.content_type != null or part.is_binary) {
            const fname = part.filename orelse part.name;
            const enc_fname = try encodeURIComponent(allocator, fname);
            defer { unsafe { allocator.free(enc_fname); } }
            const ctype = part.content_type orelse "application/octet-stream";
            const binary = part.is_binary or (std.mem.indexOf(u8, ctype, "text") == null);

            try out.appendSlice(allocator, "; filename=\"");
            try out.appendSlice(allocator, enc_fname);
            try out.appendSlice(allocator, "\"\r\n");
            if (binary) {
                try out.appendSlice(allocator, "Content-Transfer-Encoding: binary\r\n");
            }
            try out.appendSlice(allocator, "Content-Type: ");
            try out.appendSlice(allocator, ctype);
            try out.appendSlice(allocator, "\r\n\r\n");
            try out.appendSlice(allocator, part.value);
            try out.appendSlice(allocator, "\r\n");
        } else {
            try out.appendSlice(allocator, "\r\n\r\n");
            try out.appendSlice(allocator, part.value);
            try out.appendSlice(allocator, "\r\n");
        }
    }

    try out.appendSlice(allocator, "--");
    try out.appendSlice(allocator, bnd);
    try out.appendSlice(allocator, "--");

    return out.toOwnedSlice(allocator);
}

/// Build the `Content-Type` header for a multipart body.
pub fn multipartContentType(allocator: std.mem.Allocator, boundary: []const u8): ![]u8 {
    const bnd = if (boundary.len > 0) boundary else DEFAULT_BOUNDARY;
    return std.fmt.allocPrint(allocator, "multipart/form-data; boundary={s}", .{bnd});
}
