const std = @import("std");
import { SrvxError, ServerRequest, ServerResponse } from "./types.cp";

pub struct BodyTooLargeInfo {
    pub status: u16 = 413,
    pub max_size: usize = 0,
    pub received_size: usize = 0,
    pub message: []const u8 = "",
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned && _.message.len > 0) unsafe { allocator.free(_.message); }
    }
}

pub fn createBodyTooLargeError(allocator: std.mem.Allocator, max_request_body_size: usize, received: usize): !BodyTooLargeInfo {
    const msg = try std.fmt.allocPrint(
        allocator,
        "Request body exceeds maximum allowed size of {d} bytes",
        .{max_request_body_size},
    );
    return BodyTooLargeInfo{
        status: 413,
        max_size: max_request_body_size,
        received_size: received,
        message: msg,
        owned: true,
    };
}

pub struct BodyLimitOptions {
    pub max_request_body_size: usize = 1024 * 1024,
    pub check_content_length: bool = true,
}

pub struct BodyLimitReader {
    pub max_size: usize = 0,
    pub total_bytes: usize = 0,
    pub exceeded: bool = false,
    pub buffer: std.ArrayList(u8) = .empty,

    pub static fn init(max_size: usize): BodyLimitReader {
        return BodyLimitReader{ max_size: max_size };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.buffer.deinit(allocator);
    }

    pub fn pushChunk(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        if (_.exceeded) return SrvxError.BodyTooLarge;
        _.total_bytes += chunk.len;
        if (_.max_size > 0 && _.total_bytes > _.max_size) {
            _.exceeded = true;
            return SrvxError.BodyTooLarge;
        }
        try _.buffer.appendSlice(allocator, chunk);
    }

    pub fn bytes(): []const u8 {
        return _.buffer.items;
    }
}

pub fn checkRequestBodyLimit(req: *const ServerRequest, options: BodyLimitOptions): SrvxError!void {
    if (options.max_request_body_size == 0) return;
    if (options.check_content_length) {
        if (cl_str := req.headers.get("content-length")) {
            const trimmed = std.mem.trim(u8, cl_str, " \t");
            if (cl_val := std.fmt.parseInt(usize, trimmed, 10) catch null) {
                if (cl_val > options.max_request_body_size) {
                    return SrvxError.BodyTooLarge;
                }
            }
        }
    }
    if (req.body.len > options.max_request_body_size) {
        return SrvxError.BodyTooLarge;
    }
}

pub fn limitRequestBody(
    allocator: std.mem.Allocator,
    req: *const ServerRequest,
    max_request_body_size: usize,
): !ServerResponse? {
    checkRequestBodyLimit(req, BodyLimitOptions{ max_request_body_size: max_request_body_size }) catch |e| {
        const is_too_large = switch (e) {
            error.BodyTooLarge => true,
            else => false,
        };
        if (is_too_large) {
            let info = try createBodyTooLargeError(allocator, max_request_body_size, req.body.len);
            defer info.deinit(allocator);
            return try ServerResponse.text(allocator, 413, info.message);
        }
        return e;
    };
    return null;
}
