import { ServerResponse, ServerHeaders, statusTextFor } from "../../srvx/src/index.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub err H3Err {
    OutOfMemory,
    BadRequest,
    Unauthorized,
    Forbidden,
    NotFound,
    MethodNotAllowed,
    PayloadTooLarge,
    UnsupportedMediaType,
    InternalServerError,
    InvalidHeader,
    InvalidCookie,
    InvalidSession,
    InvalidUrl,
    InvalidJson,
    AppFrozen,
}

pub struct H3Error {
    pub status: u16 = 500,
    pub status_text: []u8 = "",
    pub message: []u8 = "",
    pub data: []u8 = "",
    pub unhandled: bool = false,
    pub fatal: bool = false,
    pub cause_msg: []u8 = "",

    pub static fn init(allocator: std.mem.Allocator, status: u16, message: []const u8): !H3Error {
        const clean_status = sanitizeStatusCode(status, 500);
        const st_text = statusTextFor(clean_status);
        return H3Error{
            status: clean_status,
            status_text: try unsafe { allocator.dupe(u8, st_text) },
            message: try unsafe { allocator.dupe(u8, if (message.len > 0) message else st_text) },
            data: "",
            unhandled: false,
            fatal: false,
            cause_msg: "",
        };
    }

    pub static fn initDetailed(
        allocator: std.mem.Allocator,
        status: u16,
        status_text: []const u8,
        message: []const u8,
        data: []const u8,
        fatal: bool,
        unhandled: bool,
    ): !H3Error {
        const clean_status = sanitizeStatusCode(status, 500);
        const st = if (status_text.len > 0) status_text else statusTextFor(clean_status);
        return H3Error{
            status: clean_status,
            status_text: try unsafe { allocator.dupe(u8, st) },
            message: try unsafe { allocator.dupe(u8, if (message.len > 0) message else st) },
            data: if (data.len > 0) try unsafe { allocator.dupe(u8, data) } else "",
            unhandled: unhandled,
            fatal: fatal,
            cause_msg: "",
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !H3Error {
        return H3Error{
            status: _.status,
            status_text: if (_.status_text.len > 0) try unsafe { allocator.dupe(u8, _.status_text) } else "",
            message: if (_.message.len > 0) try unsafe { allocator.dupe(u8, _.message) } else "",
            data: if (_.data.len > 0) try unsafe { allocator.dupe(u8, _.data) } else "",
            unhandled: _.unhandled,
            fatal: _.fatal,
            cause_msg: if (_.cause_msg.len > 0) try unsafe { allocator.dupe(u8, _.cause_msg) } else "",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.status_text.len > 0) unsafe { allocator.free(_.status_text); }
        if (_.message.len > 0) unsafe { allocator.free(_.message); }
        if (_.data.len > 0) unsafe { allocator.free(_.data); }
        if (_.cause_msg.len > 0) unsafe { allocator.free(_.cause_msg); }
        _.status_text = "";
        _.message = "";
        _.data = "";
        _.cause_msg = "";
    }

    pub fn setData(*_, allocator: std.mem.Allocator, data: []const u8): !void {
        if (_.data.len > 0) unsafe { allocator.free(_.data); }
        _.data = try unsafe { allocator.dupe(u8, data) };
    }

    pub fn setCause(*_, allocator: std.mem.Allocator, cause: []const u8): !void {
        if (_.cause_msg.len > 0) unsafe { allocator.free(_.cause_msg); }
        _.cause_msg = try unsafe { allocator.dupe(u8, cause) };
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        const head = try std.fmt.allocPrint(allocator, "{{\"error\":true,\"status\":{d},\"statusText\":", .{_.status});
        defer { unsafe { allocator.free(head); } }
        try out.appendSlice(allocator, head);
        try appendJsonQuoted(allocator, &out, _.status_text);
        try out.appendSlice(allocator, ",\"message\":");
        try appendJsonQuoted(allocator, &out, _.message);
        if (_.data.len > 0) {
            try out.appendSlice(allocator, ",\"data\":");
            try appendJsonQuoted(allocator, &out, _.data);
        }
        try out.append(allocator, '}');
        return try out.toOwnedSlice(allocator);
    }

    pub fn toResponse(allocator: std.mem.Allocator): !ServerResponse {
        const body = try _.toJson(allocator);
        defer { unsafe { allocator.free(body); } }
        return try ServerResponse.json(allocator, _.status, body);
    }
}

pub fn createError(allocator: std.mem.Allocator, status: u16, message: []const u8): !H3Error {
    return try H3Error.init(allocator, status, message);
}

pub fn isError(err_opt: H3Error?): bool {
    return err_opt != null;
}

pub fn sanitizeStatusCode(status_code: u16, default_code: u16): u16 {
    if (status_code < 100 || status_code > 599) return default_code;
    return status_code;
}

pub fn sanitizeStatusMessage(allocator: std.mem.Allocator, message: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (c of message) {
        if (c >= 0x20 && c <= 0x7E) {
            try out.appendByte(c);
        }
    }
    return try out.toOwnedSlice();
}

pub fn appendJsonQuoted(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (c of s) {
        if (c == '"') try out.appendSlice(allocator, "\\\"")
        else if (c == '\\') try out.appendSlice(allocator, "\\\\")
        else if (c == '\n') try out.appendSlice(allocator, "\\n")
        else if (c == '\r') try out.appendSlice(allocator, "\\r")
        else if (c == '\t') try out.appendSlice(allocator, "\\t")
        else try out.append(allocator, c);
    }
    try out.append(allocator, '"');
}
