// Source: crates.io/symbolic-demangle@13.9.0 (https://github.com/getsentry/symbolic, MIT) | Upstream LOC: 504 -> CP LOC: 513 (101.8%)
// Demangling support for C++ (Itanium & MSVC), Rust (legacy & v0), Swift, and ObjC symbols.

const std = @import("std");
import { startsWith, endsWith, isHexDigit, isDigit } from "cap:ascii";
import { Language, Name, NameMangling } from "../../symbolic-common/src/index.cp";

export { Language, Name, NameMangling };

pub const MSVC_MAX_RECURSION_DEPTH: usize = 128;
pub const CPP_PARSE_RECURSION_LIMIT: usize = 160;
pub const CPP_DEMANGLE_RECURSION_LIMIT: usize = 192;
pub const MAX_DEMANGLED_LEN: usize = 4096;
pub const SYMBOLIC_SWIFT_FEATURE_RETURN_TYPE: i32 = 0x1;
pub const SYMBOLIC_SWIFT_FEATURE_PARAMETERS: i32 = 0x2;

/// Options controlling how symbols are demangled.
pub struct DemangleOptions {
    return_type: bool,
    parameters: bool,

    pub static fn complete(): DemangleOptions {
        return DemangleOptions { return_type: true, parameters: true };
    }

    pub static fn nameOnly(): DemangleOptions {
        return DemangleOptions { return_type: false, parameters: false };
    }

    pub fn withReturnType(enabled: bool): DemangleOptions {
        return DemangleOptions { return_type: enabled, parameters: _.parameters };
    }

    pub fn withParameters(enabled: bool): DemangleOptions {
        return DemangleOptions { return_type: _.return_type, parameters: enabled };
    }
}

/// Bounded growable byte buffer that rejects writes exceeding `bound`.
pub struct BoundedString {
    buf: std.ArrayListUnmanaged(u8),
    bound: usize,

    pub static fn init(bound: usize): BoundedString {
        return BoundedString { buf: std.ArrayListUnmanaged(u8).empty, bound: bound };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.buf.deinit(alloc); }
    pub fn len(): usize { return _.buf.items.len; }
    pub fn asSlice(): []const u8 { return _.buf.items; }

    pub fn writeStr(*_, alloc: std.mem.Allocator, s: []const u8): bool {
        if (_.buf.items.len + s.len > _.bound) { return false; }
        _.buf.appendSlice(alloc, s) catch return false;
        return true;
    }

    pub fn writeByte(*_, alloc: std.mem.Allocator, b: u8): bool {
        if (_.buf.items.len + 1 > _.bound) { return false; }
        _.buf.append(alloc, b) catch return false;
        return true;
    }

    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): ([]u8)? {
        return _.buf.toOwnedSlice(alloc) catch return null;
    }
}

/// Owned or borrowed result of `tryDemangle` / `demangle` (equivalent to `Cow<'_, str>`).
pub struct DemangleResult {
    data: []const u8,
    owned: bool,

    pub static fn borrowed(s: []const u8): DemangleResult {
        return DemangleResult { data: s, owned: false };
    }

    pub static fn fromOwned(s: []u8): DemangleResult {
        return DemangleResult { data: s, owned: true };
    }

    pub fn asStr(): []const u8 { return _.data; }
    pub fn isOwned(): bool { return _.owned; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            unsafe { alloc.free(_.data); }
            _.owned = false;
        }
    }
}

/// Returns true if `ident` looks like an Objective-C method symbol (`-[...]` or `+[...]`).
pub fn isMaybeObjc(ident: []const u8): bool {
    return (startsWith(ident, "-[") || startsWith(ident, "+[")) && endsWith(ident, "]");
}

/// Returns true if `ident` has an Itanium C++ `_Z`..`____Z` prefix.
pub fn isMaybeCpp(ident: []const u8): bool {
    return startsWith(ident, "_Z") || startsWith(ident, "__Z")
        || startsWith(ident, "___Z") || startsWith(ident, "____Z");
}

/// Returns true if `ident` has an MSVC mangled symbol prefix (`?` or `@?`).
pub fn isMaybeMsvc(ident: []const u8): bool {
    return startsWith(ident, "?") || startsWith(ident, "@?");
}

/// Returns true if `ident` is an MSVC MD5-hashed mangled name (`??@<32 hex>@`).
pub fn isMaybeMd5(ident: []const u8): bool {
    if (ident.len != 36 || !startsWith(ident, "??@") || !endsWith(ident, "@")) {
        return false;
    }
    let i: usize = 3;
    while (i < 35) {
        if (!isHexDigit(ident[i])) { return false; }
        i += 1;
    }
    return true;
}

/// Returns true if `ident` has a Swift mangling prefix (`$s`, `_$s`, `$S`, `_$S`, `_T0`).
pub fn isMaybeSwift(ident: []const u8): bool {
    return startsWith(ident, "$s") || startsWith(ident, "_$s")
        || startsWith(ident, "$S") || startsWith(ident, "_$S")
        || startsWith(ident, "_T0") || startsWith(ident, "__T0");
}

/// Removes a trailing `$` followed by 32 ASCII hex digits if present; otherwise returns `ident`.
pub fn stripHashSuffix(ident: []const u8): []const u8 {
    if (ident.len < 33) { return ident; }
    const dollar_pos = ident.len - 33;
    if (ident[dollar_pos] != '$') { return ident; }
    let i: usize = dollar_pos + 1;
    while (i < ident.len) {
        if (!isHexDigit(ident[i])) { return ident; }
        i += 1;
    }
    return ident[0..dollar_pos];
}

fn isRustHashSegment(seg: []const u8): bool {
    if (seg.len != 17 || seg[0] != 'h') { return false; }
    let i: usize = 1;
    while (i < 17) {
        if (!isHexDigit(seg[i])) { return false; }
        i += 1;
    }
    return true;
}

/// Returns true if `ident` is a valid Rust legacy (`_ZN...17h<16hex>E`) or Rust v0 (`_R...`) symbol.
pub fn isMaybeRust(ident: []const u8): bool {
    if (startsWith(ident, "_R") || startsWith(ident, "__R")) {
        const start: usize = if (startsWith(ident, "__R")) 3 else 2;
        if (ident.len > start) { return true; }
    }
    let s = ident;
    if (startsWith(s, "__ZN")) { s = s[4..]; }
    else if (startsWith(s, "_ZN")) { s = s[3..]; }
    else if (startsWith(s, "ZN")) { s = s[2..]; }
    else { return false; }
    if (s.len < 2 || s[s.len - 1] != 'E') { return false; }
    let pos: usize = 0;
    const end_pos = s.len - 1;
    let last_seg: []const u8 = "";
    let count: usize = 0;
    while (pos < end_pos) {
        let len: usize = 0;
        let digits: usize = 0;
        while (pos < end_pos && isDigit(s[pos])) {
            len = len * 10 + usize(s[pos] - '0');
            pos += 1;
            digits += 1;
        }
        if (digits == 0 || pos + len > end_pos) { return false; }
        last_seg = s[pos .. pos + len];
        pos += len;
        count += 1;
    }
    return count >= 2 && isRustHashSegment(last_seg);
}

fn appendRustUnescaped(out: *BoundedString, alloc: std.mem.Allocator, seg: []const u8): bool {
    let i: usize = 0;
    while (i < seg.len) {
        if (seg[i] == '$' && i + 1 < seg.len) {
            const rem = seg[i..];
            if (startsWith(rem, "$SP$")) { if (!out.writeByte(alloc, '@')) { return false; } i += 4; continue; }
            if (startsWith(rem, "$BP$")) { if (!out.writeByte(alloc, '*')) { return false; } i += 4; continue; }
            if (startsWith(rem, "$RF$")) { if (!out.writeByte(alloc, '&')) { return false; } i += 4; continue; }
            if (startsWith(rem, "$LT$")) { if (!out.writeByte(alloc, '<')) { return false; } i += 4; continue; }
            if (startsWith(rem, "$GT$")) { if (!out.writeByte(alloc, '>')) { return false; } i += 4; continue; }
            if (startsWith(rem, "$LP$")) { if (!out.writeByte(alloc, '(')) { return false; } i += 4; continue; }
            if (startsWith(rem, "$RP$")) { if (!out.writeByte(alloc, ')')) { return false; } i += 4; continue; }
            if (startsWith(rem, "$C$")) { if (!out.writeByte(alloc, ',')) { return false; } i += 3; continue; }
            if (startsWith(rem, "$u20$")) { if (!out.writeByte(alloc, ' ')) { return false; } i += 5; continue; }
            if (startsWith(rem, "$u27$")) { if (!out.writeByte(alloc, '\'')) { return false; } i += 5; continue; }
            if (startsWith(rem, "$u5b$")) { if (!out.writeByte(alloc, '[')) { return false; } i += 5; continue; }
            if (startsWith(rem, "$u5d$")) { if (!out.writeByte(alloc, ']')) { return false; } i += 5; continue; }
            if (startsWith(rem, "$u7b$")) { if (!out.writeByte(alloc, '{')) { return false; } i += 5; continue; }
            if (startsWith(rem, "$u7d$")) { if (!out.writeByte(alloc, '}')) { return false; } i += 5; continue; }
            if (startsWith(rem, "$u3b$")) { if (!out.writeByte(alloc, ';')) { return false; } i += 5; continue; }
        }
        if (seg[i] == '.' && i + 1 < seg.len && seg[i + 1] == '.') {
            if (!out.writeStr(alloc, "::")) { return false; }
            i += 2;
            continue;
        }
        if (!out.writeByte(alloc, seg[i])) { return false; }
        i += 1;
    }
    return true;
}

/// Attempts to demangle a Rust legacy or v0 mangled symbol (strips trailing hash like `{:#}`).
pub fn tryDemangleRust(alloc: std.mem.Allocator, ident: []const u8, _opts: DemangleOptions): ([]u8)? {
    if (!isMaybeRust(ident)) { return null; }
    let out = BoundedString.init(MAX_DEMANGLED_LEN);
    defer out.deinit(alloc);

    if (startsWith(ident, "_R") || startsWith(ident, "__R")) {
        let pos: usize = if (startsWith(ident, "__R")) 3 else 2;
        if (pos < ident.len && ident[pos] == 'N') { pos += 1; }
        let first = true;
        while (pos < ident.len) {
            const tag = ident[pos];
            if (tag == 'C' || tag == 'v' || tag == 't' || tag == 's' || tag == 'N') {
                pos += 1;
                continue;
            }
            if (isDigit(tag)) {
                let len: usize = 0;
                while (pos < ident.len && isDigit(ident[pos])) {
                    len = len * 10 + usize(ident[pos] - '0');
                    pos += 1;
                }
                if (pos < ident.len && ident[pos] == '_') { pos += 1; }
                if (pos + len > ident.len) { return null; }
                if (!first) { if (!out.writeStr(alloc, "::")) { return null; } }
                if (!out.writeStr(alloc, ident[pos .. pos + len])) { return null; }
                first = false;
                pos += len;
                continue;
            }
            pos += 1;
        }
        if (out.len() == 0) { return null; }
        return out.toOwnedSlice(alloc);
    }

    let s = ident;
    if (startsWith(s, "__ZN")) { s = s[4..]; }
    else if (startsWith(s, "_ZN")) { s = s[3..]; }
    else { s = s[2..]; }
    const end_pos = s.len - 1;
    let pos: usize = 0;
    let seg_count: usize = 0;
    let segs: [64][]const u8 = undefined;
    while (pos < end_pos && seg_count < 64) {
        let len: usize = 0;
        while (pos < end_pos && isDigit(s[pos])) {
            len = len * 10 + usize(s[pos] - '0');
            pos += 1;
        }
        if (pos + len > end_pos) { return null; }
        segs[seg_count] = s[pos .. pos + len];
        seg_count += 1;
        pos += len;
    }
    if (seg_count == 0) { return null; }
    const emit_count = if (seg_count >= 2 && isRustHashSegment(segs[seg_count - 1])) seg_count - 1 else seg_count;
    let i: usize = 0;
    while (i < emit_count) {
        if (i > 0) { if (!out.writeStr(alloc, "::")) { return null; } }
        if (!appendRustUnescaped(*out, alloc, segs[i])) { return null; }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

fn decodeItaniumType(s: []const u8, pos: *usize, out: *BoundedString, alloc: std.mem.Allocator, depth: usize): bool {
    if (depth > CPP_DEMANGLE_RECURSION_LIMIT || pos.* >= s.len) { return false; }
    const c = s[pos.*];
    pos.* += 1;
    if (c == 'v') { return out.writeStr(alloc, "void"); }
    if (c == 'b') { return out.writeStr(alloc, "bool"); }
    if (c == 'c') { return out.writeStr(alloc, "char"); }
    if (c == 'a') { return out.writeStr(alloc, "signed char"); }
    if (c == 'h') { return out.writeStr(alloc, "unsigned char"); }
    if (c == 's') { return out.writeStr(alloc, "short"); }
    if (c == 't') { return out.writeStr(alloc, "unsigned short"); }
    if (c == 'i') { return out.writeStr(alloc, "int"); }
    if (c == 'j') { return out.writeStr(alloc, "unsigned int"); }
    if (c == 'l') { return out.writeStr(alloc, "long"); }
    if (c == 'm') { return out.writeStr(alloc, "unsigned long"); }
    if (c == 'x') { return out.writeStr(alloc, "long long"); }
    if (c == 'y') { return out.writeStr(alloc, "unsigned long long"); }
    if (c == 'f') { return out.writeStr(alloc, "float"); }
    if (c == 'd') { return out.writeStr(alloc, "double"); }
    if (c == 'e') { return out.writeStr(alloc, "long double"); }
    if (c == 'K') {
        if (!decodeItaniumType(s, pos, out, alloc, depth + 1)) { return false; }
        return out.writeStr(alloc, " const");
    }
    if (c == 'P') {
        if (!decodeItaniumType(s, pos, out, alloc, depth + 1)) { return false; }
        return out.writeStr(alloc, "*");
    }
    if (c == 'R') {
        if (!decodeItaniumType(s, pos, out, alloc, depth + 1)) { return false; }
        return out.writeStr(alloc, "&");
    }
    if (isDigit(c)) {
        pos.* -= 1;
        let len: usize = 0;
        while (pos.* < s.len && isDigit(s[pos.*])) {
            len = len * 10 + usize(s[pos.*] - '0');
            pos.* += 1;
        }
        if (pos.* + len > s.len) { return false; }
        const ok = out.writeStr(alloc, s[pos.* .. pos.* + len]);
        pos.* += len;
        return ok;
    }
    return false;
}

fn decodeItaniumParams(s: []const u8, pos: *usize, out: *BoundedString, alloc: std.mem.Allocator): bool {
    if (!out.writeByte(alloc, '(')) { return false; }
    if (!(pos.* + 1 == s.len && s[pos.*] == 'v')) {
        let first_param = true;
        while (pos.* < s.len) {
            if (!first_param) { if (!out.writeStr(alloc, ", ")) { return false; } }
            if (!decodeItaniumType(s, pos, out, alloc, 0)) { return false; }
            first_param = false;
        }
    }
    return out.writeByte(alloc, ')');
}

/// Attempts to demangle an MSVC mangled symbol (`?...` / `@?...`).
pub fn tryDemangleMsvc(alloc: std.mem.Allocator, ident: []const u8, opts: DemangleOptions): ([]u8)? {
    if (!isMaybeMsvc(ident)) { return null; }
    let pos: usize = if (startsWith(ident, "@?")) 2 else 1;
    let parts: [32][]const u8 = undefined;
    let count: usize = 0;
    let depth: usize = 0;
    while (pos < ident.len && count < 32 && depth < MSVC_MAX_RECURSION_DEPTH) {
        depth += 1;
        if (ident[pos] == '@') { pos += 1; break; }
        const start = pos;
        while (pos < ident.len && ident[pos] != '@') { pos += 1; }
        if (pos == start) { break; }
        parts[count] = ident[start..pos];
        count += 1;
        if (pos < ident.len && ident[pos] == '@') { pos += 1; }
    }
    if (count == 0) { return null; }
    let out = BoundedString.init(MAX_DEMANGLED_LEN);
    defer out.deinit(alloc);
    let idx: usize = count;
    while (idx > 0) {
        idx -= 1;
        if (idx < count - 1) { if (!out.writeStr(alloc, "::")) { return null; } }
        if (!out.writeStr(alloc, parts[idx])) { return null; }
    }
    if (opts.parameters) { if (!out.writeStr(alloc, "()")) { return null; } }
    return out.toOwnedSlice(alloc);
}

/// Attempts to demangle an Itanium C++ or MSVC symbol.
pub fn tryDemangleCpp(alloc: std.mem.Allocator, ident: []const u8, opts: DemangleOptions): ([]u8)? {
    if (isMaybeMsvc(ident)) { return tryDemangleMsvc(alloc, ident, opts); }
    if (!isMaybeCpp(ident)) { return null; }
    const stripped = stripHashSuffix(ident);
    let pos: usize = 0;
    while (pos < stripped.len && stripped[pos] == '_') { pos += 1; }
    if (pos >= stripped.len || stripped[pos] != 'Z') { return null; }
    pos += 1;
    if (pos >= stripped.len) { return null; }

    let out = BoundedString.init(MAX_DEMANGLED_LEN);
    defer out.deinit(alloc);

    if (stripped[pos] == 'N') {
        pos += 1;
        let is_const = false;
        if (pos < stripped.len && stripped[pos] == 'K') {
            is_const = true;
            pos += 1;
        }
        let first = true;
        while (pos < stripped.len && stripped[pos] != 'E') {
            if (!isDigit(stripped[pos])) { return null; }
            let len: usize = 0;
            while (pos < stripped.len && isDigit(stripped[pos])) {
                len = len * 10 + usize(stripped[pos] - '0');
                pos += 1;
            }
            if (len == 0 || pos + len > stripped.len) { return null; }
            if (!first) { if (!out.writeStr(alloc, "::")) { return null; } }
            if (!out.writeStr(alloc, stripped[pos .. pos + len])) { return null; }
            first = false;
            pos += len;
        }
        if (pos >= stripped.len || stripped[pos] != 'E') { return null; }
        pos += 1;
        if (opts.parameters && pos < stripped.len) {
            if (!decodeItaniumParams(stripped, *pos, *out, alloc)) { return null; }
        }
        if (is_const && opts.parameters) {
            if (!out.writeStr(alloc, " const")) { return null; }
        }
        return out.toOwnedSlice(alloc);
    }

    if (!isDigit(stripped[pos])) { return null; }
    let name_len: usize = 0;
    while (pos < stripped.len && isDigit(stripped[pos])) {
        name_len = name_len * 10 + usize(stripped[pos] - '0');
        pos += 1;
    }
    if (name_len == 0 || pos + name_len > stripped.len) { return null; }
    if (!out.writeStr(alloc, stripped[pos .. pos + name_len])) { return null; }
    pos += name_len;
    if (opts.parameters && pos < stripped.len) {
        if (!decodeItaniumParams(stripped, *pos, *out, alloc)) { return null; }
    }
    return out.toOwnedSlice(alloc);
}

/// Attempts to demangle a Swift mangled symbol (`$s...`, `_$s...`).
pub fn tryDemangleSwift(alloc: std.mem.Allocator, ident: []const u8, _opts: DemangleOptions): ([]u8)? {
    if (!isMaybeSwift(ident)) { return null; }
    let pos: usize = 2;
    if (startsWith(ident, "_$s") || startsWith(ident, "_$S") || startsWith(ident, "_T0")) { pos = 3; }
    else if (startsWith(ident, "__T0")) { pos = 4; }
    let out = BoundedString.init(MAX_DEMANGLED_LEN);
    defer out.deinit(alloc);
    let first = true;
    while (pos < ident.len && isDigit(ident[pos])) {
        let len: usize = 0;
        while (pos < ident.len && isDigit(ident[pos])) {
            len = len * 10 + usize(ident[pos] - '0');
            pos += 1;
        }
        if (len == 0 || pos + len > ident.len) { break; }
        if (!first) { if (!out.writeByte(alloc, '.')) { return null; } }
        if (!out.writeStr(alloc, ident[pos .. pos + len])) { return null; }
        first = false;
        pos += len;
        if (pos < ident.len && (ident[pos] == 'O' || ident[pos] == 'V' || ident[pos] == 'C')) {
            pos += 1;
        }
    }
    if (out.len() == 0) { return null; }
    return out.toOwnedSlice(alloc);
}

/// Demangles an Objective-C symbol (identity copy).
pub fn demangleObjc(alloc: std.mem.Allocator, ident: []const u8, _opts: DemangleOptions): ([]u8)? {
    return unsafe { alloc.dupe(u8, ident) } catch return null;
}

/// Attempts to demangle an Objective-C++ symbol.
pub fn tryDemangleObjcpp(alloc: std.mem.Allocator, ident: []const u8, opts: DemangleOptions): ([]u8)? {
    if (isMaybeObjc(ident)) { return demangleObjc(alloc, ident, opts); }
    if (isMaybeCpp(ident)) { return tryDemangleCpp(alloc, ident, opts); }
    return null;
}

/// Infers the programming language of a `Name` from its mangled form.
pub fn detectLanguage(name: Name): Language {
    if (name.language() != Language.unknown) { return name.language(); }
    const raw = name.asStr();
    if (isMaybeObjc(raw)) { return Language.obj_c; }
    if (isMaybeRust(raw)) { return Language.rust; }
    if (isMaybeCpp(raw) || isMaybeMsvc(raw)) { return Language.cxx; }
    if (isMaybeSwift(raw)) { return Language.swift; }
    return Language.unknown;
}

/// Demangles a `Name` with the given `DemangleOptions`, returning `null` on failure.
pub fn demangleName(alloc: std.mem.Allocator, name: Name, opts: DemangleOptions): ([]u8)? {
    const raw = name.asStr();
    if (name.mangling() == NameMangling.unmangled || isMaybeMd5(raw)) {
        return unsafe { alloc.dupe(u8, raw) } catch return null;
    }
    const lang = detectLanguage(name);
    if (lang == Language.obj_c) { return demangleObjc(alloc, raw, opts); }
    if (lang == Language.obj_cxx) { return tryDemangleObjcpp(alloc, raw, opts); }
    if (lang == Language.rust) { return tryDemangleRust(alloc, raw, opts); }
    if (lang == Language.cxx) { return tryDemangleCpp(alloc, raw, opts); }
    if (lang == Language.swift) { return tryDemangleSwift(alloc, raw, opts); }
    return null;
}

/// Tries to demangle a `Name`, falling back to borrowing the original symbol string.
pub fn tryDemangleName(alloc: std.mem.Allocator, name: Name, opts: DemangleOptions): DemangleResult {
    if (name.mangling() == NameMangling.unmangled) {
        return DemangleResult.borrowed(name.asStr());
    }
    if (demangled := demangleName(alloc, name, opts)) {
        return DemangleResult.fromOwned(demangled);
    }
    return DemangleResult.borrowed(name.asStr());
}

/// Shortcut to demangle an identifier with `DemangleOptions.complete()`, falling back to `ident`.
pub fn demangle(alloc: std.mem.Allocator, ident: []const u8): DemangleResult {
    return tryDemangleName(alloc, Name.fromStr(ident), DemangleOptions.complete());
}
