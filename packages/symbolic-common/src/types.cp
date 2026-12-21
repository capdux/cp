// Core symbolic types: CpuFamily, Arch, Endianness, Language, NameMangling, Name,
// ObjectClass, ObjectKind, DebugId, CodeId.
const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

/// Byte ordering of a target CPU architecture.
pub enum Endianness {
    little,
    big,
}

/// Generalizes CPU architectures into broad families with shared ABI/instruction traits.
pub enum CpuFamily {
    unknown,
    intel32,
    intel64,
    arm32,
    arm64,
    mips32,
    mips64,
    ppc32,
    ppc64,
    wasm32,
    il,
    riscv32,
    riscv64,

    /// Returns the native pointer size in bytes for this CPU family, if known.
    pub fn pointerSize(): usize? {
        if (_ == CpuFamily.intel32 || _ == CpuFamily.arm32 || _ == CpuFamily.mips32
            || _ == CpuFamily.ppc32 || _ == CpuFamily.wasm32 || _ == CpuFamily.riscv32)
        {
            return 4;
        }
        if (_ == CpuFamily.intel64 || _ == CpuFamily.arm64 || _ == CpuFamily.mips64
            || _ == CpuFamily.ppc64 || _ == CpuFamily.riscv64)
        {
            return 8;
        }
        return null;
    }

    /// Returns the fixed instruction alignment in bytes, or `null` for variable-length ISAs.
    pub fn instructionAlignment(): u64? {
        if (_ == CpuFamily.arm32) {
            return 2;
        }
        if (_ == CpuFamily.arm64 || _ == CpuFamily.mips32 || _ == CpuFamily.mips64
            || _ == CpuFamily.ppc32 || _ == CpuFamily.ppc64)
        {
            return 4;
        }
        if (_ == CpuFamily.riscv32 || _ == CpuFamily.riscv64) {
            return 2;
        }
        return null;
    }

    /// Returns the canonical instruction-pointer register name for this CPU family.
    pub fn ipRegisterName(): ([]const u8)? {
        if (_ == CpuFamily.intel32) { return "eip"; }
        if (_ == CpuFamily.intel64) { return "rip"; }
        if (_ == CpuFamily.arm32 || _ == CpuFamily.arm64
            || _ == CpuFamily.mips32 || _ == CpuFamily.mips64
            || _ == CpuFamily.riscv32 || _ == CpuFamily.riscv64)
        {
            return "pc";
        }
        if (_ == CpuFamily.ppc32 || _ == CpuFamily.ppc64) { return "srr0"; }
        return null;
    }

    /// Returns the default endianness for this CPU family.
    pub fn defaultEndianness(): Endianness {
        if (_ == CpuFamily.ppc32 || _ == CpuFamily.ppc64) {
            return Endianness.big;
        }
        return Endianness.little;
    }
}

/// Errors for parsing unknown architectures, languages, or debug/code IDs.
pub const SymbolicCommonError = error {
    UnknownArch,
    UnknownLanguage,
    InvalidDebugId,
    InvalidCodeId,
    InvalidPath,
    IoFailure,
    OutOfMemory,
};

/// An enumeration of supported CPU architectures (matching upstream `symbolic_common::Arch`).
pub enum Arch {
    unknown,
    x86,
    x86_unknown,
    amd64,
    amd64_h,
    amd64_unknown,
    arm,
    arm_v5,
    arm_v6,
    arm_v6m,
    arm_v7,
    arm_v7f,
    arm_v7s,
    arm_v7k,
    arm_v7m,
    arm_v7em,
    arm_unknown,
    arm64,
    arm64_v8,
    arm64_e,
    arm64_unknown,
    arm64_32,
    arm64_32_v8,
    arm64_32_unknown,
    ppc,
    ppc64,
    mips,
    mips64,
    wasm32,
    riscv32,
    riscv64,

    /// Convert a numeric discriminant to `Arch`.
    pub static fn fromU32(val: u32): Arch {
        if (val == 1) { return Arch.x86; }
        if (val == 2) { return Arch.x86_unknown; }
        if (val == 3) { return Arch.amd64; }
        if (val == 4) { return Arch.amd64_h; }
        if (val == 5) { return Arch.amd64_unknown; }
        if (val == 6) { return Arch.arm; }
        if (val == 7) { return Arch.arm_v5; }
        if (val == 8) { return Arch.arm_v6; }
        if (val == 9) { return Arch.arm_v6m; }
        if (val == 10) { return Arch.arm_v7; }
        if (val == 11) { return Arch.arm_v7f; }
        if (val == 12) { return Arch.arm_v7s; }
        if (val == 13) { return Arch.arm_v7k; }
        if (val == 14) { return Arch.arm_v7m; }
        if (val == 15) { return Arch.arm_v7em; }
        if (val == 16) { return Arch.arm_unknown; }
        if (val == 17) { return Arch.arm64; }
        if (val == 18) { return Arch.arm64_v8; }
        if (val == 19) { return Arch.arm64_e; }
        if (val == 20) { return Arch.arm64_unknown; }
        if (val == 21) { return Arch.arm64_32; }
        if (val == 22) { return Arch.arm64_32_v8; }
        if (val == 23) { return Arch.arm64_32_unknown; }
        if (val == 24) { return Arch.ppc; }
        if (val == 25) { return Arch.ppc64; }
        if (val == 26) { return Arch.mips; }
        if (val == 27) { return Arch.mips64; }
        if (val == 28) { return Arch.wasm32; }
        if (val == 29) { return Arch.riscv32; }
        if (val == 30) { return Arch.riscv64; }
        return Arch.unknown;
    }

    /// Parse an architecture name (case-insensitive, supporting standard aliases).
    pub static fn fromName(s: []const u8): Arch? {
        if (eqIgnoreCase(s, "unknown")) { return Arch.unknown; }
        if (eqIgnoreCase(s, "x86") || eqIgnoreCase(s, "i386") || eqIgnoreCase(s, "i686")) { return Arch.x86; }
        if (eqIgnoreCase(s, "x86_unknown")) { return Arch.x86_unknown; }
        if (eqIgnoreCase(s, "x86_64") || eqIgnoreCase(s, "amd64")) { return Arch.amd64; }
        if (eqIgnoreCase(s, "x86_64h") || eqIgnoreCase(s, "amd64h")) { return Arch.amd64_h; }
        if (eqIgnoreCase(s, "x86_64_unknown")) { return Arch.amd64_unknown; }
        if (eqIgnoreCase(s, "arm")) { return Arch.arm; }
        if (eqIgnoreCase(s, "armv5")) { return Arch.arm_v5; }
        if (eqIgnoreCase(s, "armv6")) { return Arch.arm_v6; }
        if (eqIgnoreCase(s, "armv6m")) { return Arch.arm_v6m; }
        if (eqIgnoreCase(s, "armv7") || eqIgnoreCase(s, "armeabi-v7a")) { return Arch.arm_v7; }
        if (eqIgnoreCase(s, "armv7f")) { return Arch.arm_v7f; }
        if (eqIgnoreCase(s, "armv7s")) { return Arch.arm_v7s; }
        if (eqIgnoreCase(s, "armv7k")) { return Arch.arm_v7k; }
        if (eqIgnoreCase(s, "armv7m")) { return Arch.arm_v7m; }
        if (eqIgnoreCase(s, "armv7em")) { return Arch.arm_v7em; }
        if (eqIgnoreCase(s, "arm_unknown")) { return Arch.arm_unknown; }
        if (eqIgnoreCase(s, "arm64") || eqIgnoreCase(s, "aarch64") || eqIgnoreCase(s, "arm64-v8a")) { return Arch.arm64; }
        if (eqIgnoreCase(s, "arm64v8")) { return Arch.arm64_v8; }
        if (eqIgnoreCase(s, "arm64e")) { return Arch.arm64_e; }
        if (eqIgnoreCase(s, "arm64_unknown")) { return Arch.arm64_unknown; }
        if (eqIgnoreCase(s, "arm64_32")) { return Arch.arm64_32; }
        if (eqIgnoreCase(s, "arm64_32_v8")) { return Arch.arm64_32_v8; }
        if (eqIgnoreCase(s, "arm64_32_unknown")) { return Arch.arm64_32_unknown; }
        if (eqIgnoreCase(s, "ppc") || eqIgnoreCase(s, "powerpc")) { return Arch.ppc; }
        if (eqIgnoreCase(s, "ppc64") || eqIgnoreCase(s, "powerpc64")) { return Arch.ppc64; }
        if (eqIgnoreCase(s, "mips")) { return Arch.mips; }
        if (eqIgnoreCase(s, "mips64")) { return Arch.mips64; }
        if (eqIgnoreCase(s, "wasm32")) { return Arch.wasm32; }
        if (eqIgnoreCase(s, "riscv32")) { return Arch.riscv32; }
        if (eqIgnoreCase(s, "riscv64")) { return Arch.riscv64; }
        return null;
    }

    /// Returns the CPU family of this architecture.
    pub fn cpuFamily(): CpuFamily {
        if (_ == Arch.x86 || _ == Arch.x86_unknown) { return CpuFamily.intel32; }
        if (_ == Arch.amd64 || _ == Arch.amd64_h || _ == Arch.amd64_unknown) { return CpuFamily.intel64; }
        if (_ == Arch.arm || _ == Arch.arm_v5 || _ == Arch.arm_v6 || _ == Arch.arm_v6m
            || _ == Arch.arm_v7 || _ == Arch.arm_v7f || _ == Arch.arm_v7s || _ == Arch.arm_v7k
            || _ == Arch.arm_v7m || _ == Arch.arm_v7em || _ == Arch.arm_unknown)
        {
            return CpuFamily.arm32;
        }
        if (_ == Arch.arm64 || _ == Arch.arm64_v8 || _ == Arch.arm64_e || _ == Arch.arm64_unknown
            || _ == Arch.arm64_32 || _ == Arch.arm64_32_v8 || _ == Arch.arm64_32_unknown)
        {
            return CpuFamily.arm64;
        }
        if (_ == Arch.ppc) { return CpuFamily.ppc32; }
        if (_ == Arch.ppc64) { return CpuFamily.ppc64; }
        if (_ == Arch.mips) { return CpuFamily.mips32; }
        if (_ == Arch.mips64) { return CpuFamily.mips64; }
        if (_ == Arch.wasm32) { return CpuFamily.wasm32; }
        if (_ == Arch.riscv32) { return CpuFamily.riscv32; }
        if (_ == Arch.riscv64) { return CpuFamily.riscv64; }
        return CpuFamily.unknown;
    }

    /// Returns the canonical string name of this architecture.
    pub fn name(): []const u8 {
        if (_ == Arch.x86) { return "x86"; }
        if (_ == Arch.x86_unknown) { return "x86_unknown"; }
        if (_ == Arch.amd64) { return "x86_64"; }
        if (_ == Arch.amd64_h) { return "x86_64h"; }
        if (_ == Arch.amd64_unknown) { return "x86_64_unknown"; }
        if (_ == Arch.arm) { return "arm"; }
        if (_ == Arch.arm_v5) { return "armv5"; }
        if (_ == Arch.arm_v6) { return "armv6"; }
        if (_ == Arch.arm_v6m) { return "armv6m"; }
        if (_ == Arch.arm_v7) { return "armv7"; }
        if (_ == Arch.arm_v7f) { return "armv7f"; }
        if (_ == Arch.arm_v7s) { return "armv7s"; }
        if (_ == Arch.arm_v7k) { return "armv7k"; }
        if (_ == Arch.arm_v7m) { return "armv7m"; }
        if (_ == Arch.arm_v7em) { return "armv7em"; }
        if (_ == Arch.arm_unknown) { return "arm_unknown"; }
        if (_ == Arch.arm64) { return "arm64"; }
        if (_ == Arch.arm64_v8) { return "arm64v8"; }
        if (_ == Arch.arm64_e) { return "arm64e"; }
        if (_ == Arch.arm64_unknown) { return "arm64_unknown"; }
        if (_ == Arch.arm64_32) { return "arm64_32"; }
        if (_ == Arch.arm64_32_v8) { return "arm64_32_v8"; }
        if (_ == Arch.arm64_32_unknown) { return "arm64_32_unknown"; }
        if (_ == Arch.ppc) { return "ppc"; }
        if (_ == Arch.ppc64) { return "ppc64"; }
        if (_ == Arch.mips) { return "mips"; }
        if (_ == Arch.mips64) { return "mips64"; }
        if (_ == Arch.wasm32) { return "wasm32"; }
        if (_ == Arch.riscv32) { return "riscv32"; }
        if (_ == Arch.riscv64) { return "riscv64"; }
        return "unknown";
    }

    /// Returns `true` if the architecture is well-known (not an `*_unknown` variant).
    pub fn wellKnown(): bool {
        return _ != Arch.unknown
            && _ != Arch.x86_unknown
            && _ != Arch.amd64_unknown
            && _ != Arch.arm_unknown
            && _ != Arch.arm64_unknown
            && _ != Arch.arm64_32_unknown;
    }

    /// Returns the pointer size in bytes for this architecture.
    pub fn pointerSize(): usize? {
        if (_ == Arch.arm64_32 || _ == Arch.arm64_32_v8 || _ == Arch.arm64_32_unknown) {
            return 4;
        }
        return _.cpuFamily().pointerSize();
    }
}

/// Supported programming languages for demangling and symbolication.
pub enum Language {
    unknown,
    c,
    d,
    go,
    obj_c,
    obj_cxx,
    rust,
    swift,
    cxx,
    csharp,
    visual_basic,
    fsharp,
    java,
    kotlin,
    scala,
    python,
    ruby,
    javascript,
    typescript,
    dart,
    zig_lang,

    pub static fn fromU32(val: u32): Language {
        if (val == 1) { return Language.c; }
        if (val == 2) { return Language.d; }
        if (val == 3) { return Language.go; }
        if (val == 4) { return Language.obj_c; }
        if (val == 5) { return Language.obj_cxx; }
        if (val == 6) { return Language.rust; }
        if (val == 7) { return Language.swift; }
        if (val == 8) { return Language.cxx; }
        if (val == 9) { return Language.csharp; }
        if (val == 10) { return Language.visual_basic; }
        if (val == 11) { return Language.fsharp; }
        if (val == 12) { return Language.java; }
        if (val == 13) { return Language.kotlin; }
        if (val == 14) { return Language.scala; }
        if (val == 15) { return Language.python; }
        if (val == 16) { return Language.ruby; }
        if (val == 17) { return Language.javascript; }
        if (val == 18) { return Language.typescript; }
        if (val == 19) { return Language.dart; }
        if (val == 20) { return Language.zig_lang; }
        return Language.unknown;
    }

    pub static fn fromName(s: []const u8): Language? {
        if (eqIgnoreCase(s, "unknown")) { return Language.unknown; }
        if (eqIgnoreCase(s, "c")) { return Language.c; }
        if (eqIgnoreCase(s, "d")) { return Language.d; }
        if (eqIgnoreCase(s, "go")) { return Language.go; }
        if (eqIgnoreCase(s, "objc")) { return Language.obj_c; }
        if (eqIgnoreCase(s, "objcpp") || eqIgnoreCase(s, "objc++")) { return Language.obj_cxx; }
        if (eqIgnoreCase(s, "rust")) { return Language.rust; }
        if (eqIgnoreCase(s, "swift")) { return Language.swift; }
        if (eqIgnoreCase(s, "cpp") || eqIgnoreCase(s, "c++") || eqIgnoreCase(s, "cxx")) { return Language.cxx; }
        if (eqIgnoreCase(s, "csharp") || eqIgnoreCase(s, "c#")) { return Language.csharp; }
        if (eqIgnoreCase(s, "vb") || eqIgnoreCase(s, "visualbasic")) { return Language.visual_basic; }
        if (eqIgnoreCase(s, "fsharp") || eqIgnoreCase(s, "f#")) { return Language.fsharp; }
        if (eqIgnoreCase(s, "java")) { return Language.java; }
        if (eqIgnoreCase(s, "kotlin")) { return Language.kotlin; }
        if (eqIgnoreCase(s, "scala")) { return Language.scala; }
        if (eqIgnoreCase(s, "python")) { return Language.python; }
        if (eqIgnoreCase(s, "ruby")) { return Language.ruby; }
        if (eqIgnoreCase(s, "javascript") || eqIgnoreCase(s, "js")) { return Language.javascript; }
        if (eqIgnoreCase(s, "typescript") || eqIgnoreCase(s, "ts")) { return Language.typescript; }
        if (eqIgnoreCase(s, "dart")) { return Language.dart; }
        if (eqIgnoreCase(s, "zig")) { return Language.zig_lang; }
        return null;
    }

    pub fn name(): []const u8 {
        if (_ == Language.c) { return "c"; }
        if (_ == Language.d) { return "d"; }
        if (_ == Language.go) { return "go"; }
        if (_ == Language.obj_c) { return "objc"; }
        if (_ == Language.obj_cxx) { return "objcpp"; }
        if (_ == Language.rust) { return "rust"; }
        if (_ == Language.swift) { return "swift"; }
        if (_ == Language.cxx) { return "cpp"; }
        if (_ == Language.csharp) { return "csharp"; }
        if (_ == Language.visual_basic) { return "vb"; }
        if (_ == Language.fsharp) { return "fsharp"; }
        if (_ == Language.java) { return "java"; }
        if (_ == Language.kotlin) { return "kotlin"; }
        if (_ == Language.scala) { return "scala"; }
        if (_ == Language.python) { return "python"; }
        if (_ == Language.ruby) { return "ruby"; }
        if (_ == Language.javascript) { return "javascript"; }
        if (_ == Language.typescript) { return "typescript"; }
        if (_ == Language.dart) { return "dart"; }
        if (_ == Language.zig_lang) { return "zig"; }
        return "unknown";
    }
}

/// The mangling state of a symbol `Name`.
pub enum NameMangling {
    mangled,
    unmangled,
    unknown,
}

/// Represents a potentially mangled symbol name with its detected language and mangling state.
pub struct Name {
    raw: []const u8,
    mangling_state: NameMangling,
    lang: Language,

    pub static fn init(raw_str: []const u8, mangling_state: NameMangling, lang: Language): Name {
        return Name {
            raw: raw_str,
            mangling_state: mangling_state,
            lang: lang,
        };
    }

    pub static fn fromStr(raw_str: []const u8): Name {
        return Name {
            raw: raw_str,
            mangling_state: NameMangling.unknown,
            lang: Language.unknown,
        };
    }

    pub fn asStr(): []const u8 {
        return _.raw;
    }

    pub fn language(): Language {
        return _.lang;
    }

    pub fn setLanguage(*_, lang: Language) {
        _.lang = lang;
    }

    pub fn mangling(): NameMangling {
        return _.mangling_state;
    }

    pub fn setMangling(*_, m: NameMangling) {
        _.mangling_state = m;
    }

    pub fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    pub fn eql(other: Name): bool {
        return std.mem.eql(u8, _.raw, other.raw)
            && _.lang == other.lang
            && _.mangling_state == other.mangling_state;
    }
}

/// Classification of an object file's role (executable, library, debug companion, etc.).
pub enum ObjectClass {
    none,
    executable,
    library,
    debug,
    other,

    pub fn name(): []const u8 {
        if (_ == ObjectClass.none) { return "none"; }
        if (_ == ObjectClass.executable) { return "executable"; }
        if (_ == ObjectClass.library) { return "library"; }
        if (_ == ObjectClass.debug) { return "debug"; }
        return "other";
    }
}

/// Format of an object file container.
pub enum ObjectKind {
    elf,
    macho,
    pe,
    pdb,
    breakpad,
    sourcebundle,
    wasm,
    portablepdb,
    ppdb,
    unknown,

    pub fn name(): []const u8 {
        if (_ == ObjectKind.elf) { return "elf"; }
        if (_ == ObjectKind.macho) { return "macho"; }
        if (_ == ObjectKind.pe) { return "pe"; }
        if (_ == ObjectKind.pdb) { return "pdb"; }
        if (_ == ObjectKind.breakpad) { return "breakpad"; }
        if (_ == ObjectKind.sourcebundle) { return "sourcebundle"; }
        if (_ == ObjectKind.wasm) { return "wasm"; }
        if (_ == ObjectKind.portablepdb || _ == ObjectKind.ppdb) { return "portablepdb"; }
        return "unknown";
    }
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return null;
}

const HEX_LOWER: []const u8 = "0123456789abcdef";
const HEX_UPPER: []const u8 = "0123456789ABCDEF";

/// Unique identifier for debug information files (16-byte UUID + 32-bit appendix/age),
/// matching `debugid::DebugId` re-exported by `symbolic-common`.
pub struct DebugId {
    uuid: [16]u8,
    appendix: u32,

    pub static fn nil(): DebugId {
        return DebugId {
            uuid: std.mem.zeroes([16]u8),
            appendix: 0,
        };
    }

    pub static fn fromUuidAndAppendix(uuid: [16]u8, appendix: u32): DebugId {
        return DebugId { uuid: uuid, appendix: appendix };
    }

    /// Parse a Breakpad debug ID (32 uppercase/lowercase hex UUID chars + 1..8 hex age chars).
    pub static fn parseBreakpad(s: []const u8): !DebugId {
        if (s.len < 33 || s.len > 40) {
            return SymbolicCommonError.InvalidDebugId;
        }
        let uuid: [16]u8 = undefined;
        let i: usize = 0;
        while (i < 16) {
            const hi = hexVal(s[i * 2]) orelse return SymbolicCommonError.InvalidDebugId;
            const lo = hexVal(s[i * 2 + 1]) orelse return SymbolicCommonError.InvalidDebugId;
            uuid[i] = (hi << 4) | lo;
            i += 1;
        }
        let age: u32 = 0;
        let j: usize = 32;
        while (j < s.len) {
            const d = hexVal(s[j]) orelse return SymbolicCommonError.InvalidDebugId;
            age = (age << 4) | @as(u32, d);
            j += 1;
        }
        return DebugId { uuid: uuid, appendix: age };
    }

    /// Parse a dashed UUID string (`xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx` with optional `-age`).
    pub static fn parse(s: []const u8): !DebugId {
        if (s.len < 36) {
            return SymbolicCommonError.InvalidDebugId;
        }
        let uuid: [16]u8 = undefined;
        let byte_idx: usize = 0;
        let pos: usize = 0;
        while (pos < 36 && byte_idx < 16) {
            if (s[pos] == '-') {
                pos += 1;
                continue;
            }
            if (pos + 1 >= s.len) {
                return SymbolicCommonError.InvalidDebugId;
            }
            const hi = hexVal(s[pos]) orelse return SymbolicCommonError.InvalidDebugId;
            const lo = hexVal(s[pos + 1]) orelse return SymbolicCommonError.InvalidDebugId;
            uuid[byte_idx] = (hi << 4) | lo;
            byte_idx += 1;
            pos += 2;
        }
        if (byte_idx != 16) {
            return SymbolicCommonError.InvalidDebugId;
        }
        let age: u32 = 0;
        if (pos < s.len) {
            if (s[pos] != '-') {
                return SymbolicCommonError.InvalidDebugId;
            }
            pos += 1;
            while (pos < s.len) {
                const d = hexVal(s[pos]) orelse return SymbolicCommonError.InvalidDebugId;
                age = (age << 4) | @as(u32, d);
                pos += 1;
            }
        }
        return DebugId { uuid: uuid, appendix: age };
    }

    pub fn isNil(): bool {
        for (b of _.uuid) {
            if (b != 0) {
                return false;
            }
        }
        return _.appendix == 0;
    }

    pub fn eql(other: DebugId): bool {
        for (i of 0..16) {
            if (_.uuid[i] != other.uuid[i]) {
                return false;
            }
        }
        return _.appendix == other.appendix;
    }

    /// Format as Breakpad ID (`32 UPPERCASE HEX` + lowercase/uppercase hex age).
    pub fn formatBreakpad(alloc: std.mem.Allocator): ![]u8 {
        let hex: [32]u8 = undefined;
        for (i of 0..16) {
            const b = _.uuid[i];
            hex[i * 2] = HEX_UPPER[b >> 4];
            hex[i * 2 + 1] = HEX_UPPER[b & 0x0F];
        }
        return try std.fmt.allocPrint(alloc, "{s}{x}", .{ hex[0..32], _.appendix });
    }

    /// Format as canonical lowercase dashed UUID (with `-<age>` if `appendix != 0`).
    pub fn formatUuid(alloc: std.mem.Allocator): ![]u8 {
        let buf: [36]u8 = undefined;
        const dash_at: [4]usize = [8, 13, 18, 23];
        let out_i: usize = 0;
        for (i of 0..16) {
            for (dp of dash_at) {
                if (out_i == dp) {
                    buf[out_i] = '-';
                    out_i += 1;
                }
            }
            const b = _.uuid[i];
            buf[out_i] = HEX_LOWER[b >> 4];
            buf[out_i + 1] = HEX_LOWER[b & 0x0F];
            out_i += 2;
        }
        if (_.appendix == 0) {
            return try unsafe { alloc.dupe(u8, buf[0..36]) };
        }
        return try std.fmt.allocPrint(alloc, "{s}-{x}", .{ buf[0..36], _.appendix });
    }
}

/// Unique identifier for code/executable binaries (up to 32 raw bytes, e.g. ELF Build ID).
pub struct CodeId {
    bytes: [32]u8,
    len: usize,

    pub static fn empty(): CodeId {
        return CodeId { bytes: std.mem.zeroes([32]u8), len: 0 };
    }

    pub static fn fromBytes(slice: []const u8): !CodeId {
        if (slice.len > 32) {
            return SymbolicCommonError.InvalidCodeId;
        }
        let buf: [32]u8 = std.mem.zeroes([32]u8);
        @memcpy(buf[0..slice.len], slice);
        return CodeId { bytes: buf, len: slice.len };
    }

    pub static fn parse(hex_str: []const u8): !CodeId {
        if (hex_str.len % 2 != 0 || hex_str.len > 64) {
            return SymbolicCommonError.InvalidCodeId;
        }
        let buf: [32]u8 = std.mem.zeroes([32]u8);
        const n = hex_str.len / 2;
        for (i of 0..n) {
            const hi = hexVal(hex_str[i * 2]) orelse return SymbolicCommonError.InvalidCodeId;
            const lo = hexVal(hex_str[i * 2 + 1]) orelse return SymbolicCommonError.InvalidCodeId;
            buf[i] = (hi << 4) | lo;
        }
        return CodeId { bytes: buf, len: n };
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn asSlice(*_): []const u8 {
        return _.bytes[0.._.len];
    }

    pub fn toHex(alloc: std.mem.Allocator): ![]u8 {
        let out = try unsafe { alloc.alloc(u8, _.len * 2) };
        for (i of 0.._.len) {
            const b = _.bytes[i];
            out[i * 2] = HEX_LOWER[b >> 4];
            out[i * 2 + 1] = HEX_LOWER[b & 0x0F];
        }
        return out;
    }

    pub fn eql(other: CodeId): bool {
        if (_.len != other.len) {
            return false;
        }
        for (i of 0.._.len) {
            if (_.bytes[i] != other.bytes[i]) {
                return false;
            }
        }
        return true;
    }
}
