// attohttpc/src/lazy_multipart.cp
// Incremental streaming multipart/form-data state machine matching crates.io/attohttpc@0.32.0
// (src/multipart_crate/lazy.rs & src/multipart_crate/mod.rs).

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// State of a single field header + payload stream in `LazyMultipartReader`.
pub enum FieldEmitPhase: u8 {
    Boundary = 0,
    Header = 1,
    Body = 2,
    Crlf = 3,
    Done = 4,
}

/// Prepared field descriptor with pre-formatted MIME headers for zero-copy streaming.
pub struct PreparedField {
    pub allocator: std.mem.Allocator,
    pub header_bytes: []u8,
    pub payload: []u8,

    pub static fn initText(allocator: std.mem.Allocator, name: []const u8, value: []const u8): !PreparedField {
        const hdr = try std.fmt.allocPrint(
            allocator,
            "Content-Disposition: form-data; name=\"{s}\"\r\n\r\n",
            .{name},
        );
        errdefer { unsafe { allocator.free(hdr); } }
        const body = try unsafe { allocator.dupe(u8, value) };
        return PreparedField {
            allocator: allocator,
            header_bytes: hdr,
            payload: body,
        };
    }

    pub static fn initBinary(
        allocator: std.mem.Allocator,
        name: []const u8,
        filename: ([]const u8)?,
        content_type: ([]const u8)?,
        data: []const u8,
    ): !PreparedField {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice("Content-Disposition: form-data; name=\"");
        try out.appendSlice(name);
        try out.appendByte('"');
        if (fname := filename) {
            if (fname.len > 0) {
                try out.appendSlice("; filename=\"");
                try out.appendSlice(fname);
                try out.appendByte('"');
            }
        }
        try out.appendSlice(allocator, "\r\n");
        if (ct := content_type) {
            if (ct.len > 0) {
                try out.appendSlice(allocator, "Content-Type: ");
                try out.appendSlice(allocator, ct);
                try out.appendSlice(allocator, "\r\n");
            }
        }
        try out.appendSlice(allocator, "\r\n");
        const hdr = try out.toOwnedSlice(allocator);
        errdefer { unsafe { allocator.free(hdr); } }
        const body = try unsafe { allocator.dupe(u8, data) };
        return PreparedField {
            allocator: allocator,
            header_bytes: hdr,
            payload: body,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.header_bytes); }
        unsafe { _.allocator.free(_.payload); }
    }

    pub fn encodedLen(boundary_len: usize): usize {
        // "--" + boundary + "\r\n" + header_bytes + payload + "\r\n"
        return 2 + boundary_len + 2 + _.header_bytes.len + _.payload.len + 2;
    }
}

/// Incremental pull-based reader for `multipart/form-data` (`multipart_crate::lazy::PreparedFields`).
pub struct LazyMultipartReader {
    pub allocator: std.mem.Allocator,
    pub boundary: []u8,
    pub boundary_line: []u8,
    pub closing_line: []u8,
    pub fields: std.ArrayList(PreparedField),
    pub field_idx: usize,
    pub phase: FieldEmitPhase,
    pub offset: usize,
    pub closing_offset: usize,
    pub finished: bool,

    pub static fn init(allocator: std.mem.Allocator, boundary: []const u8): !LazyMultipartReader {
        const b_dup = try unsafe { allocator.dupe(u8, boundary) };
        errdefer { unsafe { allocator.free(b_dup); } }
        const b_line = try std.fmt.allocPrint(allocator, "--{s}\r\n", .{boundary});
        errdefer { unsafe { allocator.free(b_line); } }
        const c_line = try std.fmt.allocPrint(allocator, "--{s}--\r\n", .{boundary});
        errdefer { unsafe { allocator.free(c_line); } }
        return LazyMultipartReader {
            allocator: allocator,
            boundary: b_dup,
            boundary_line: b_line,
            closing_line: c_line,
            fields: .empty,
            field_idx: 0,
            phase: FieldEmitPhase.Boundary,
            offset: 0,
            closing_offset: 0,
            finished: false,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.boundary); }
        unsafe { _.allocator.free(_.boundary_line); }
        unsafe { _.allocator.free(_.closing_line); }
        let i: usize = 0;
        while (i < _.fields.items.len) {
            _.fields.items[i].deinit();
            i += 1;
        }
        _.fields.deinit(_.allocator);
    }

    pub fn addText(*_, name: []const u8, value: []const u8): !void {
        const f = try PreparedField.initText(_.allocator, name, value);
        try _.fields.append(_.allocator, f);
    }

    pub fn addBinary(
        *_,
        name: []const u8,
        filename: ([]const u8)?,
        content_type: ([]const u8)?,
        data: []const u8,
    ): !void {
        const f = try PreparedField.initBinary(_.allocator, name, filename, content_type, data);
        try _.fields.append(_.allocator, f);
    }

    /// Computes the exact total Content-Length of the streaming multipart payload.
    pub fn contentLength(): usize {
        let total: usize = 0;
        for (f of _.fields.items) {
            total += f.encodedLen(_.boundary.len);
        }
        total += _.closing_line.len;
        return total;
    }

    /// Resets the read cursor back to byte 0 so the payload can be re-sent (e.g. on 307/308 redirect).
    pub fn reset(*_) {
        _.field_idx = 0;
        _.phase = FieldEmitPhase.Boundary;
        _.offset = 0;
        _.closing_offset = 0;
        _.finished = false;
    }

    /// Pulls up to `dst.len` bytes into `dst`. Returns 0 on EOF.
    pub fn read(*_, dst: []u8): usize {
        if (_.finished or dst.len == 0) return 0;
        let written: usize = 0;

        while (written < dst.len) {
            if (_.field_idx >= _.fields.items.len) {
                const rem = _.closing_line.len - _.closing_offset;
                if (rem == 0) {
                    _.finished = true;
                    break;
                }
                const want = dst.len - written;
                const take = if (rem < want) rem else want;
                @memcpy(dst[written .. written + take], _.closing_line[_.closing_offset .. _.closing_offset + take]);
                _.closing_offset += take;
                written += take;
                if (_.closing_offset >= _.closing_line.len) {
                    _.finished = true;
                }
                continue;
            }

            const f = &_.fields.items[_.field_idx];
            const src: []const u8 = switch (_.phase) {
                FieldEmitPhase.Boundary => _.boundary_line,
                FieldEmitPhase.Header => f.header_bytes,
                FieldEmitPhase.Body => f.payload,
                FieldEmitPhase.Crlf => "\r\n",
                FieldEmitPhase.Done => "",
            };

            const rem = src.len - _.offset;
            if (rem == 0) {
                _.offset = 0;
                switch (_.phase) {
                    FieldEmitPhase.Boundary => _.phase = FieldEmitPhase.Header,
                    FieldEmitPhase.Header => _.phase = FieldEmitPhase.Body,
                    FieldEmitPhase.Body => _.phase = FieldEmitPhase.Crlf,
                    FieldEmitPhase.Crlf => {
                        _.field_idx += 1;
                        _.phase = FieldEmitPhase.Boundary;
                    },
                    FieldEmitPhase.Done => {
                        _.field_idx += 1;
                        _.phase = FieldEmitPhase.Boundary;
                    },
                }
                continue;
            }

            const want = dst.len - written;
            const take = if (rem < want) rem else want;
            @memcpy(dst[written .. written + take], src[_.offset .. _.offset + take]);
            _.offset += take;
            written += take;
        }
        return written;
    }

    /// Drains the entire streaming multipart payload into an owned byte slice using `chunk_size` reads.
    pub fn readAllAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let buf: [256]u8 = undefined;
        while (true) {
            const n = _.read(buf[0..]);
            if (n == 0) break;
            try out.appendSlice(buf[0..n]);
        }
        return out.toOwnedSlice();
    }
}

export {
    FieldEmitPhase,
    PreparedField,
    LazyMultipartReader,
};
