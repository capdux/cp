// Type definitions for CP

import { startsWith, endsWith, isHexDigit, isDigit } from "cap:ascii";
import { Language, Name, NameMangling } from "../../symbolic-common/src/index.cp";
export class DemangleOptions {
    return_type: bool,
    parameters: bool,
    fn complete(): DemangleOptions;
    fn nameOnly(): DemangleOptions;
    fn withReturnType(enabled: bool): DemangleOptions;
    fn withParameters(enabled: bool): DemangleOptions;
}

export class BoundedString {
    buf: std.ArrayListUnmanaged(u8),
    bound: usize,
    fn init(bound: usize): BoundedString;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn asSlice(): &[]u8;
    fn writeStr(_: auto, alloc: std.mem.Allocator, s: &[]u8): bool;
    fn writeByte(_: auto, alloc: std.mem.Allocator, b: u8): bool;
    fn toOwnedSlice(_: auto, alloc: std.mem.Allocator): ([]u8)?;
}

export class DemangleResult {
    data: &[]u8,
    owned: bool,
    fn borrowed(s: &[]u8): DemangleResult;
    fn fromOwned(s: []u8): DemangleResult;
    fn asStr(): &[]u8;
    fn isOwned(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn isMaybeObjc(ident: &[]u8): bool;
export fn isMaybeCpp(ident: &[]u8): bool;
export fn isMaybeMsvc(ident: &[]u8): bool;
export fn isMaybeMd5(ident: &[]u8): bool;
export fn isMaybeSwift(ident: &[]u8): bool;
export fn stripHashSuffix(ident: &[]u8): &[]u8;
export fn isRustHashSegment(seg: &[]u8): bool;
export fn isMaybeRust(ident: &[]u8): bool;
export fn appendRustUnescaped(out: &mut BoundedString, alloc: std.mem.Allocator, seg: &[]u8): bool;
export fn tryDemangleRust(alloc: std.mem.Allocator, ident: &[]u8, _opts: DemangleOptions): ([]u8)?;
export fn decodeItaniumType(s: &[]u8, pos: &mut usize, out: &mut BoundedString, alloc: std.mem.Allocator, depth: usize): bool;
export fn decodeItaniumParams(s: &[]u8, pos: &mut usize, out: &mut BoundedString, alloc: std.mem.Allocator): bool;
export fn tryDemangleMsvc(alloc: std.mem.Allocator, ident: &[]u8, opts: DemangleOptions): ([]u8)?;
export fn tryDemangleCpp(alloc: std.mem.Allocator, ident: &[]u8, opts: DemangleOptions): ([]u8)?;
export fn tryDemangleSwift(alloc: std.mem.Allocator, ident: &[]u8, _opts: DemangleOptions): ([]u8)?;
export fn demangleObjc(alloc: std.mem.Allocator, ident: &[]u8, _opts: DemangleOptions): ([]u8)?;
export fn tryDemangleObjcpp(alloc: std.mem.Allocator, ident: &[]u8, opts: DemangleOptions): ([]u8)?;
export fn detectLanguage(name: Name): Language;
export fn demangleName(alloc: std.mem.Allocator, name: Name, opts: DemangleOptions): ([]u8)?;
export fn tryDemangleName(alloc: std.mem.Allocator, name: Name, opts: DemangleOptions): DemangleResult;
export fn demangle(alloc: std.mem.Allocator, ident: &[]u8): DemangleResult;
