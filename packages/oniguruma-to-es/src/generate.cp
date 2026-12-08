import { encodeCodepoint } from "cap:utf8";
import { ResolvedOptions, formatEsFlags } from "./options.cp";
import { EsNode, EsNodeKind, TransformResult } from "./transform.cp";
const std = @import("std");

pub struct GeneratedEsRegex {
    pattern: []u8,
    flags: []u8,
}

fn isDigitCharCode(cp: u32): bool {
    return cp >= '0' && cp <= '9';
}

fn needsEsCharEscape(b: u8, in_char_class: bool, use_flag_v: bool): bool {
    if (in_char_class) {
        if (b == '\\' || b == ']' || b == '-' || b == '^' || b == '/') return true;
        if (use_flag_v) {
            if (b == '[' || b == '&' || b == '(' || b == ')' || b == '{' || b == '}' || b == '+' || b == '~' || b == '!' || b == '#' || b == '%' || b == ',' || b == ':' || b == ';' || b == '<' || b == '=' || b == '>' || b == '@' || b == '`') {
                return true;
            }
        }
        return false;
    }
    return b == '\\' || b == '/' || b == '.' || b == '*' || b == '+' || b == '?' || b == '(' || b == ')' || b == '[' || b == ']' || b == '{' || b == '}' || b == '|' || b == '^' || b == '$';
}

pub fn appendEsChar(alloc: std.mem.Allocator, out: *std.ArrayList(u8), cp: u32, in_char_class: bool, use_flag_v: bool): !void {
    if (cp == 0x09) { try out.appendSlice(alloc, "\\t"); return; }
    if (cp == 0x0A) { try out.appendSlice(alloc, "\\n"); return; }
    if (cp == 0x0B) { try out.appendSlice(alloc, "\\v"); return; }
    if (cp == 0x0C) { try out.appendSlice(alloc, "\\f"); return; }
    if (cp == 0x0D) { try out.appendSlice(alloc, "\\r"); return; }
    if (cp == 0x00) { try out.appendSlice(alloc, "\\0"); return; }
    if (cp < 0x20 || cp == 0x7F) {
        let hbuf: [8]u8 = undefined;
        const hs = std.fmt.bufPrint(&hbuf, "\\x{X:0>2}", .{cp}) catch return;
        try out.appendSlice(alloc, hs);
        return;
    }
    if (cp < 0x80) {
        const b: u8 = @intCast(cp);
        if (needsEsCharEscape(b, in_char_class, use_flag_v)) {
            try out.append(alloc, '\\');
        }
        try out.append(alloc, b);
        return;
    }
    if (cp == 0x2028) { try out.appendSlice(alloc, "\\u2028"); return; }
    if (cp == 0x2029) { try out.appendSlice(alloc, "\\u2029"); return; }
    let buf: [4]u8 = [0, 0, 0, 0];
    const n = encodeCodepoint(cp, &buf);
    if (n > 0) {
        try out.appendSlice(alloc, buf[0..n]);
    }
}

fn appendU32(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u32): !void {
    let tmp: [16]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return;
    try out.appendSlice(alloc, s);
}

fn appendQuantifierSuffix(alloc: std.mem.Allocator, out: *std.ArrayList(u8), node: EsNode): !void {
    if (node.min == 0 && !node.has_max) {
        try out.append(alloc, '*');
    } else if (node.min == 1 && !node.has_max) {
        try out.append(alloc, '+');
    } else if (node.min == 0 && node.has_max && node.max == 1) {
        try out.append(alloc, '?');
    } else if (node.has_max && node.min == node.max) {
        try out.append(alloc, '{');
        try appendU32(alloc, out, node.min);
        try out.append(alloc, '}');
    } else {
        try out.append(alloc, '{');
        try appendU32(alloc, out, node.min);
        try out.append(alloc, ',');
        if (node.has_max) try appendU32(alloc, out, node.max);
        try out.append(alloc, '}');
    }
    if (node.lazy) try out.append(alloc, '?');
}

fn appendGroupPrefix(alloc: std.mem.Allocator, out: *std.ArrayList(u8), node: EsNode, use_flag_mods: bool): !void {
    if (use_flag_mods && (node.enable_i || node.disable_i || node.enable_s || node.disable_s)) {
        try out.appendSlice(alloc, "(?");
        if (node.enable_i) try out.append(alloc, 'i');
        if (node.enable_s) try out.append(alloc, 's');
        if (node.disable_i || node.disable_s) {
            try out.append(alloc, '-');
            if (node.disable_i) try out.append(alloc, 'i');
            if (node.disable_s) try out.append(alloc, 's');
        }
        try out.append(alloc, ':');
        return;
    }
    try out.appendSlice(alloc, "(?:");
}

fn emitAlternatives(alloc: std.mem.Allocator, out: *std.ArrayList(u8), alts: []const EsNode, opts: ResolvedOptions): !void {
    for (i of 0..alts.len) {
        if (i > 0) try out.append(alloc, '|');
        try emitEsNode(alloc, out, alts[i], opts);
    }
}

fn emitEsNode(alloc: std.mem.Allocator, out: *std.ArrayList(u8), node: EsNode, opts: ResolvedOptions): !void {
    if (node.kind == .regex) {
        try emitAlternatives(alloc, out, node.body, opts);
        return;
    }
    if (node.kind == .alternative) {
        for (child of node.body) {
            try emitEsNode(alloc, out, child, opts);
        }
        return;
    }
    if (node.kind == .character) {
        try appendEsChar(alloc, out, node.value, false, opts.use_flag_v);
        return;
    }
    if (node.kind == .raw_pattern || node.kind == .assertion) {
        try out.appendSlice(alloc, node.raw);
        return;
    }
    if (node.kind == .backreference) {
        if (node.name.len > 0) {
            try out.appendSlice(alloc, "\\k<");
            try out.appendSlice(alloc, node.name);
            try out.append(alloc, '>');
        } else if (node.value > 0) {
            try out.append(alloc, '\\');
            try appendU32(alloc, out, node.value);
        }
        return;
    }
    if (node.kind == .character_class) {
        try out.append(alloc, '[');
        if (node.negate) try out.append(alloc, '^');
        for (i of 0..node.body.len) {
            if (i > 0 && node.intersection && opts.use_flag_v) {
                try out.appendSlice(alloc, "&&");
            }
            const elem = node.body[i];
            if (elem.kind == .character) {
                try appendEsChar(alloc, out, elem.value, true, opts.use_flag_v);
            } else if (elem.kind == .character_class_range) {
                try appendEsChar(alloc, out, elem.min_cp, true, opts.use_flag_v);
                try out.append(alloc, '-');
                try appendEsChar(alloc, out, elem.max_cp, true, opts.use_flag_v);
            } else if (elem.kind == .character_class) {
                if (opts.use_flag_v) {
                    try emitEsNode(alloc, out, elem, opts);
                } else {
                    for (sub of elem.body) {
                        if (sub.kind == .character) {
                            try appendEsChar(alloc, out, sub.value, true, false);
                        } else if (sub.kind == .character_class_range) {
                            try appendEsChar(alloc, out, sub.min_cp, true, false);
                            try out.append(alloc, '-');
                            try appendEsChar(alloc, out, sub.max_cp, true, false);
                        } else {
                            try out.appendSlice(alloc, sub.raw);
                        }
                    }
                }
            } else {
                try out.appendSlice(alloc, elem.raw);
            }
        }
        try out.append(alloc, ']');
        return;
    }
    if (node.kind == .capturing_group) {
        if (node.name.len > 0) {
            try out.appendSlice(alloc, "(?<");
            try out.appendSlice(alloc, node.name);
            try out.append(alloc, '>');
        } else {
            try out.append(alloc, '(');
        }
        try emitAlternatives(alloc, out, node.body, opts);
        try out.append(alloc, ')');
        return;
    }
    if (node.kind == .non_capturing_group) {
        try appendGroupPrefix(alloc, out, node, opts.use_flag_mods);
        try emitAlternatives(alloc, out, node.body, opts);
        try out.append(alloc, ')');
        return;
    }
    if (node.kind == .lookaround) {
        if (node.lookbehind) {
            try out.appendSlice(alloc, if (node.negate) "(?<!" else "(?<=");
        } else {
            try out.appendSlice(alloc, if (node.negate) "(?!" else "(?=");
        }
        try emitAlternatives(alloc, out, node.body, opts);
        try out.append(alloc, ')');
        return;
    }
    if (node.kind == .quantifier) {
        if (node.body.len > 0) {
            const target = node.body[0];
            const needs_wrap = (target.kind == .quantifier);
            if (needs_wrap) try out.appendSlice(alloc, "(?:");
            try emitEsNode(alloc, out, target, opts);
            if (needs_wrap) try out.append(alloc, ')');
        }
        try appendQuantifierSuffix(alloc, out, node);
        return;
    }
}

pub fn generateEs(alloc: std.mem.Allocator, tr: TransformResult, opts: ResolvedOptions): !GeneratedEsRegex {
    let out: std.ArrayList(u8) = .empty;
    try emitEsNode(alloc, &out, tr.root, opts);
    const flags_str = try formatEsFlags(alloc, tr.es_flags);
    return GeneratedEsRegex{
        pattern: try out.toOwnedSlice(alloc),
        flags: flags_str,
    };
}
