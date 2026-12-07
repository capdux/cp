// JSON line serializer & fast-printf formatter for roarr (npm/roarr@7.21.7)
const std = @import("std");
import { escapeJsonContent, needsJsonEscape } from "cap:json";
import {
    ContextValueKind,
    OwnedContextField,
    RoarrRecord,
    PrintfArg,
    DEFAULT_MAX_BREADTH,
} from "./types";

pub fn appendJsonEscaped(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    if (s.len > 0) {
        if (!needsJsonEscape(s)) {
            try out.appendSlice(allocator, s);
        } else {
            let tmp = try allocator.alloc(u8, s.len * 6 + 4);
            defer allocator.free(tmp);
            if (escaped := escapeJsonContent(s, tmp)) {
                try out.appendSlice(allocator, escaped);
            } else {
                try out.appendSlice(allocator, s);
            }
        }
    }
    try out.append(allocator, '"');
}

pub fn appendFieldValue(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), field: OwnedContextField): !void {
    switch (field.kind) {
        .null_val => try out.appendSlice(allocator, "null"),
        .bool_val => try out.appendSlice(allocator, if (field.b) "true" else "false"),
        .int_val => {
            let num_buf: [32]u8 = undefined;
            const s = try std.fmt.bufPrint(&num_buf, "{d}", .{field.i});
            try out.appendSlice(allocator, s);
        },
        .float_val => {
            if (std.math.isNan(field.f) || std.math.isInf(field.f)) {
                try out.appendSlice(allocator, "null");
            } else {
                let num_buf: [64]u8 = undefined;
                const s = try std.fmt.bufPrint(&num_buf, "{d}", .{field.f});
                try out.appendSlice(allocator, s);
            }
        },
        .str_val => try appendJsonEscaped(allocator, out, field.s),
        .raw_json => {
            if (field.s.len == 0) {
                try out.appendSlice(allocator, "null");
            } else {
                try out.appendSlice(allocator, field.s);
            }
        },
    }
}

pub fn serializeContextFields(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    fields: []const OwnedContextField,
    max_breadth: usize,
): !void {
    try out.append(allocator, '{');
    const limit = if (max_breadth > 0 && fields.len > max_breadth) max_breadth else fields.len;
    for (i of 0..limit) {
        if (i > 0) try out.append(allocator, ',');
        try appendJsonEscaped(allocator, out, fields[i].key);
        try out.append(allocator, ':');
        try appendFieldValue(allocator, out, fields[i]);
    }
    try out.append(allocator, '}');
}

pub fn serializeRecordWithBreadth(
    allocator: std.mem.Allocator,
    rec: RoarrRecord,
    max_breadth: usize,
): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "{\"context\":");
    try serializeContextFields(allocator, &out, rec.context_fields.items, max_breadth);

    try out.appendSlice(allocator, ",\"message\":");
    try appendJsonEscaped(allocator, &out, rec.text);

    try out.appendSlice(allocator, ",\"sequence\":");
    try appendJsonEscaped(allocator, &out, rec.sequence);

    let time_buf: [32]u8 = undefined;
    const time_str = try std.fmt.bufPrint(&time_buf, "{d}", .{rec.time});
    try out.appendSlice(allocator, ",\"time\":");
    try out.appendSlice(allocator, time_str);

    try out.appendSlice(allocator, ",\"version\":");
    try appendJsonEscaped(allocator, &out, rec.version);
    try out.append(allocator, '}');

    return out.toOwnedSlice(allocator);
}

pub fn serializeRecord(allocator: std.mem.Allocator, rec: RoarrRecord): ![]u8 {
    return serializeRecordWithBreadth(allocator, rec, DEFAULT_MAX_BREADTH);
}

pub fn formatPrintf(allocator: std.mem.Allocator, template: []const u8, args: []const PrintfArg): ![]u8 {
    if (args.len == 0) return allocator.dupe(u8, template);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    let arg_idx: usize = 0;

    while (i < template.len) {
        if (template[i] == '%' && i + 1 < template.len) {
            const spec = template[i + 1];
            if (spec == '%') {
                try out.append(allocator, '%');
                i += 2;
                continue;
            }
            if ((spec == 's' || spec == 'd' || spec == 'i' || spec == 'f' || spec == 'j' || spec == 'o') && arg_idx < args.len) {
                const arg = args[arg_idx];
                arg_idx += 1;
                switch (arg.kind) {
                    .null_val => try out.appendSlice(allocator, "null"),
                    .bool_val => try out.appendSlice(allocator, if (arg.b) "true" else "false"),
                    .int_val => {
                        let nb: [32]u8 = undefined;
                        const ns = try std.fmt.bufPrint(&nb, "{d}", .{arg.i});
                        try out.appendSlice(allocator, ns);
                    },
                    .float_val => {
                        let fb: [64]u8 = undefined;
                        const fs = try std.fmt.bufPrint(&fb, "{d}", .{arg.f});
                        try out.appendSlice(allocator, fs);
                    },
                    .str_val => {
                        if (spec == 'j') {
                            try appendJsonEscaped(allocator, &out, arg.s);
                        } else {
                            try out.appendSlice(allocator, arg.s);
                        }
                    },
                    .raw_json => try out.appendSlice(allocator, arg.s),
                }
                i += 2;
                continue;
            }
        }
        try out.append(allocator, template[i]);
        i += 1;
    }

    return out.toOwnedSlice(allocator);
}

pub fn buildOnceKey(allocator: std.mem.Allocator, level: u8, msg: []const u8, extra_ctx: []const ContextField): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let lb: [16]u8 = undefined;
    const ls = try std.fmt.bufPrint(&lb, "{d}:", .{level});
    try out.appendSlice(allocator, ls);
    if (extra_ctx.len > 0) {
        try out.append(allocator, '{');
        for (i of 0..extra_ctx.len) {
            if (i > 0) try out.append(allocator, ',');
            try out.appendSlice(allocator, extra_ctx[i].key);
            try out.append(allocator, '=');
            switch (extra_ctx[i].value.kind) {
                .null_val => try out.appendSlice(allocator, "null"),
                .bool_val => try out.appendSlice(allocator, if (extra_ctx[i].value.b) "true" else "false"),
                .int_val => {
                    let ib: [32]u8 = undefined;
                    const is = try std.fmt.bufPrint(&ib, "{d}", .{extra_ctx[i].value.i});
                    try out.appendSlice(allocator, is);
                },
                .float_val => {
                    let fb: [64]u8 = undefined;
                    const fs = try std.fmt.bufPrint(&fb, "{d}", .{extra_ctx[i].value.f});
                    try out.appendSlice(allocator, fs);
                },
                .str_val, .raw_json => try out.appendSlice(allocator, extra_ctx[i].value.s),
            }
        }
        try out.appendSlice(allocator, "}:");
    }
    try out.appendSlice(allocator, msg);
    return out.toOwnedSlice(allocator);
}
