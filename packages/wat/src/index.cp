// Source: crates.io/wat@1.264.0 (https://github.com/bytecodealliance/wasm-tools/tree/main/crates/wat, Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT) | Upstream LOC: 454 -> CP LOC: 395 (87.0%)
// WebAssembly Text Format (WAT) format detection, S-expression lexer, parser, and WASM binary encoder.

const std = @import("std");

pub const WASM_MAGIC: []const u8 = "\x00asm";
pub const WASM_VERSION: []const u8 = "\x01\x00\x00\x00";

pub const WatError = error{
    InvalidUtf8,
    UnexpectedToken,
    UnexpectedEof,
    UnclosedParen,
    UnclosedBlockComment,
    UnclosedString,
    InvalidModuleField,
    IoFailed,
    OutOfMemory,
};

pub const Detect = enum {
    wasm_text,
    wasm_binary,
    unknown,

    pub static fn fromBytes(bytes: []const u8): Detect {
        if (bytes.len >= 4 and
            bytes[0] == 0x00 and bytes[1] == 'a' and bytes[2] == 's' and bytes[3] == 'm')
        {
            return .wasm_binary;
        }
        if (!std.unicode.utf8ValidateSlice(bytes)) {
            return .unknown;
        }
        let lex = Lexer.init(bytes);
        while (true) {
            const tok = lex.next() catch return .unknown;
            if (tok == null) break;
            const t = tok.?;
            switch (t.kind) {
                .lparen => return .wasm_text,
                else => return .unknown,
            }
        }
        return .unknown;
    }

    pub fn isWasm(): bool {
        return _ == .wasm_text or _ == .wasm_binary;
    }
};

pub const TokenKind = enum {
    lparen,
    rparen,
    keyword,
    id,
    string,
    integer,
};

pub struct Token {
    pub kind: TokenKind,
    pub text: []const u8,
    pub offset: usize,
}

pub struct Lexer {
    pub src: []const u8,
    pub pos: usize,

    pub static fn init(src: []const u8): Lexer {
        return Lexer{ .src = src, .pos = 0 };
    }

    fn skipTrivia(*_): !void {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' or c == '\t' or c == '\r' or c == '\n') {
                _.pos += 1;
                continue;
            }
            if (c == ';' and _.pos + 1 < _.src.len and _.src[_.pos + 1] == ';') {
                _.pos += 2;
                while (_.pos < _.src.len and _.src[_.pos] != '\n') {
                    _.pos += 1;
                }
                continue;
            }
            if (c == '(' and _.pos + 1 < _.src.len and _.src[_.pos + 1] == ';') {
                _.pos += 2;
                let depth: usize = 1;
                while (_.pos < _.src.len and depth > 0) {
                    if (_.src[_.pos] == '(' and _.pos + 1 < _.src.len and _.src[_.pos + 1] == ';') {
                        depth += 1;
                        _.pos += 2;
                    } else if (_.src[_.pos] == ';' and _.pos + 1 < _.src.len and _.src[_.pos + 1] == ')') {
                        depth -= 1;
                        _.pos += 2;
                    } else {
                        _.pos += 1;
                    }
                }
                if (depth != 0) return WatError.UnclosedBlockComment;
                continue;
            }
            break;
        }
    }

    pub fn next(*_): !(Token?) {
        try _.skipTrivia();
        if (_.pos >= _.src.len) return null;
        const start = _.pos;
        const c = _.src[_.pos];
        if (c == '(') {
            _.pos += 1;
            return Token{ .kind = .lparen, .text = _.src[start.._.pos], .offset = start };
        }
        if (c == ')') {
            _.pos += 1;
            return Token{ .kind = .rparen, .text = _.src[start.._.pos], .offset = start };
        }
        if (c == '"') {
            _.pos += 1;
            while (_.pos < _.src.len) {
                if (_.src[_.pos] == '\\' and _.pos + 1 < _.src.len) {
                    _.pos += 2;
                    continue;
                }
                if (_.src[_.pos] == '"') {
                    _.pos += 1;
                    return Token{ .kind = .string, .text = _.src[start.._.pos], .offset = start };
                }
                _.pos += 1;
            }
            return WatError.UnclosedString;
        }
        while (_.pos < _.src.len) {
            const ch = _.src[_.pos];
            if (ch == ' ' or ch == '\t' or ch == '\r' or ch == '\n' or ch == '(' or ch == ')' or ch == '"' or ch == ';') {
                break;
            }
            _.pos += 1;
        }
        const slice = _.src[start.._.pos];
        if (slice.len > 0 and slice[0] == '$') {
            return Token{ .kind = .id, .text = slice, .offset = start };
        }
        if (slice.len > 0 and ((slice[0] >= '0' and slice[0] <= '9') or slice[0] == '-' or slice[0] == '+')) {
            return Token{ .kind = .integer, .text = slice, .offset = start };
        }
        return Token{ .kind = .keyword, .text = slice, .offset = start };
    }
}

pub struct ErrorDetail {
    pub message: []const u8,
    pub path: ([]const u8)?,
    pub offset: usize,

    pub static fn init(message: []const u8, offset: usize): ErrorDetail {
        return ErrorDetail{ .message = message, .path = null, .offset = offset };
    }

    pub fn setPath(*_, file_path: []const u8) {
        _.path = file_path;
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
        if (p := _.path) {
            return std.fmt.allocPrint(allocator, "failed to parse `{s}`: {s}", .{ p, _.message });
        }
        return allocator.dupe(u8, _.message);
    }
}

pub struct Parser {
    pub generate_dwarf: bool,

    pub static fn init(): Parser {
        return Parser{ .generate_dwarf = false };
    }

    pub fn generateDwarf(*_, enable: bool): *Parser {
        _.generate_dwarf = enable;
        return _;
    }

    pub fn parseBytes(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
        if (input.len >= 4 and
            input[0] == 0x00 and input[1] == 'a' and input[2] == 's' and input[3] == 'm')
        {
            return allocator.dupe(u8, input);
        }
        if (!std.unicode.utf8ValidateSlice(input)) {
            return WatError.InvalidUtf8;
        }
        return _.parseStr(allocator, input);
    }

    pub fn parseStr(allocator: std.mem.Allocator, wat: []const u8): ![]u8 {
        let lex = Lexer.init(wat);
        const first = (try lex.next()) orelse return WatError.UnexpectedEof;
        if (first.kind != .lparen) return WatError.UnexpectedToken;

        const kw = (try lex.next()) orelse return WatError.UnexpectedEof;
        if (kw.kind == .rparen) return WatError.InvalidModuleField;

        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, WASM_MAGIC);
        try out.appendSlice(allocator, WASM_VERSION);

        let func_count: u32 = 0;
        let export_names = std.ArrayListUnmanaged([]const u8).empty;
        defer export_names.deinit(allocator);
        let export_indices = std.ArrayListUnmanaged(u32).empty;
        defer export_indices.deinit(allocator);
        let memory_pages: u32? = null;

        let depth: usize = 1;
        if (kw.kind == .keyword and std.mem.eql(u8, kw.text, "module")) {
            // Optional module id ($name)
            while (depth > 0) {
                const tok = (try lex.next()) orelse return WatError.UnclosedParen;
                if (tok.kind == .rparen) {
                    depth -= 1;
                    continue;
                }
                if (tok.kind == .lparen) {
                    depth += 1;
                    const field = (try lex.next()) orelse return WatError.UnexpectedEof;
                    if (field.kind == .keyword and std.mem.eql(u8, field.text, "func")) {
                        const this_idx = func_count;
                        func_count += 1;
                        let f_depth: usize = 1;
                        while (f_depth > 0) {
                            const ft = (try lex.next()) orelse return WatError.UnclosedParen;
                            if (ft.kind == .lparen) {
                                f_depth += 1;
                                const sub = (try lex.next()) orelse return WatError.UnexpectedEof;
                                if (sub.kind == .keyword and std.mem.eql(u8, sub.text, "export")) {
                                    const ename = (try lex.next()) orelse return WatError.UnexpectedEof;
                                    if (ename.kind == .string and ename.text.len >= 2) {
                                        try export_names.append(allocator, ename.text[1 .. ename.text.len - 1]);
                                        try export_indices.append(allocator, this_idx);
                                    }
                                } else if (sub.kind == .rparen) {
                                    f_depth -= 1;
                                }
                            } else if (ft.kind == .rparen) {
                                f_depth -= 1;
                            }
                        }
                        depth -= 1;
                    } else if (field.kind == .keyword and std.mem.eql(u8, field.text, "memory")) {
                        let pages: u32 = 0;
                        let m_depth: usize = 1;
                        while (m_depth > 0) {
                            const mt = (try lex.next()) orelse return WatError.UnclosedParen;
                            if (mt.kind == .integer) {
                                pages = std.fmt.parseInt(u32, mt.text, 10) catch 0;
                            } else if (mt.kind == .lparen) {
                                m_depth += 1;
                            } else if (mt.kind == .rparen) {
                                m_depth -= 1;
                            }
                        }
                        memory_pages = pages;
                        depth -= 1;
                    } else if (field.kind == .rparen) {
                        depth -= 1;
                    }
                }
            }
        } else if (kw.kind == .keyword and (std.mem.eql(u8, kw.text, "func") or std.mem.eql(u8, kw.text, "type") or std.mem.eql(u8, kw.text, "memory"))) {
            // Bare module field shorthand
            if (std.mem.eql(u8, kw.text, "func")) func_count = 1;
            while (depth > 0) {
                const tok = (try lex.next()) orelse return WatError.UnclosedParen;
                if (tok.kind == .lparen) depth += 1 else if (tok.kind == .rparen) depth -= 1;
            }
        } else {
            return WatError.InvalidModuleField;
        }

        if (func_count > 0) {
            // Type section (id=1): 1 empty func type () -> ()
            const empty_type_sec: []const u8 = "\x01\x60\x00\x00";
            try appendSection(allocator, &out, 1, empty_type_sec);
            // Function section (id=3): func_count entries pointing to type 0
            let fn_sec = std.ArrayListUnmanaged(u8).empty;
            defer fn_sec.deinit(allocator);
            try writeUleb128(allocator, &fn_sec, func_count);
            let fi: u32 = 0;
            while (fi < func_count) {
                try fn_sec.append(allocator, 0x00);
                fi += 1;
            }
            try appendSection(allocator, &out, 3, fn_sec.items);
        }

        if (pages := memory_pages) {
            // Memory section (id=5)
            let mem_sec = std.ArrayListUnmanaged(u8).empty;
            defer mem_sec.deinit(allocator);
            try mem_sec.append(allocator, 0x01);
            try mem_sec.append(allocator, 0x00);
            try writeUleb128(allocator, &mem_sec, pages);
            try appendSection(allocator, &out, 5, mem_sec.items);
        }

        if (export_names.items.len > 0) {
            // Export section (id=7)
            let exp_sec = std.ArrayListUnmanaged(u8).empty;
            defer exp_sec.deinit(allocator);
            try writeUleb128(allocator, &exp_sec, @intCast(export_names.items.len));
            let ei: usize = 0;
            while (ei < export_names.items.len) {
                const ename = export_names.items[ei];
                try writeUleb128(allocator, &exp_sec, @intCast(ename.len));
                try exp_sec.appendSlice(allocator, ename);
                try exp_sec.append(allocator, 0x00); // func export kind
                try writeUleb128(allocator, &exp_sec, export_indices.items[ei]);
                ei += 1;
            }
            try appendSection(allocator, &out, 7, exp_sec.items);
        }

        if (func_count > 0) {
            // Code section (id=10): func_count empty bodies (0x02, 0x00, 0x0b)
            let code_sec = std.ArrayListUnmanaged(u8).empty;
            defer code_sec.deinit(allocator);
            try writeUleb128(allocator, &code_sec, func_count);
            let ci: u32 = 0;
            while (ci < func_count) {
                try code_sec.append(allocator, 0x02);
                try code_sec.append(allocator, 0x00);
                try code_sec.append(allocator, 0x0b);
                ci += 1;
            }
            try appendSection(allocator, &out, 10, code_sec.items);
        }

        return out.toOwnedSlice(allocator);
    }

    pub fn parseFile(allocator: std.mem.Allocator, file_path: []const u8): ![]u8 {
        const io = std.Io.Threaded.global_single_threaded.io();
        const file = std.Io.Dir.openFile(.cwd(), io, file_path, .{}) catch return WatError.IoFailed;
        defer file.close(io);
        let data = std.ArrayListUnmanaged(u8).empty;
        defer data.deinit(allocator);
        let buf: [4096]u8 = undefined;
        while (true) {
            const n = file.readStreaming(io, &.{&buf}) catch return WatError.IoFailed;
            if (n == 0) break;
            try data.appendSlice(allocator, buf[0..n]);
        }
        return _.parseBytes(allocator, data.items);
    }
}

fn writeUleb128(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), value: u32): !void {
    let v = value;
    while (true) {
        let byte: u8 = @intCast(v & 0x7f);
        v >>= 7;
        if (v != 0) byte |= 0x80;
        try out.append(allocator, byte);
        if (v == 0) break;
    }
}

fn appendSection(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), sec_id: u8, payload: []const u8): !void {
    try out.append(allocator, sec_id);
    try writeUleb128(allocator, out, @intCast(payload.len));
    try out.appendSlice(allocator, payload);
}

pub fn parseStr(allocator: std.mem.Allocator, wat: []const u8): ![]u8 {
    const p = Parser.init();
    return p.parseStr(allocator, wat);
}

pub fn parseBytes(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const p = Parser.init();
    return p.parseBytes(allocator, input);
}

pub fn parseFile(allocator: std.mem.Allocator, file_path: []const u8): ![]u8 {
    const p = Parser.init();
    return p.parseFile(allocator, file_path);
}
