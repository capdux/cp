import { encodeCodepoint } from "cap:utf8";
import { formatFlagsString, TokenQuantifierKind } from "./tokenizer.cp";
import { AstNode, NodeType, CharacterClassKind } from "./parser.cp";
const std = @import("std");

pub struct OnigurumaRegex {
    pattern: []u8,
    flags: []u8,
}

fn appendCodepoint(alloc: std.mem.Allocator, out: *std.ArrayList(u8), cp: u32, in_class: bool): !void {
    if (cp == 0x09) {
        try out.appendSlice(alloc, "\\t");
        return;
    }
    if (cp == 0x0A) {
        try out.appendSlice(alloc, "\\n");
        return;
    }
    if (cp == 0x0D) {
        try out.appendSlice(alloc, "\\r");
        return;
    }
    if (cp == 0x0C) {
        try out.appendSlice(alloc, "\\f");
        return;
    }
    if (cp == 0x0B) {
        try out.appendSlice(alloc, "\\v");
        return;
    }
    if (cp == 0x00) {
        try out.appendSlice(alloc, "\\0");
        return;
    }
    if (cp < 0x80) {
        const b: u8 = @intCast(cp);
        const need_esc = if (in_class)
            (b == '\\' || b == ']' || b == '[' || b == '^' || b == '-')
        else
            (b == '\\' || b == '.' || b == '*' || b == '+' || b == '?' || b == '(' || b == ')' || b == '[' || b == ']' || b == '{' || b == '}' || b == '|' || b == '^' || b == '$');
        if (need_esc) try out.append(alloc, '\\');
        try out.append(alloc, b);
        return;
    }
    let buf: [4]u8 = [0, 0, 0, 0];
    const n = encodeCodepoint(cp, &buf);
    if (n > 0) {
        try out.appendSlice(alloc, buf[0..n]);
    }
}

fn appendUint(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: u32): !void {
    let tmp: [16]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return;
    try out.appendSlice(alloc, s);
}

fn emitAlternatives(alloc: std.mem.Allocator, out: *std.ArrayList(u8), alts: []const AstNode): !void {
    for (i of 0..alts.len) {
        if (i > 0) try out.append(alloc, '|');
        try emitNode(alloc, out, alts[i]);
    }
}

fn emitNode(alloc: std.mem.Allocator, out: *std.ArrayList(u8), node: AstNode): !void {
    if (node.kind == .regex) {
        try emitAlternatives(alloc, out, node.body);
        return;
    }
    if (node.kind == .alternative) {
        for (child of node.body) {
            try emitNode(alloc, out, child);
        }
        return;
    }
    if (node.kind == .character) {
        try appendCodepoint(alloc, out, node.value, false);
        return;
    }
    if (node.kind == .character_set) {
        if (node.charset_kind == .dot) {
            try out.append(alloc, '.');
        } else if (node.charset_kind == .digit) {
            try out.appendSlice(alloc, if (node.negate) "\\D" else "\\d");
        } else if (node.charset_kind == .word) {
            try out.appendSlice(alloc, if (node.negate) "\\W" else "\\w");
        } else if (node.charset_kind == .space) {
            try out.appendSlice(alloc, if (node.negate) "\\S" else "\\s");
        } else if (node.charset_kind == .hex) {
            try out.appendSlice(alloc, if (node.negate) "\\H" else "\\h");
        } else if (node.charset_kind == .newline) {
            try out.appendSlice(alloc, "\\R");
        } else if (node.charset_kind == .text_segment) {
            try out.appendSlice(alloc, "\\X");
        } else if (node.charset_kind == .any) {
            try out.appendSlice(alloc, "\\O");
        } else if (node.charset_kind == .posix) {
            try out.appendSlice(alloc, "[:");
            if (node.negate) try out.append(alloc, '^');
            try out.appendSlice(alloc, node.name);
            try out.appendSlice(alloc, ":]");
        } else if (node.charset_kind == .property) {
            try out.appendSlice(alloc, if (node.negate) "\\P{" else "\\p{");
            try out.appendSlice(alloc, node.name);
            try out.append(alloc, '}');
        }
        return;
    }
    if (node.kind == .character_class) {
        try out.append(alloc, '[');
        if (node.negate) try out.append(alloc, '^');
        for (i of 0..node.body.len) {
            if (i > 0 && node.cc_kind == .intersection_kind) {
                try out.appendSlice(alloc, "&&");
            }
            const elem = node.body[i];
            if (elem.kind == .character) {
                try appendCodepoint(alloc, out, elem.value, true);
            } else if (elem.kind == .character_class_range) {
                try appendCodepoint(alloc, out, elem.min_cp, true);
                try out.append(alloc, '-');
                try appendCodepoint(alloc, out, elem.max_cp, true);
            } else {
                try emitNode(alloc, out, elem);
            }
        }
        try out.append(alloc, ']');
        return;
    }
    if (node.kind == .assertion || node.kind == .backreference || node.kind == .subroutine || node.kind == .named_callout) {
        try out.appendSlice(alloc, node.raw);
        return;
    }
    if (node.kind == .directive) {
        if (node.directive_kind == .keep) {
            try out.appendSlice(alloc, "\\K");
        } else {
            try out.appendSlice(alloc, "(?");
            try out.appendSlice(alloc, node.enable_flags);
            if (node.disable_flags.len > 0) {
                try out.append(alloc, '-');
                try out.appendSlice(alloc, node.disable_flags);
            }
            try out.append(alloc, ')');
        }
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
        try emitAlternatives(alloc, out, node.body);
        try out.append(alloc, ')');
        return;
    }
    if (node.kind == .group) {
        if (node.atomic) {
            try out.appendSlice(alloc, "(?>");
        } else if (node.enable_flags.len > 0 || node.disable_flags.len > 0) {
            try out.appendSlice(alloc, "(?");
            try out.appendSlice(alloc, node.enable_flags);
            if (node.disable_flags.len > 0) {
                try out.append(alloc, '-');
                try out.appendSlice(alloc, node.disable_flags);
            }
            try out.append(alloc, ':');
        } else {
            try out.appendSlice(alloc, "(?:");
        }
        try emitAlternatives(alloc, out, node.body);
        try out.append(alloc, ')');
        return;
    }
    if (node.kind == .lookaround_assertion) {
        if (node.lookbehind) {
            try out.appendSlice(alloc, if (node.negate) "(?<!" else "(?<=");
        } else {
            try out.appendSlice(alloc, if (node.negate) "(?!" else "(?=");
        }
        try emitAlternatives(alloc, out, node.body);
        try out.append(alloc, ')');
        return;
    }
    if (node.kind == .absence_function) {
        try out.appendSlice(alloc, "(?~");
        try emitAlternatives(alloc, out, node.body);
        try out.append(alloc, ')');
        return;
    }
    if (node.kind == .quantifier) {
        if (node.body.len > 0) {
            try emitNode(alloc, out, node.body[0]);
        }
        if (node.min == 0 && !node.has_max) {
            try out.append(alloc, '*');
        } else if (node.min == 1 && !node.has_max) {
            try out.append(alloc, '+');
        } else if (node.min == 0 && node.has_max && node.max == 1) {
            try out.append(alloc, '?');
        } else if (node.has_max && node.min == node.max) {
            try out.append(alloc, '{');
            try appendUint(alloc, out, node.min);
            try out.append(alloc, '}');
        } else {
            try out.append(alloc, '{');
            try appendUint(alloc, out, node.min);
            try out.append(alloc, ',');
            if (node.has_max) try appendUint(alloc, out, node.max);
            try out.append(alloc, '}');
        }
        if (node.quantifier_kind == .lazy) {
            try out.append(alloc, '?');
        } else if (node.quantifier_kind == .possessive) {
            try out.append(alloc, '+');
        }
        return;
    }
}

pub fn generate(alloc: std.mem.Allocator, ast: AstNode): !OnigurumaRegex {
    let out: std.ArrayList(u8) = .empty;
    try emitNode(alloc, &out, ast);
    const flags_str = try formatFlagsString(alloc, ast.flags);
    return OnigurumaRegex{
        pattern: try out.toOwnedSlice(alloc),
        flags: flags_str,
    };
}
