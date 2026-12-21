// Core Figment Value model: `Value`, `Num`, `Empty`, `FigmentDict`, `ProfileMap`.
// Mirrors `figment::value::value`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { eqIgnoreCase, trim } from "cap:ascii";
import { Profile } from "../profile.cp";
import { CaseOrder } from "../uncased.cp";
import { Tag } from "./tag.cp";
import { Actual } from "../error.cp";

/// A value with no value: `None` or `Unit`.
pub enum Empty {
    None,
    Unit,

    /// Converts `self` into the corresponding `Actual`.
    fn toActual(): Actual {
        return switch (_) {
            .None => Actual.option(),
            .Unit => Actual.unit(),
        };
    }

    fn name(): []const u8 {
        return switch (_) {
            .None => "None",
            .Unit => "Unit",
        };
    }
}

/// Discriminant for all 14 numeric variants in `Num`.
pub enum NumKind {
    U8,
    U16,
    U32,
    U64,
    U128,
    USize,
    I8,
    I16,
    I32,
    I64,
    I128,
    ISize,
    F32,
    F64,
}

/// A signed, unsigned, or floating-point numeric value.
/// Covers all 14 Rust primitive numeric types (`U8`..`U128`, `USize`, `I8`..`I128`, `ISize`, `F32`, `F64`).
pub struct Num {
    kind: NumKind = .I64,
    u_val: u128 = 0,
    i_val: i128 = 0,
    f_val: f64 = 0.0,

    static fn u8Val(v: u8): Num {
        return Num{ kind: .U8, u_val: u128(v) };
    }

    static fn u16Val(v: u16): Num {
        return Num{ kind: .U16, u_val: u128(v) };
    }

    static fn u32Val(v: u32): Num {
        return Num{ kind: .U32, u_val: u128(v) };
    }

    static fn u64Val(v: u64): Num {
        return Num{ kind: .U64, u_val: u128(v) };
    }

    static fn u128Val(v: u128): Num {
        return Num{ kind: .U128, u_val: v };
    }

    static fn usizeVal(v: usize): Num {
        return Num{ kind: .USize, u_val: u128(v) };
    }

    static fn i8Val(v: i8): Num {
        return Num{ kind: .I8, i_val: i128(v) };
    }

    static fn i16Val(v: i16): Num {
        return Num{ kind: .I16, i_val: i128(v) };
    }

    static fn i32Val(v: i32): Num {
        return Num{ kind: .I32, i_val: i128(v) };
    }

    static fn i64Val(v: i64): Num {
        return Num{ kind: .I64, i_val: i128(v) };
    }

    static fn i128Val(v: i128): Num {
        return Num{ kind: .I128, i_val: v };
    }

    static fn isizeVal(v: isize): Num {
        return Num{ kind: .ISize, i_val: i128(v) };
    }

    static fn f32Val(v: f32): Num {
        return Num{ kind: .F32, f_val: f64(v) };
    }

    static fn f64Val(v: f64): Num {
        return Num{ kind: .F64, f_val: v };
    }

    /// Parses a string into the narrowest fitting `Num` variant, matching upstream `FromStr for Num`:
    /// - Contains `.` -> `F32` (if len <= 7) or `F64`
    /// - Starts with `-` -> narrowest signed `I8`/`I16`/`I32`/`I64`/`I128`
    /// - Otherwise -> narrowest unsigned `U8`/`U16`/`U32`/`U64`/`U128`
    static fn fromStr(raw: []const u8): Num? {
        const s = trim(raw);
        if (s.len == 0) return null;
        if (std.mem.indexOfScalar(u8, s, '.') != null) {
            const fv = std.fmt.parseFloat(f64, s) catch return null;
            if (s.len <= 7) {
                return Num.f32Val(fv as f32);
            }
            return Num.f64Val(fv);
        }
        if (s[0] == '-') {
            const iv = std.fmt.parseInt(i128, s, 10) catch return null;
            if (iv >= -128 && iv <= 127) return Num.i8Val(iv as i8);
            if (iv >= -32768 && iv <= 32767) return Num.i16Val(iv as i16);
            if (iv >= -2147483648 && iv <= 2147483647) return Num.i32Val(iv as i32);
            if (iv >= std.math.minInt(i64) && iv <= std.math.maxInt(i64)) return Num.i64Val(iv as i64);
            return Num.i128Val(iv);
        }
        const uv = std.fmt.parseInt(u128, s, 10) catch return null;
        if (uv <= 255) return Num.u8Val(uv as u8);
        if (uv <= 65535) return Num.u16Val(uv as u16);
        if (uv <= 4294967295) return Num.u32Val(uv as u32);
        if (uv <= std.math.maxInt(u64)) return Num.u64Val(uv as u64);
        return Num.u128Val(uv);
    }

    /// Returns `true` if `self` is an unsigned integer variant.
    fn isUnsigned(): bool {
        return switch (_.kind) {
            .U8, .U16, .U32, .U64, .U128, .USize => true,
            else => false,
        };
    }

    /// Returns `true` if `self` is a signed integer variant.
    fn isSigned(): bool {
        return switch (_.kind) {
            .I8, .I16, .I32, .I64, .I128, .ISize => true,
            else => false,
        };
    }

    /// Returns `true` if `self` is a floating-point variant.
    fn isFloat(): bool {
        return _.kind == .F32 || _.kind == .F64;
    }

    /// Converts `self` into a `u32` if `self` is an unsigned variant with <= 32 bits.
    fn toU32(): u32? {
        return switch (_.kind) {
            .U8, .U16, .U32 => _.u_val as u32,
            else => null,
        };
    }

    /// Converts `self` into a `u64` if `self` is an unsigned variant fitting in `u64`.
    fn toU64(): u64? {
        if (!_.isUnsigned()) return null;
        if (_.u_val > std.math.maxInt(u64)) return null;
        return _.u_val as u64;
    }

    /// Converts `self` into a `u128` if `self` is an unsigned variant.
    fn toU128(): u128? {
        if (_.isUnsigned()) return _.u_val;
        return null;
    }

    /// Converts `self` into a `u128` if non-negative (including non-negative signed variants).
    fn toU128Lossy(): u128? {
        if (_.isUnsigned()) return _.u_val;
        if (_.isSigned() && _.i_val >= 0) return _.i_val as u128;
        return null;
    }

    /// Converts `self` into an `i64` if `self` is a signed variant fitting in `i64`.
    fn toI64(): i64? {
        if (!_.isSigned()) return null;
        if (_.i_val < std.math.minInt(i64) || _.i_val > std.math.maxInt(i64)) return null;
        return _.i_val as i64;
    }

    /// Converts `self` into an `i128` if `self` is a signed variant.
    fn toI128(): i128? {
        if (_.isSigned()) return _.i_val;
        return null;
    }

    /// Converts `self` into an `i128` even from unsigned variants if fitting in `i128`.
    fn toI128Lossy(): i128? {
        if (_.isSigned()) return _.i_val;
        if (_.isUnsigned() && _.u_val <= @as(u128, std.math.maxInt(i128))) return _.u_val as i128;
        return null;
    }

    /// Converts `self` into an `f64` if `self` is `F32` or `F64`.
    fn toF64(): f64? {
        if (_.isFloat()) return _.f_val;
        return null;
    }

    /// Converts any `Num` to `f64` lossily.
    fn toF64Lossy(): f64 {
        if (_.isFloat()) return _.f_val;
        if (_.isUnsigned()) return @as(f64, @floatFromInt(_.u_val));
        return @as(f64, @floatFromInt(_.i_val));
    }

    /// Converts `self` into the corresponding `Actual`.
    fn toActual(): Actual {
        if (_.isUnsigned()) return Actual.fromUnsigned(_.u_val);
        if (_.isSigned()) return Actual.fromSigned(_.i_val);
        return Actual.fromFloat(_.f_val);
    }

    /// Equality matches upstream `PartialEq for Num` (compares via `toActual()`).
    fn eq(other: Num): bool {
        return _.toActual().eq(other.toActual());
    }

    /// Formats `Num` as a decimal string.
    fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        if (_.isUnsigned()) {
            return std.fmt.allocPrint(alloc, "{d}", .{ _.u_val });
        }
        if (_.isSigned()) {
            return std.fmt.allocPrint(alloc, "{d}", .{ _.i_val });
        }
        return std.fmt.allocPrint(alloc, "{d}", .{ _.f_val });
    }
}

/// Entry stored inside a `FigmentDict` (ordered `String -> Value` map).
pub struct DictEntry {
    key: []const u8 = "",
    key_owned: bool = false,
    value: Value = .{},
}

/// An ordered dictionary mapping string keys to `Value`s (analogous to `BTreeMap<String, Value>`).
pub struct FigmentDict {
    entries: std.ArrayList(DictEntry) = .empty,

    static fn init(): FigmentDict {
        return FigmentDict{ entries: .empty };
    }

    fn len(): usize {
        return _.entries.items.len;
    }

    fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    fn items(): []const DictEntry {
        return _.entries.items;
    }

    /// Binary search by key in sorted `entries`.
    fn findIndex(key: []const u8): usize? {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const order = std.mem.order(u8, _.entries.items[mid].key, key);
            if (order == .eq) return mid;
            if (order == .lt) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    fn lowerBound(key: []const u8): usize {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (std.mem.order(u8, _.entries.items[mid].key, key) == .lt) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Inserts `key => val`, duplicating `key` on `alloc`.
    /// If `key` already existed, frees the old value and replaces it.
    fn insert(*_, alloc: std.mem.Allocator, key: []const u8, val: Value): ! {
        if (idx := _.findIndex(key)) {
            _.entries.items[idx].value.deinit(alloc);
            _.entries.items[idx].value = val;
            return;
        }
        const owned_key = unsafe { alloc.dupe(u8, key) }?;
        errdefer { unsafe { alloc.free(owned_key); } }
        const pos = _.lowerBound(key);
        _.entries.insert(alloc, pos, DictEntry{
            key: owned_key,
            key_owned: true,
            value: val,
        })?;
    }

    /// Returns a copy of the `Value` for `key`, or `null`.
    fn get(key: []const u8): Value? {
        if (idx := _.findIndex(key)) {
            return _.entries.items[idx].value;
        }
        return null;
    }

    /// Returns a mutable pointer to the `Value` for `key`, or `null`.
    fn getPtr(*_, key: []const u8): *Value!? {
        if (idx := _.findIndex(key)) {
            return &_.entries.items[idx].value;
        }
        return null;
    }

    /// Returns `true` if `key` is present.
    fn containsKey(key: []const u8): bool {
        return _.findIndex(key) != null;
    }

    /// Removes `key` and returns its `Value` (freeing the stored key string).
    fn remove(*_, alloc: std.mem.Allocator, key: []const u8): Value? {
        if (idx := _.findIndex(key)) {
            const entry = _.entries.orderedRemove(idx);
            if (entry.key_owned && entry.key.len > 0) {
                unsafe { alloc.free(entry.key); }
            }
            return entry.value;
        }
        return null;
    }

    /// Recursively applies `tag` to all untagged (`Tag.Default()`) values in the dictionary.
    fn applyTag(*_, tag: Tag) {
        for (*entry of _.entries.items) {
            entry.value.applyTagIfDefault(tag);
        }
    }

    /// Structural equality comparing all keys and values in sorted order.
    fn eq(other: FigmentDict): bool {
        if (_.entries.items.len != other.entries.items.len) return false;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const a = _.entries.items[i];
            const b = other.entries.items[i];
            if (!std.mem.eql(u8, a.key, b.key)) return false;
            if (!a.value.eq(b.value)) return false;
        }
        return true;
    }

    /// Deep-clones this dictionary and all nested values.
    fn clone(alloc: std.mem.Allocator): FigmentDict! {
        let out = FigmentDict.init();
        errdefer out.deinit(alloc);
        out.entries.ensureTotalCapacity(alloc, _.entries.items.len)?;
        for (entry of _.entries.items) {
            const k = unsafe { alloc.dupe(u8, entry.key) }?;
            errdefer { unsafe { alloc.free(k); } }
            const v = entry.value.clone(alloc)?;
            out.entries.appendAssumeCapacity(DictEntry{
                key: k,
                key_owned: true,
                value: v,
            });
        }
        return out;
    }

    /// Frees all keys, values, and backing storage.
    fn deinit(*_, alloc: std.mem.Allocator) {
        for (*entry of _.entries.items) {
            if (entry.key_owned && entry.key.len > 0) {
                unsafe { alloc.free(entry.key); }
            }
            entry.value.deinit(alloc);
        }
        _.entries.deinit(alloc);
    }
}

/// Entry stored inside a `ProfileMap` (ordered `Profile -> FigmentDict` map).
pub struct ProfileMapEntry {
    profile: Profile = Profile.Default(),
    dict: FigmentDict = FigmentDict.init(),
}

/// An ordered map from `Profile` (case-insensitive) to `FigmentDict`.
/// Analogous to Rust's `Map<Profile, FigmentDict>` (`BTreeMap<Profile, FigmentDict>`).
pub struct ProfileMap {
    entries: std.ArrayList(ProfileMapEntry) = .empty,

    static fn init(): ProfileMap {
        return ProfileMap{ entries: .empty };
    }

    /// Creates a `ProfileMap` with a single `(profile, dict)` entry (like `Profile::collect`).
    static fn single(alloc: std.mem.Allocator, profile: Profile, dict: FigmentDict): ProfileMap! {
        let pm = ProfileMap.init();
        errdefer pm.deinit(alloc);
        const prof_clone = profile.clone(alloc)?;
        pm.entries.append(alloc, ProfileMapEntry{ profile: prof_clone, dict: dict })?;
        return pm;
    }

    fn len(): usize {
        return _.entries.items.len;
    }

    fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    fn items(): []const ProfileMapEntry {
        return _.entries.items;
    }

    fn findIndex(profile: Profile): usize? {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const order = _.entries.items[mid].profile.cmp(profile);
            if (order == .Equal) return mid;
            if (order == .Less) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    fn lowerBound(profile: Profile): usize {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.entries.items[mid].profile.cmp(profile) == .Less) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Inserts `profile => dict`, replacing any existing dict for that profile.
    fn insert(*_, alloc: std.mem.Allocator, profile: Profile, dict: FigmentDict): ! {
        if (idx := _.findIndex(profile)) {
            _.entries.items[idx].dict.deinit(alloc);
            _.entries.items[idx].dict = dict;
            return;
        }
        const prof_owned = profile.clone(alloc)?;
        const pos = _.lowerBound(profile);
        _.entries.insert(alloc, pos, ProfileMapEntry{ profile: prof_owned, dict: dict })?;
    }

    fn get(profile: Profile): FigmentDict? {
        if (idx := _.findIndex(profile)) {
            return _.entries.items[idx].dict;
        }
        return null;
    }

    fn getPtr(*_, profile: Profile): *FigmentDict!? {
        if (idx := _.findIndex(profile)) {
            return &_.entries.items[idx].dict;
        }
        return null;
    }

    fn contains(profile: Profile): bool {
        return _.findIndex(profile) != null;
    }

    fn remove(*_, alloc: std.mem.Allocator, profile: Profile): FigmentDict? {
        if (idx := _.findIndex(profile)) {
            let entry = _.entries.orderedRemove(idx);
            entry.profile.deinit(alloc);
            return entry.dict;
        }
        return null;
    }

    /// Tags every value in every profile dictionary with `base_tag.forProfile(p)`.
    fn tagAll(*_, base_tag: Tag) {
        for (*entry of _.entries.items) {
            const ptag = base_tag.forProfile(entry.profile);
            entry.dict.applyTag(ptag);
        }
    }

    fn clone(alloc: std.mem.Allocator): ProfileMap! {
        let out = ProfileMap.init();
        errdefer out.deinit(alloc);
        out.entries.ensureTotalCapacity(alloc, _.entries.items.len)?;
        for (entry of _.entries.items) {
            const p = entry.profile.clone(alloc)?;
            const d = entry.dict.clone(alloc)?;
            out.entries.appendAssumeCapacity(ProfileMapEntry{ profile: p, dict: d });
        }
        return out;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        for (*entry of _.entries.items) {
            entry.profile.deinit(alloc);
            entry.dict.deinit(alloc);
        }
        _.entries.deinit(alloc);
    }
}

/// Discriminant for `Value`.
pub enum ValueKind {
    String,
    Char,
    Bool,
    Num,
    Empty,
    Dict,
    Array,
}

/// An enum-like tagged value representing all possible Figment configuration values.
pub struct Value {
    kind: ValueKind = .Empty,
    tag_val: Tag = Tag.Default(),
    str_val: []const u8 = "",
    str_owned: bool = false,
    char_val: u21 = 0,
    bool_val: bool = false,
    num_val: Num = .{},
    empty_val: Empty = .None,
    dict_val: FigmentDict = FigmentDict.init(),
    array_val: std.ArrayList(Value) = .empty,

    // --- Constructors ---

    static fn fromStr(s: []const u8): Value {
        return Value{ kind: .String, tag_val: Tag.Default(), str_val: s, str_owned: false };
    }

    static fn fromStrOwned(alloc: std.mem.Allocator, s: []const u8): Value! {
        const dup = unsafe { alloc.dupe(u8, s) }?;
        return Value{ kind: .String, tag_val: Tag.Default(), str_val: dup, str_owned: true };
    }

    static fn adoptStr(buf: []const u8): Value {
        return Value{ kind: .String, tag_val: Tag.Default(), str_val: buf, str_owned: true };
    }

    static fn fromChar(c: u21): Value {
        return Value{ kind: .Char, tag_val: Tag.Default(), char_val: c };
    }

    static fn fromBool(b: bool): Value {
        return Value{ kind: .Bool, tag_val: Tag.Default(), bool_val: b };
    }

    static fn fromNum(n: Num): Value {
        return Value{ kind: .Num, tag_val: Tag.Default(), num_val: n };
    }

    static fn fromU8(v: u8): Value {
        return Value.fromNum(Num.u8Val(v));
    }

    static fn fromU16(v: u16): Value {
        return Value.fromNum(Num.u16Val(v));
    }

    static fn fromU32(v: u32): Value {
        return Value.fromNum(Num.u32Val(v));
    }

    static fn fromU64(v: u64): Value {
        return Value.fromNum(Num.u64Val(v));
    }

    static fn fromU128(v: u128): Value {
        return Value.fromNum(Num.u128Val(v));
    }

    static fn fromUsize(v: usize): Value {
        return Value.fromNum(Num.usizeVal(v));
    }

    static fn fromI8(v: i8): Value {
        return Value.fromNum(Num.i8Val(v));
    }

    static fn fromI16(v: i16): Value {
        return Value.fromNum(Num.i16Val(v));
    }

    static fn fromI32(v: i32): Value {
        return Value.fromNum(Num.i32Val(v));
    }

    static fn fromI64(v: i64): Value {
        return Value.fromNum(Num.i64Val(v));
    }

    static fn fromI128(v: i128): Value {
        return Value.fromNum(Num.i128Val(v));
    }

    static fn fromIsize(v: isize): Value {
        return Value.fromNum(Num.isizeVal(v));
    }

    static fn fromF32(v: f32): Value {
        return Value.fromNum(Num.f32Val(v));
    }

    static fn fromF64(v: f64): Value {
        return Value.fromNum(Num.f64Val(v));
    }

    static fn fromEmpty(e: Empty): Value {
        return Value{ kind: .Empty, tag_val: Tag.Default(), empty_val: e };
    }

    static fn none(): Value {
        return Value.fromEmpty(.None);
    }

    static fn unit(): Value {
        return Value.fromEmpty(.Unit);
    }

    static fn fromDict(d: FigmentDict): Value {
        return Value{ kind: .Dict, tag_val: Tag.Default(), dict_val: d };
    }

    static fn fromArray(arr: std.ArrayList(Value)): Value {
        return Value{ kind: .Array, tag_val: Tag.Default(), array_val: arr };
    }

    static fn emptyArray(): Value {
        return Value{ kind: .Array, tag_val: Tag.Default(), array_val: .empty };
    }

    // --- Tag methods ---

    /// Returns the `Tag` applied to this value.
    fn tag(): Tag {
        return _.tag_val;
    }

    /// Sets the `Tag` directly on this value (non-recursive).
    fn setTag(*_, t: Tag) {
        _.tag_val = t;
    }

    /// Recursively sets `tag` on this value and all nested dict/array children whose tag is `Tag.Default()`.
    fn applyTagIfDefault(*_, t: Tag) {
        if (_.tag_val.isDefault()) {
            _.tag_val = t;
        }
        if (_.kind == .Dict) {
            for (*entry of _.dict_val.entries.items) {
                entry.value.applyTagIfDefault(t);
            }
        } else if (_.kind == .Array) {
            for (*item of _.array_val.items) {
                item.applyTagIfDefault(t);
            }
        }
    }

    // --- Path lookup ---

    /// Looks up a nested value at dot-delimited `path` (e.g. `"apple.bat.pie"`).
    /// Returns a cloned `Value` if found, or `null`.
    fn find(alloc: std.mem.Allocator, path: []const u8): Value?! {
        const found = _.findRef(path) orelse return null;
        return found.clone(alloc)?;
    }

    /// Non-consuming dot-path lookup returning a copy of the shallow `Value` view.
    fn findRef(path: []const u8): Value? {
        let cur: Value = Value{
            kind: _.kind,
            tag_val: _.tag_val,
            str_val: _.str_val,
            str_owned: _.str_owned,
            char_val: _.char_val,
            bool_val: _.bool_val,
            num_val: _.num_val,
            empty_val: _.empty_val,
            dict_val: _.dict_val,
            array_val: _.array_val,
        };
        let it = std.mem.splitScalar(u8, path, '.');
        while (seg := it.next()) {
            if (seg.len == 0) {
                return cur;
            }
            if (cur.kind != .Dict) return null;
            cur = cur.dict_val.get(seg) orelse return null;
        }
        return cur;
    }

    // --- Type accessors ---

    fn asStr(): ([]const u8)? {
        if (_.kind == .String) return _.str_val;
        return null;
    }

    fn toChar(): u21? {
        if (_.kind == .Char) return _.char_val;
        return null;
    }

    fn toBool(): bool? {
        if (_.kind == .Bool) return _.bool_val;
        return null;
    }

    fn toNum(): Num? {
        if (_.kind == .Num) return _.num_val;
        return null;
    }

    fn toEmpty(): Empty? {
        if (_.kind == .Empty) return _.empty_val;
        return null;
    }

    fn asDict(): FigmentDict? {
        if (_.kind == .Dict) return _.dict_val;
        return null;
    }

    fn asArray(): ([]const Value)? {
        if (_.kind == .Array) return _.array_val.items;
        return null;
    }

    fn toU128(): u128? {
        const n = _.toNum() orelse return null;
        return n.toU128();
    }

    fn toI128(): i128? {
        const n = _.toNum() orelse return null;
        return n.toI128();
    }

    fn toF64(): f64? {
        const n = _.toNum() orelse return null;
        return n.toF64();
    }

    /// Converts `self` to a `bool` lossily:
    /// - `Bool(b)` -> `b`
    /// - `Num(0)` -> `false`, `Num(1)` -> `true`
    /// - `String` case-insensitively `"true"`, `"yes"`, `"1"`, `"on"` -> `true`
    /// - `String` case-insensitively `"false"`, `"no"`, `"0"`, `"off"` -> `false`
    fn toBoolLossy(): bool? {
        if (_.kind == .Bool) return _.bool_val;
        if (_.kind == .Num) {
            const u = _.num_val.toU128Lossy() orelse return null;
            if (u == 0) return false;
            if (u == 1) return true;
            return null;
        }
        if (_.kind == .String) {
            if (eqIgnoreCase(_.str_val, "true") || eqIgnoreCase(_.str_val, "yes") || eqIgnoreCase(_.str_val, "1") || eqIgnoreCase(_.str_val, "on")) {
                return true;
            }
            if (eqIgnoreCase(_.str_val, "false") || eqIgnoreCase(_.str_val, "no") || eqIgnoreCase(_.str_val, "0") || eqIgnoreCase(_.str_val, "off")) {
                return false;
            }
            return null;
        }
        return null;
    }

    /// Converts `self` to a `Num` if it is a `Value.Num` or a `Value.String` parseable as `Num`.
    fn toNumLossy(): Num? {
        if (_.kind == .Num) return _.num_val;
        if (_.kind == .String) return Num.fromStr(_.str_val);
        return null;
    }

    /// Converts `self` into the corresponding `Actual`.
    fn toActual(): Actual {
        return switch (_.kind) {
            .String => Actual.fromStr(_.str_val),
            .Char => Actual.fromChar(_.char_val),
            .Bool => Actual.fromBool(_.bool_val),
            .Num => _.num_val.toActual(),
            .Empty => _.empty_val.toActual(),
            .Dict => Actual.map(),
            .Array => Actual.seq(),
        };
    }

    /// Structural equality (ignoring `Tag`, matching upstream `PartialEq for Value`).
    fn eq(other: Value): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .String => std.mem.eql(u8, _.str_val, other.str_val),
            .Char => _.char_val == other.char_val,
            .Bool => _.bool_val == other.bool_val,
            .Num => _.num_val.eq(other.num_val),
            .Empty => _.empty_val == other.empty_val,
            .Dict => _.dict_val.eq(other.dict_val),
            .Array => blk: {
                if (_.array_val.items.len != other.array_val.items.len) break :blk false;
                let i: usize = 0;
                while (i < _.array_val.items.len) : (i += 1) {
                    if (!_.array_val.items[i].eq(other.array_val.items[i])) break :blk false;
                }
                break :blk true;
            },
        };
    }

    /// Deep-clones this `Value` including all nested dictionaries, arrays, and strings.
    fn clone(alloc: std.mem.Allocator): Value! {
        return switch (_.kind) {
            .String => blk: {
                if (_.str_owned) {
                    const dup = unsafe { alloc.dupe(u8, _.str_val) }?;
                    break :blk Value{ kind: .String, tag_val: _.tag_val, str_val: dup, str_owned: true };
                }
                break :blk Value{ kind: .String, tag_val: _.tag_val, str_val: _.str_val, str_owned: false };
            },
            .Char => Value{ kind: .Char, tag_val: _.tag_val, char_val: _.char_val },
            .Bool => Value{ kind: .Bool, tag_val: _.tag_val, bool_val: _.bool_val },
            .Num => Value{ kind: .Num, tag_val: _.tag_val, num_val: _.num_val },
            .Empty => Value{ kind: .Empty, tag_val: _.tag_val, empty_val: _.empty_val },
            .Dict => blk: {
                const d = _.dict_val.clone(alloc)?;
                break :blk Value{ kind: .Dict, tag_val: _.tag_val, dict_val: d };
            },
            .Array => blk: {
                let arr = ManagedVec<Value>.init(alloc);
                errdefer {
                    for (*item of arr.items) item.deinit(alloc);
                    arr.deinit();
                }
                arr.reserve(_.array_val.items.len)?;
                for (item of _.array_val.items) {
                    const cloned = item.clone(alloc)?;
                    arr.appendAssumeCapacity(cloned);
                }
                break :blk Value{ kind: .Array, tag_val: _.tag_val, array_val: arr };
            },
        };
    }

    /// Recursively frees all owned memory.
    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == .String) {
            if (_.str_owned && _.str_val.len > 0) {
                unsafe { alloc.free(_.str_val); }
            }
            _.str_val = "";
            _.str_owned = false;
        } else if (_.kind == .Dict) {
            _.dict_val.deinit(alloc);
        } else if (_.kind == .Array) {
            for (*item of _.array_val.items) {
                item.deinit(alloc);
            }
            _.array_val.deinit(alloc);
        }
    }
}
