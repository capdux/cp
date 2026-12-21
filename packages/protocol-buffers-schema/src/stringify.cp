// protocol-buffers-schema/src/stringify.cp — 1:1 port of stringify.js
const std = @import("std");
import { Schema, ProtoMessage, Field, Enum, EnumValue, Service, RpcMethod, OptionEntry, OptionValue } from "./parse.cp";

fn writeIndent(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize): !void {
    for (i of 0..depth) {
        * = i;
        try out.appendSlice(alloc, "  ");
    }
}

fn writeLine(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize, line: []const u8): !void {
    if (out.items.len > 0) try out.append(alloc, '\n');
    try writeIndent(alloc, out, depth);
    try out.appendSlice(alloc, line);
}

fn writeBlank(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize): !void {
    if (out.items.len > 0) try out.append(alloc, '\n');
    try writeIndent(alloc, out, depth);
}

pub fn formatOptionScalar(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: OptionValue): !void {
    switch (val) {
        .str => |s| try out.appendSlice(alloc, s),
        .boolean => |b| try out.appendSlice(alloc, if (b) "true" else "false"),
        else => {},
    }
}

pub fn formatInlineOptions(alloc: std.mem.Allocator, entries: []const OptionEntry): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (i of 0..entries.len) {
        if (i > 0) try out.append(alloc, ',');
        try out.appendSlice(alloc, entries[i].key);
        try out.appendSlice(alloc, " = ");
        try formatOptionScalar(alloc, &out, entries[i].value);
    }
    return out.toOwnedSlice(alloc);
}

pub fn writeOptionMap(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize, entries: []const OptionEntry): !void {
    for (e of entries) {
        switch (e.value) {
            .map => |sub| {
                if (sub.len > 0) {
                    const open = try std.fmt.allocPrint(alloc, "{s} {{", .{e.key});
                    defer { unsafe { alloc.free(open); } }
                    try writeLine(alloc, out, depth, open);
                    try writeOptionMap(alloc, out, depth + 1, sub);
                    try writeLine(alloc, out, depth, "}");
                }
            },
            .list => |items| {
                for (sub of items) {
                    if (sub.len > 0) {
                        const open = try std.fmt.allocPrint(alloc, "{s} {{", .{e.key});
                        defer { unsafe { alloc.free(open); } }
                        try writeLine(alloc, out, depth, open);
                        try writeOptionMap(alloc, out, depth + 1, sub);
                        try writeLine(alloc, out, depth, "}");
                    }
                }
            },
            .str => |s| {
                const line = try std.fmt.allocPrint(alloc, "{s}: \"{s}\"", .{ e.key, s });
                defer { unsafe { alloc.free(line); } }
                try writeLine(alloc, out, depth, line);
            },
            .boolean => |b| {
                const line = try std.fmt.allocPrint(alloc, "{s}: {s}", .{ e.key, if (b) "true" else "false" });
                defer { unsafe { alloc.free(line); } }
                try writeLine(alloc, out, depth, line);
            },
        }
    }
}

pub fn writeOptions(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize, entries: []const OptionEntry, trailing_blank: bool): !void {
    for (e of entries) {
        const has_dot = std.mem.indexOfScalar(u8, e.key, '.') != null;
        const opt_name = if (has_dot) try std.fmt.allocPrint(alloc, "({s})", .{e.key}) else try unsafe { alloc.dupe(u8, e.key) };
        defer { unsafe { alloc.free(opt_name); } }

        switch (e.value) {
            .map => |sub| {
                if (sub.len > 0) {
                    const open = try std.fmt.allocPrint(alloc, "option {s} = {{", .{opt_name});
                    defer { unsafe { alloc.free(open); } }
                    try writeLine(alloc, out, depth, open);
                    try writeOptionMap(alloc, out, depth + 1, sub);
                    try writeLine(alloc, out, depth, "};");
                }
            },
            .str => |s| {
                const line = if (std.mem.eql(u8, opt_name, "optimize_for"))
                    try std.fmt.allocPrint(alloc, "option {s} = {s};", .{ opt_name, s })
                else
                    try std.fmt.allocPrint(alloc, "option {s} = \"{s}\";", .{ opt_name, s });
                defer { unsafe { alloc.free(line); } }
                try writeLine(alloc, out, depth, line);
            },
            .boolean => |b| {
                const line = try std.fmt.allocPrint(alloc, "option {s} = {s};", .{ opt_name, if (b) "true" else "false" });
                defer { unsafe { alloc.free(line); } }
                try writeLine(alloc, out, depth, line);
            },
            .list => {},
        }
    }
    if (entries.len > 0 && trailing_blank) try writeBlank(alloc, out, depth);
}

pub fn writeField(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize, f: Field): !void {
    let line: std.ArrayListUnmanaged(u8) = .empty;
    defer line.deinit(alloc);

    if (f.oneof == null) {
        if (m := f.map) {
            const mp = try std.fmt.allocPrint(alloc, "map<{s},{s}> ", .{ m.from, m.to });
            defer { unsafe { alloc.free(mp); } }
            try line.appendSlice(alloc, mp);
        } else if (f.repeated) {
            try line.appendSlice(alloc, "repeated ");
        } else if (f.required) {
            try line.appendSlice(alloc, "required ");
        } else {
            try line.appendSlice(alloc, "optional ");
        }
    }

    if (f.map == null) {
        try line.appendSlice(alloc, f.field_type);
        try line.append(alloc, ' ');
    }
    const tail = try std.fmt.allocPrint(alloc, "{s} = {d}", .{ f.name, f.tag });
    defer { unsafe { alloc.free(tail); } }
    try line.appendSlice(alloc, tail);

    if (f.options.len > 0) {
        const opts = try formatInlineOptions(alloc, f.options);
        defer { unsafe { alloc.free(opts); } }
        try line.appendSlice(alloc, " [");
        try line.appendSlice(alloc, opts);
        try line.append(alloc, ']');
    }
    try line.append(alloc, ';');
    try writeLine(alloc, out, depth, line.items);
}

pub fn writeEnum(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize, e: Enum): !void {
    const header = try std.fmt.allocPrint(alloc, "enum {s} {{", .{e.name});
    defer { unsafe { alloc.free(header); } }
    try writeLine(alloc, out, depth, header);
    try writeOptions(alloc, out, depth + 1, e.options, false);
    for (v of e.values) {
        const opts = try formatInlineOptions(alloc, v.options);
        defer { unsafe { alloc.free(opts); } }
        const line = if (opts.len > 0)
            try std.fmt.allocPrint(alloc, "{s} = {d} [{s}];", .{ v.name, v.value, opts })
        else
            try std.fmt.allocPrint(alloc, "{s} = {d};", .{ v.name, v.value });
        defer { unsafe { alloc.free(line); } }
        try writeLine(alloc, out, depth + 1, line);
    }
    try writeLine(alloc, out, depth, "}");
    try writeBlank(alloc, out, depth);
}

pub fn writeMessage(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize, m: ProtoMessage): !void {
    const header = try std.fmt.allocPrint(alloc, "message {s} {{", .{m.name});
    defer { unsafe { alloc.free(header); } }
    try writeLine(alloc, out, depth, header);
    try writeOptions(alloc, out, depth, m.options, true);
    for (e of m.enums) try writeEnum(alloc, out, depth + 1, e);
    for (sub of m.messages) try writeMessage(alloc, out, depth + 1, sub);

    let oneof_names: std.ArrayListUnmanaged([]const u8) = .empty;
    defer oneof_names.deinit(alloc);

    for (f of m.fields) {
        if (oname := f.oneof) {
            let exists = false;
            for (seen of oneof_names.items) {
                if (std.mem.eql(u8, seen, oname)) { exists = true; break; }
            }
            if (!exists) try oneof_names.append(alloc, oname);
        } else {
            try writeField(alloc, out, depth + 1, f);
        }
    }

    for (oname of oneof_names.items) {
        const oh = try std.fmt.allocPrint(alloc, "oneof {s} {{", .{oname});
        defer { unsafe { alloc.free(oh); } }
        try writeLine(alloc, out, depth + 1, oh);
        for (f of m.fields) {
            if (fo := f.oneof) {
                if (std.mem.eql(u8, fo, oname)) try writeField(alloc, out, depth + 2, f);
            }
        }
        try writeLine(alloc, out, depth + 1, "}");
    }

    try writeLine(alloc, out, depth, "}");
    try writeBlank(alloc, out, depth);
}

pub fn writeRpc(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize, rpc: RpcMethod): !void {
    const c_stream: []const u8 = if (rpc.client_streaming) "stream " else "";
    const s_stream: []const u8 = if (rpc.server_streaming) "stream " else "";
    const def = try std.fmt.allocPrint(alloc, "rpc {s}({s}{s}) returns ({s}{s})", .{
        rpc.name, c_stream, rpc.input_type, s_stream, rpc.output_type,
    });
    defer { unsafe { alloc.free(def); } }

    if (rpc.options.len > 0) {
        const open = try std.fmt.allocPrint(alloc, "{s} {{", .{def});
        defer { unsafe { alloc.free(open); } }
        try writeLine(alloc, out, depth, open);
        try writeOptions(alloc, out, depth + 1, rpc.options, false);
        try writeLine(alloc, out, depth, "}");
    } else {
        const closed = try std.fmt.allocPrint(alloc, "{s};", .{def});
        defer { unsafe { alloc.free(closed); } }
        try writeLine(alloc, out, depth, closed);
    }
}

pub fn writeService(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize, s: Service): !void {
    const header = try std.fmt.allocPrint(alloc, "service {s} {{", .{s.name});
    defer { unsafe { alloc.free(header); } }
    try writeLine(alloc, out, depth, header);
    try writeOptions(alloc, out, depth, s.options, true);
    for (rpc of s.methods) try writeRpc(alloc, out, depth + 1, rpc);
    try writeLine(alloc, out, depth, "}");
    try writeBlank(alloc, out, depth);
}

pub fn stringify(alloc: std.mem.Allocator, schema: Schema): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    const syn = try std.fmt.allocPrint(alloc, "syntax = \"proto{d}\";", .{schema.syntax});
    defer { unsafe { alloc.free(syn); } }
    try writeLine(alloc, &out, 0, syn);
    try writeBlank(alloc, &out, 0);

    if (pkg := schema.package) {
        const pline = try std.fmt.allocPrint(alloc, "package {s};", .{pkg});
        defer { unsafe { alloc.free(pline); } }
        try writeLine(alloc, &out, 0, pline);
        try writeBlank(alloc, &out, 0);
    }

    for (imp of schema.imports) {
        const iline = try std.fmt.allocPrint(alloc, "import \"{s}\";", .{imp});
        defer { unsafe { alloc.free(iline); } }
        try writeLine(alloc, &out, 0, iline);
        try writeBlank(alloc, &out, 0);
    }

    try writeOptions(alloc, &out, 0, schema.options, true);
    for (e of schema.enums) try writeEnum(alloc, &out, 0, e);
    for (m of schema.messages) try writeMessage(alloc, &out, 0, m);
    for (s of schema.services) try writeService(alloc, &out, 0, s);

    return out.toOwnedSlice(alloc);
}
