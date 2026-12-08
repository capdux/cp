const std = @import("std");
import { strEq, trim } from "cap:ascii";

pub err BuildCheckError {
    InvalidType,
    InvalidSymbolName,
    InvalidFunctionName,
    InvalidHeader,
    InvalidFeature,
    CompilerNotDetected,
    MsvsVersionNotFound,
    OutOfMemory,
}

pub enum LangType {
    c,
    cxx,
}

pub enum CompilerKind {
    unknown,
    gnu,
    clang,
    msvc,
}

pub struct CompilerVersion {
    pub major: u32 = 0,
    pub minor: u32 = 0,
    pub patch: u32 = 0,
}

pub struct CompilerProbeResult {
    pub kind: CompilerKind,
    pub version: CompilerVersion,
}

pub const DEFAULT_HEADERS_POSIX: [11][]const u8 = .{
    "stdio.h",
    "sys/types.h",
    "sys/stat.h",
    "stdlib.h",
    "stddef.h",
    "memory.h",
    "string.h",
    "strings.h",
    "inttypes.h",
    "stdint.h",
    "unistd.h",
};

pub const DEFAULT_HEADERS_MSVC: [1][]const u8 = .{
    "windows.h",
};

pub fn parseLangType(s: []const u8): !LangType {
    if (strEq(s, "c")) return .c;
    if (strEq(s, "c++")) return .cxx;
    return error.InvalidType;
}

pub fn langFlag(lang: LangType): []const u8 {
    return switch (lang) {
        .c => "c",
        .cxx => "c++",
    };
}

pub fn isHeaderDecorated(header: []const u8): bool {
    if (header.len < 3) return false;
    if (header[0] == '"' && header[header.len - 1] == '"') return true;
    if (header[0] == '<' && header[header.len - 1] == '>') return true;
    return false;
}

pub fn normalizeHeader(allocator: std.mem.Allocator, header: []const u8): ![]u8 {
    if (header.len == 0) return error.InvalidHeader;
    if (isHeaderDecorated(header)) {
        return try allocator.dupe(u8, header);
    }
    return try std.fmt.allocPrint(allocator, "<{s}>", .{header});
}

pub fn stripHeaderDecoration(header: []const u8): []const u8 {
    if (isHeaderDecorated(header)) {
        return header[1 .. header.len - 1];
    }
    return header;
}

pub fn renderHeaders(allocator: std.mem.Allocator, headers: []const []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (hdr of headers) {
        if (hdr.len == 0) return error.InvalidHeader;
        const norm = try normalizeHeader(allocator, hdr);
        defer allocator.free(norm);
        try out.appendSlice(allocator, "#include ");
        try out.appendSlice(allocator, norm);
        try out.append(allocator, '\n');
    }
    return try out.toOwnedSlice(allocator);
}

pub fn makeDefine(allocator: std.mem.Allocator, name: []const u8, rendered: bool): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    if (rendered) {
        try out.appendSlice(allocator, "HAVE_");
    }
    for (c of name) {
        if (c == '*') {
            try out.append(allocator, 'P');
        } else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') {
            try out.append(allocator, c);
        } else if (c >= 'a' && c <= 'z') {
            try out.append(allocator, c - 32);
        } else {
            try out.append(allocator, '_');
        }
    }
    if (rendered) {
        try out.appendSlice(allocator, "=1");
    }
    return try out.toOwnedSlice(allocator);
}

pub fn formatDeclName(symbol_name: []const u8): []const u8 {
    if (paren := std.mem.indexOfScalar(u8, symbol_name, '(')) {
        let end = paren;
        while (end > 0 && symbol_name[end - 1] == ' ') end -= 1;
        return symbol_name[0..end];
    }
    return symbol_name;
}

pub fn formatDeclUse(allocator: std.mem.Allocator, symbol_name: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let replaced_open = false;
    let replaced_close = false;
    for (c of symbol_name) {
        if (c == '(' && !replaced_open) {
            try out.appendSlice(allocator, "((");
            replaced_open = true;
        } else if (c == ')' && !replaced_close) {
            try out.appendSlice(allocator, ") 0)");
            replaced_close = true;
        } else if (c == ',') {
            try out.appendSlice(allocator, ") 0, (");
        } else {
            try out.append(allocator, c);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn buildDeclaredCheckCode(allocator: std.mem.Allocator, headers_list: []const u8, symbol_name: []const u8): ![]u8 {
    const decl_name = formatDeclName(symbol_name);
    const decl_use = try formatDeclUse(allocator, symbol_name);
    defer allocator.free(decl_use);
    return try std.fmt.allocPrint(
        allocator,
        "\n{s}\n\nint\nmain ()\n{{\n#ifndef {s}\n#ifdef __cplusplus\n  (void) {s};\n#else\n  (void) {s};\n#endif\n#endif\n\n  ;\n  return 0;\n}}",
        .{ headers_list, decl_name, decl_use, decl_name },
    );
}

pub fn buildFunctionCheckCode(allocator: std.mem.Allocator, func_name: []const u8): ![]u8 {
    return try std.fmt.allocPrint(
        allocator,
        "\n#define {s} innocuous_{s}\n#include <limits.h>\n#undef {s}\n#ifdef __cplusplus\nextern \"C\"\n#endif\nchar {s} ();\n#if defined __stub_{s} || defined __stub___{s}\nchoke me\n#endif\n\nint\nmain ()\n{{\nreturn {s} ();\n  ;\n  return 0;\n}}",
        .{ func_name, func_name, func_name, func_name, func_name, func_name, func_name },
    );
}

pub fn buildHeaderCheckCode(allocator: std.mem.Allocator, headers_list: []const u8): ![]u8 {
    return try std.fmt.allocPrint(allocator, "\n{s}\n\nint\nmain ()\n{{\n  return 0;\n}}", .{headers_list});
}

pub fn buildStrerrorRCharPCode(allocator: std.mem.Allocator, headers_list: []const u8): ![]u8 {
    return try std.fmt.allocPrint(
        allocator,
        "\n{s}\n\nint\nmain ()\n{{\nchar buf[100];\nchar x = *strerror_r (0, buf, sizeof buf);\nchar *p = strerror_r (0, buf, sizeof buf);\nreturn !p || x;\n  ;\n  return 0;\n}}",
        .{headers_list},
    );
}

pub fn parseGnuClangProbeOutput(stdout: []const u8): CompilerProbeResult? {
    const trimmed = trim(stdout);
    let parts: [7][]const u8 = .{ "", "", "", "", "", "", "" };
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < trimmed.len && count < 7) {
        while (pos < trimmed.len && trimmed[pos] == ' ') pos += 1;
        if (pos >= trimmed.len) break;
        let end = pos;
        while (end < trimmed.len && trimmed[end] != ' ') end += 1;
        parts[count] = trimmed[pos..end];
        count += 1;
        pos = end;
    }
    if (count != 7) return null;

    if (strEq(parts[0], "1")) {
        const maj = std.fmt.parseInt(u32, parts[4], 10) catch return null;
        const min = std.fmt.parseInt(u32, parts[5], 10) catch return null;
        const pat = std.fmt.parseInt(u32, parts[6], 10) catch return null;
        return CompilerProbeResult{
            kind: .clang,
            version: CompilerVersion{ major: maj, minor: min, patch: pat },
        };
    }
    const maj = std.fmt.parseInt(u32, parts[1], 10) catch return null;
    const min = std.fmt.parseInt(u32, parts[2], 10) catch return null;
    const pat = std.fmt.parseInt(u32, parts[3], 10) catch return null;
    return CompilerProbeResult{
        kind: .gnu,
        version: CompilerVersion{ major: maj, minor: min, patch: pat },
    };
}

pub fn parseMsvcProbeOutput(stdout: []const u8): CompilerProbeResult? {
    const trimmed = trim(stdout);
    if (trimmed.len == 0) return null;
    const ver = std.fmt.parseInt(u32, trimmed, 10) catch return null;
    return CompilerProbeResult{
        kind: .msvc,
        version: CompilerVersion{ major: ver, minor: 0, patch: 0 },
    };
}
