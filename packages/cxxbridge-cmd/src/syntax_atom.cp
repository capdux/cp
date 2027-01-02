// Core CXX bridge syntax primitives: Atom, Namespace, ForeignName, Pair, Doc, Derive,
// Lang, Safety, Lifetimes, Receiver, Span, and Diagnostic error primitives.
// 1:1 port of dtolnay/cxx syntax/{atom,namespace,name,doc,derive,report,set}.rs

const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub const CXX_BRIDGE_VERSION: []const u8 = "1.0.206";

pub enum Atom {
    Bool,
    Char,
    U8,
    U16,
    U32,
    U64,
    Usize,
    I8,
    I16,
    I32,
    I64,
    Isize,
    F32,
    F64,
    CxxString,
    RustString,

    pub static fn fromStr(s: []const u8): Atom? {
        if (std.mem.eql(u8, s, "bool")) return Atom.Bool;
        if (std.mem.eql(u8, s, "c_char")) return Atom.Char;
        if (std.mem.eql(u8, s, "u8")) return Atom.U8;
        if (std.mem.eql(u8, s, "u16")) return Atom.U16;
        if (std.mem.eql(u8, s, "u32")) return Atom.U32;
        if (std.mem.eql(u8, s, "u64")) return Atom.U64;
        if (std.mem.eql(u8, s, "usize")) return Atom.Usize;
        if (std.mem.eql(u8, s, "i8")) return Atom.I8;
        if (std.mem.eql(u8, s, "i16")) return Atom.I16;
        if (std.mem.eql(u8, s, "i32")) return Atom.I32;
        if (std.mem.eql(u8, s, "i64")) return Atom.I64;
        if (std.mem.eql(u8, s, "isize")) return Atom.Isize;
        if (std.mem.eql(u8, s, "f32")) return Atom.F32;
        if (std.mem.eql(u8, s, "f64")) return Atom.F64;
        if (std.mem.eql(u8, s, "CxxString")) return Atom.CxxString;
        if (std.mem.eql(u8, s, "String")) return Atom.RustString;
        return null;
    }

    pub fn rustName(): []const u8 {
        switch (_) {
            Atom.Bool => return "bool",
            Atom.Char => return "c_char",
            Atom.U8 => return "u8",
            Atom.U16 => return "u16",
            Atom.U32 => return "u32",
            Atom.U64 => return "u64",
            Atom.Usize => return "usize",
            Atom.I8 => return "i8",
            Atom.I16 => return "i16",
            Atom.I32 => return "i32",
            Atom.I64 => return "i64",
            Atom.Isize => return "isize",
            Atom.F32 => return "f32",
            Atom.F64 => return "f64",
            Atom.CxxString => return "CxxString",
            Atom.RustString => return "String",
        }
    }

    pub fn cppType(): []const u8 {
        switch (_) {
            Atom.Bool => return "bool",
            Atom.Char => return "char",
            Atom.U8 => return "::std::uint8_t",
            Atom.U16 => return "::std::uint16_t",
            Atom.U32 => return "::std::uint32_t",
            Atom.U64 => return "::std::uint64_t",
            Atom.Usize => return "::std::size_t",
            Atom.I8 => return "::std::int8_t",
            Atom.I16 => return "::std::int16_t",
            Atom.I32 => return "::std::int32_t",
            Atom.I64 => return "::std::int64_t",
            Atom.Isize => return "::rust::isize",
            Atom.F32 => return "float",
            Atom.F64 => return "double",
            Atom.CxxString => return "::std::string",
            Atom.RustString => return "::rust::String",
        }
    }

    pub fn isInteger(): bool {
        switch (_) {
            Atom.U8, Atom.U16, Atom.U32, Atom.U64, Atom.Usize, Atom.I8, Atom.I16, Atom.I32, Atom.I64, Atom.Isize => return true,
            else => return false,
        }
    }

    pub fn isFloat(): bool {
        return _ == Atom.F32 || _ == Atom.F64;
    }

    pub fn isNumeric(): bool {
        return _.isInteger() || _.isFloat();
    }

    pub fn isPrimitive(): bool {
        return _ != Atom.CxxString && _ != Atom.RustString;
    }

    pub fn isSigned(): bool {
        switch (_) {
            Atom.I8, Atom.I16, Atom.I32, Atom.I64, Atom.Isize => return true,
            else => return false,
        }
    }

    pub fn bitWidth(): u16 {
        switch (_) {
            Atom.Bool, Atom.Char, Atom.U8, Atom.I8 => return 8,
            Atom.U16, Atom.I16 => return 16,
            Atom.U32, Atom.I32, Atom.F32 => return 32,
            Atom.U64, Atom.I64, Atom.F64, Atom.Usize, Atom.Isize => return 64,
            Atom.CxxString, Atom.RustString => return 192,
        }
    }

    pub fn minSignedValue(): i128 {
        switch (_) {
            Atom.I8 => return -128,
            Atom.I16 => return -32768,
            Atom.I32 => return -2147483648,
            Atom.I64, Atom.Isize => return -9223372036854775808,
            else => return 0,
        }
    }

    pub fn maxSignedValue(): i128 {
        switch (_) {
            Atom.U8 => return 255,
            Atom.U16 => return 65535,
            Atom.U32 => return 4294967295,
            Atom.U64, Atom.Usize => return 18446744073709551615,
            Atom.I8 => return 127,
            Atom.I16 => return 32767,
            Atom.I32 => return 2147483647,
            Atom.I64, Atom.Isize => return 9223372036854775807,
            else => return 0,
        }
    }

    pub fn needsCstdint(): bool {
        switch (_) {
            Atom.U8, Atom.U16, Atom.U32, Atom.U64, Atom.I8, Atom.I16, Atom.I32, Atom.I64 => return true,
            else => return false,
        }
    }

    pub fn needsCstddef(): bool {
        return _ == Atom.Usize || _ == Atom.Isize;
    }

    pub fn needsStringHeader(): bool {
        return _ == Atom.CxxString;
    }
}

pub enum Lang {
    Cxx,
    CxxUnchecked,
    Rust,

    pub fn isCxx(): bool {
        return _ == Lang.Cxx || _ == Lang.CxxUnchecked;
    }

    pub fn isRust(): bool {
        return _ == Lang.Rust;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            Lang.Cxx => return "C++",
            Lang.CxxUnchecked => return "C++-unchecked",
            Lang.Rust => return "Rust",
        }
    }
}

pub enum Safety {
    Safe,
    Unsafe,
}

pub enum DeriveTrait {
    BitAnd,
    BitOr,
    BitXor,
    Clone,
    Copy,
    Debug,
    Default,
    Eq,
    ExternType,
    Hash,
    Ord,
    PartialEq,
    PartialOrd,
    Serialize,
    Deserialize,

    pub static fn fromStr(s: []const u8): DeriveTrait? {
        if (std.mem.eql(u8, s, "BitAnd")) return DeriveTrait.BitAnd;
        if (std.mem.eql(u8, s, "BitOr")) return DeriveTrait.BitOr;
        if (std.mem.eql(u8, s, "BitXor")) return DeriveTrait.BitXor;
        if (std.mem.eql(u8, s, "Clone")) return DeriveTrait.Clone;
        if (std.mem.eql(u8, s, "Copy")) return DeriveTrait.Copy;
        if (std.mem.eql(u8, s, "Debug")) return DeriveTrait.Debug;
        if (std.mem.eql(u8, s, "Default")) return DeriveTrait.Default;
        if (std.mem.eql(u8, s, "Eq")) return DeriveTrait.Eq;
        if (std.mem.eql(u8, s, "ExternType")) return DeriveTrait.ExternType;
        if (std.mem.eql(u8, s, "Hash")) return DeriveTrait.Hash;
        if (std.mem.eql(u8, s, "Ord")) return DeriveTrait.Ord;
        if (std.mem.eql(u8, s, "PartialEq")) return DeriveTrait.PartialEq;
        if (std.mem.eql(u8, s, "PartialOrd")) return DeriveTrait.PartialOrd;
        if (std.mem.eql(u8, s, "Serialize")) return DeriveTrait.Serialize;
        if (std.mem.eql(u8, s, "Deserialize")) return DeriveTrait.Deserialize;
        return null;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            DeriveTrait.BitAnd => return "BitAnd",
            DeriveTrait.BitOr => return "BitOr",
            DeriveTrait.BitXor => return "BitXor",
            DeriveTrait.Clone => return "Clone",
            DeriveTrait.Copy => return "Copy",
            DeriveTrait.Debug => return "Debug",
            DeriveTrait.Default => return "Default",
            DeriveTrait.Eq => return "Eq",
            DeriveTrait.ExternType => return "ExternType",
            DeriveTrait.Hash => return "Hash",
            DeriveTrait.Ord => return "Ord",
            DeriveTrait.PartialEq => return "PartialEq",
            DeriveTrait.PartialOrd => return "PartialOrd",
            DeriveTrait.Serialize => return "Serialize",
            DeriveTrait.Deserialize => return "Deserialize",
        }
    }

    pub fn generatesCppOperator(): bool {
        switch (_) {
            DeriveTrait.PartialEq, DeriveTrait.PartialOrd, DeriveTrait.Hash => return true,
            else => return false,
        }
    }
}

pub enum IncludeKind {
    Quoted,
    Bracketed,
}

pub struct Span {
    pub line: usize;
    pub col: usize;

    pub static fn zero(): Span {
        return Span{ .line = 0, .col = 0 };
    }

    pub static fn at(line: usize, col: usize): Span {
        return Span{ .line = line, .col = col };
    }
}

pub struct Namespace {
    pub segments: ManagedVec<[]u8>;

    pub static fn root(): Namespace {
        return Namespace{
            .segments = ManagedVec<[]u8>.init(std.heap.page_allocator),
        };
    }

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): !Namespace {
        let ns = Namespace{
            .segments = ManagedVec<[]u8>.init(alloc),
        };
        errdefer ns.deinit(alloc);

        const trimmed = std.mem.trim(u8, raw, " \t\r\n");
        if (trimmed.len == 0) {
            return ns;
        }

        let start: usize = 0;
        if (std.mem.startsWith(u8, trimmed, "::")) {
            start = 2;
        }
        let i = start;
        while (i <= trimmed.len) {
            if (i == trimmed.len || (i + 1 < trimmed.len && trimmed[i] == ':' && trimmed[i + 1] == ':')) {
                const seg = std.mem.trim(u8, trimmed[start..i], " \t");
                if (seg.len > 0) {
                    if (!isValidCppIdent(seg)) {
                        return error.InvalidNamespaceSegment;
                    }
                    try ns.segments.push(try unsafe { alloc.dupe(u8, seg) });
                }
                i += 2;
                start = i;
            } else {
                i += 1;
            }
        }
        return ns;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.segments.items) {
            unsafe { alloc.free(s); }
        }
        _.segments.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !Namespace {
        let out = Namespace{
            .segments = ManagedVec<[]u8>.init(alloc),
        };
        errdefer out.deinit(alloc);
        for (s of _.segments.items) {
            try out.segments.push(try unsafe { alloc.dupe(u8, s) });
        }
        return out;
    }

    pub fn isEmpty(): bool {
        return _.segments.items.len == 0;
    }

    pub fn len(): usize {
        return _.segments.items.len;
    }

    pub fn eql(other: Namespace): bool {
        if (_.segments.items.len != other.segments.items.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.segments.items.len) {
            if (!std.mem.eql(u8, _.segments.items[i], other.segments.items[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    pub fn formatCppPrefixAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        for (seg of _.segments.items) {
            try buf.appendSlice("::");
            try buf.appendSlice(seg);
        }
        return try buf.toOwnedSlice();
    }

    pub fn formatJoinedAlloc(alloc: std.mem.Allocator, sep: []const u8): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < _.segments.items.len) {
            if (i > 0) {
                try buf.appendSlice(sep);
            }
            try buf.appendSlice(_.segments.items[i]);
            i += 1;
        }
        return try buf.toOwnedSlice();
    }
}

pub struct ForeignName {
    pub text: []u8;

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): !ForeignName {
        if (raw.len == 0) {
            return error.EmptyForeignName;
        }
        return ForeignName{
            .text = try unsafe { alloc.dupe(u8, raw) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) {
            unsafe { alloc.free(_.text); }
            _.text = "";
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !ForeignName {
        return ForeignName{
            .text = try unsafe { alloc.dupe(u8, _.text) },
        };
    }
}

pub struct Pair {
    pub namespace: Namespace;
    pub cxx: ForeignName;
    pub rust: []u8;

    pub static fn create(alloc: std.mem.Allocator, ns: Namespace, cxx_name: []const u8, rust_name: []const u8): !Pair {
        return Pair{
            .namespace = try ns.clone(alloc),
            .cxx = try ForeignName.parse(alloc, cxx_name),
            .rust = try unsafe { alloc.dupe(u8, rust_name) },
        };
    }

    pub static fn simple(alloc: std.mem.Allocator, ns: Namespace, name: []const u8): !Pair {
        return try Pair.create(alloc, ns, name, name);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.namespace.deinit(alloc);
        _.cxx.deinit(alloc);
        if (_.rust.len > 0) {
            unsafe { alloc.free(_.rust); }
            _.rust = "";
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Pair {
        return Pair{
            .namespace = try _.namespace.clone(alloc),
            .cxx = try _.cxx.clone(alloc),
            .rust = try unsafe { alloc.dupe(u8, _.rust) },
        };
    }

    pub fn toFullyQualifiedCppAlloc(alloc: std.mem.Allocator): ![]u8 {
        const prefix = try _.namespace.formatCppPrefixAlloc(alloc);
        defer { unsafe { alloc.free(prefix); } }
        return try std.fmt.allocPrint(alloc, "{s}::{s}", .{ prefix, _.cxx.text });
    }
}

pub struct Doc {
    pub fragments: ManagedVec<[]u8>;
    pub hidden: bool;

    pub static fn empty(): Doc {
        return Doc{
            .fragments = ManagedVec<[]u8>.init(std.heap.page_allocator),
            .hidden = false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (f of _.fragments.items) {
            unsafe { alloc.free(f); }
        }
        _.fragments.deinit();
    }

    pub fn push(*_, alloc: std.mem.Allocator, line: []const u8): !void {
        if (_.fragments.capacity() == 0) _.fragments.alloc = alloc;
        try _.fragments.push(try unsafe { alloc.dupe(u8, line) });
    }

    pub fn isEmpty(): bool {
        return _.fragments.items.len == 0;
    }

    pub fn clone(alloc: std.mem.Allocator): !Doc {
        let out = Doc{
            .fragments = ManagedVec<[]u8>.init(alloc),
            .hidden = _.hidden,
        };
        errdefer out.deinit(alloc);
        for (f of _.fragments.items) {
            try out.fragments.push(try unsafe { alloc.dupe(u8, f) });
        }
        return out;
    }
}

pub struct Diagnostic {
    pub span: Span;
    pub message: []u8;

    pub static fn create(alloc: std.mem.Allocator, span: Span, msg: []const u8): !Diagnostic {
        return Diagnostic{
            .span = span,
            .message = try unsafe { alloc.dupe(u8, msg) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) {
            unsafe { alloc.free(_.message); }
            _.message = "";
        }
    }
}

pub struct Diagnostics {
    pub errors: ManagedVec<Diagnostic>;

    pub static fn init(): Diagnostics {
        return Diagnostics{
            .errors = ManagedVec<Diagnostic>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.errors.items) {
            e.deinit(alloc);
        }
        _.errors.deinit();
    }

    pub fn push(*_, alloc: std.mem.Allocator, span: Span, msg: []const u8): !void {
        if (_.errors.capacity() == 0) _.errors.alloc = alloc;
        try _.errors.push(try Diagnostic.create(alloc, span, msg));
    }

    pub fn hasErrors(): bool {
        return _.errors.items.len > 0;
    }

    pub fn len(): usize {
        return _.errors.items.len;
    }

    pub fn formatAllAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        for (e of _.errors.items) {
            const line = try std.fmt.allocPrint(alloc, "error[cxx] at {d}:{d}: {s}\n", .{ e.span.line, e.span.col, e.message });
            defer { unsafe { alloc.free(line); } }
            try buf.appendSlice(line);
        }
        return try buf.toOwnedSlice();
    }
}

pub fn isValidCppIdent(s: []const u8): bool {
    if (s.len == 0) {
        return false;
    }
    const c0 = s[0];
    if (!((c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || c0 == '_')) {
        return false;
    }
    for (c of s) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) {
            return false;
        }
    }
    return true;
}

pub fn isCppKeyword(ident: []const u8): bool {
    const keywords: [28][]const u8 = [
        "alignas", "alignof", "and", "asm", "auto", "bool", "break", "case",
        "catch", "char", "class", "const", "constexpr", "continue", "default",
        "delete", "do", "double", "else", "enum", "explicit", "extern",
        "false", "float", "for", "friend", "goto", "if",
    ];
    for (kw of keywords) {
        if (std.mem.eql(u8, ident, kw)) {
            return true;
        }
    }
    const keywords2: [24][]const u8 = [
        "inline", "int", "long", "mutable", "namespace", "new", "noexcept",
        "nullptr", "operator", "private", "protected", "public", "register",
        "return", "short", "signed", "sizeof", "static", "struct", "switch",
        "template", "this", "throw", "virtual",
    ];
    for (kw of keywords2) {
        if (std.mem.eql(u8, ident, kw)) {
            return true;
        }
    }
    return false;
}
