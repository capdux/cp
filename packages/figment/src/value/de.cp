// Value Deserializer and Interpreters (`DefaultInterpreter`, `LossyInterpreter`,
// `ConfiguredValueDe`, `ExtractResult<T>`).
// Mirrors `figment::value::de`.

const std = @import("std");
import { Profile } from "../profile.cp";
import { Metadata } from "../metadata.cp";
import { Tag, TagMap } from "./tag.cp";
import { Value, Num, Empty, FigmentDict } from "./value.cp";
import { RelativePathBuf, Tagged, Either, SelectedProfile } from "./magic.cp";
import { FigmentDiagnostic, Actual, Kind } from "../error.cp";

/// Interpreter mode controlling strict vs lossy value conversion during extraction.
pub enum InterpreterMode {
    Default,
    Lossy,
}

pub type TaggedValue = Tagged<Value>;
pub type MetadataMap = TagMap<Metadata>;

/// Generic extraction result carrying either a deserialized value `T` or a `FigmentDiagnostic`.
pub struct ExtractResult<T> {
    ok: bool = false,
    value: T = undefined,
    err: FigmentDiagnostic = .{},

    static fn fromOk(v: T): ExtractResult<T> {
        return ExtractResult<T>{ ok: true, value: v, err: .{} };
    }

    static fn fromErr(e: FigmentDiagnostic): ExtractResult<T> {
        return ExtractResult<T>{ ok: false, value: undefined, err: e };
    }

    fn isOk(): bool {
        return _.ok;
    }

    fn isErr(): bool {
        return !_.ok;
    }

    fn unwrap(): T {
        if (!_.ok) @panic("ExtractResult.unwrap called on Err");
        return _.value;
    }

    fn unwrapOr(default_val: T): T {
        if (_.ok) return _.value;
        return default_val;
    }

    fn deinitErr(*_, alloc: std.mem.Allocator) {
        if (!_.ok) {
            _.err.deinit(alloc);
        }
    }
}

/// Default strict interpreter: converts `Value` only when the variant matches
/// the requested target type (no string-to-bool or string-to-number coercion).
pub static class DefaultInterpreter {
    pub fn toBool(val: Value): bool? {
        return val.toBool();
    }

    pub fn toNum(val: Value): Num? {
        return val.toNum();
    }

    pub fn toI64(val: Value): i64? {
        const n = val.toNum() orelse return null;
        if (iv := n.toI128Lossy()) {
            if (iv >= std.math.minInt(i64) && iv <= std.math.maxInt(i64)) {
                return iv as i64;
            }
        }
        return null;
    }

    pub fn toI128(val: Value): i128? {
        const n = val.toNum() orelse return null;
        return n.toI128Lossy();
    }

    pub fn toU64(val: Value): u64? {
        const n = val.toNum() orelse return null;
        if (uv := n.toU128Lossy()) {
            if (uv <= std.math.maxInt(u64)) {
                return uv as u64;
            }
        }
        return null;
    }

    pub fn toU128(val: Value): u128? {
        const n = val.toNum() orelse return null;
        return n.toU128Lossy();
    }

    pub fn toUsize(val: Value): usize? {
        const n = val.toNum() orelse return null;
        if (uv := n.toU128Lossy()) {
            if (uv <= std.math.maxInt(usize)) {
                return uv as usize;
            }
        }
        return null;
    }

    pub fn toF64(val: Value): f64? {
        const n = val.toNum() orelse return null;
        return n.toF64Lossy();
    }
}

/// Lossy interpreter: flexibly interprets strings and numbers as booleans and numbers.
/// Mirrors `figment::value::LossyInterpreter`.
pub static class LossyInterpreter {
    pub fn toBool(val: Value): bool? {
        return val.toBoolLossy();
    }

    pub fn toNum(val: Value): Num? {
        return val.toNumLossy();
    }

    pub fn toI64(val: Value): i64? {
        const n = val.toNumLossy() orelse return null;
        if (iv := n.toI128Lossy()) {
            if (iv >= std.math.minInt(i64) && iv <= std.math.maxInt(i64)) {
                return iv as i64;
            }
        }
        return null;
    }

    pub fn toI128(val: Value): i128? {
        const n = val.toNumLossy() orelse return null;
        return n.toI128Lossy();
    }

    pub fn toU64(val: Value): u64? {
        const n = val.toNumLossy() orelse return null;
        if (uv := n.toU128Lossy()) {
            if (uv <= std.math.maxInt(u64)) {
                return uv as u64;
            }
        }
        return null;
    }

    pub fn toU128(val: Value): u128? {
        const n = val.toNumLossy() orelse return null;
        return n.toU128Lossy();
    }

    pub fn toUsize(val: Value): usize? {
        const n = val.toNumLossy() orelse return null;
        if (uv := n.toU128Lossy()) {
            if (uv <= std.math.maxInt(usize)) {
                return uv as usize;
            }
        }
        return null;
    }

    pub fn toF64(val: Value): f64? {
        const n = val.toNumLossy() orelse return null;
        return n.toF64Lossy();
    }
}

/// A value deserializer configured with an `InterpreterMode`, `Profile`, and `TagMap<Metadata>`.
/// Mirrors `figment::value::ConfiguredValueDe`.
pub struct ConfiguredValueDe {
    value: Value = .{},
    mode: InterpreterMode = .Default,
    profile: Profile = Profile.Default(),
    metadata_map: (*const MetadataMap!)? = null,

    static fn init(
        value: Value,
        mode: InterpreterMode,
        profile: Profile,
        metadata_map: (*const MetadataMap!)?
    ): ConfiguredValueDe {
        return ConfiguredValueDe{
            value: value,
            mode: mode,
            profile: profile,
            metadata_map: metadata_map,
        };
    }

    fn makeTypeError(alloc: std.mem.Allocator, expected: []const u8): FigmentDiagnostic! {
        let e = FigmentDiagnostic.invalidType(_.value.toActual(), expected);
        e.retag(_.value.tag());
        if (mm := _.metadata_map) {
            unsafe {
                e.resolve(alloc, mm.*, _.profile)?;
            }
        }
        return e;
    }

    /// Extracts a `bool` using the configured interpreter mode.
    fn extractBool(alloc: std.mem.Allocator): ExtractResult<bool>! {
        const res = if (_.mode == .Lossy) LossyInterpreter.toBool(_.value) else DefaultInterpreter.toBool(_.value);
        if (b := res) {
            return ExtractResult<bool>.fromOk(b);
        }
        return ExtractResult<bool>.fromErr(_.makeTypeError(alloc, "a boolean")?);
    }

    /// Extracts an `i64` using the configured interpreter mode.
    fn extractI64(alloc: std.mem.Allocator): ExtractResult<i64>! {
        const res = if (_.mode == .Lossy) LossyInterpreter.toI64(_.value) else DefaultInterpreter.toI64(_.value);
        if (v := res) {
            return ExtractResult<i64>.fromOk(v);
        }
        return ExtractResult<i64>.fromErr(_.makeTypeError(alloc, "a signed 64-bit integer")?);
    }

    /// Extracts an `i128` using the configured interpreter mode.
    fn extractI128(alloc: std.mem.Allocator): ExtractResult<i128>! {
        const res = if (_.mode == .Lossy) LossyInterpreter.toI128(_.value) else DefaultInterpreter.toI128(_.value);
        if (v := res) {
            return ExtractResult<i128>.fromOk(v);
        }
        return ExtractResult<i128>.fromErr(_.makeTypeError(alloc, "a signed 128-bit integer")?);
    }

    /// Extracts a `u64` using the configured interpreter mode.
    fn extractU64(alloc: std.mem.Allocator): ExtractResult<u64>! {
        const res = if (_.mode == .Lossy) LossyInterpreter.toU64(_.value) else DefaultInterpreter.toU64(_.value);
        if (v := res) {
            return ExtractResult<u64>.fromOk(v);
        }
        return ExtractResult<u64>.fromErr(_.makeTypeError(alloc, "an unsigned 64-bit integer")?);
    }

    /// Extracts a `u128` using the configured interpreter mode.
    fn extractU128(alloc: std.mem.Allocator): ExtractResult<u128>! {
        const res = if (_.mode == .Lossy) LossyInterpreter.toU128(_.value) else DefaultInterpreter.toU128(_.value);
        if (v := res) {
            return ExtractResult<u128>.fromOk(v);
        }
        return ExtractResult<u128>.fromErr(_.makeTypeError(alloc, "an unsigned 128-bit integer")?);
    }

    /// Extracts a `usize` using the configured interpreter mode.
    fn extractUsize(alloc: std.mem.Allocator): ExtractResult<usize>! {
        const res = if (_.mode == .Lossy) LossyInterpreter.toUsize(_.value) else DefaultInterpreter.toUsize(_.value);
        if (v := res) {
            return ExtractResult<usize>.fromOk(v);
        }
        return ExtractResult<usize>.fromErr(_.makeTypeError(alloc, "a usize integer")?);
    }

    /// Extracts an `f64` using the configured interpreter mode.
    fn extractF64(alloc: std.mem.Allocator): ExtractResult<f64>! {
        const res = if (_.mode == .Lossy) LossyInterpreter.toF64(_.value) else DefaultInterpreter.toF64(_.value);
        if (v := res) {
            return ExtractResult<f64>.fromOk(v);
        }
        return ExtractResult<f64>.fromErr(_.makeTypeError(alloc, "a floating-point number")?);
    }

    /// Extracts an owned `[]u8` string.
    fn extractString(alloc: std.mem.Allocator): ExtractResult<[]u8>! {
        if (s := _.value.asStr()) {
            const dup = unsafe { alloc.dupe(u8, s) }?;
            return ExtractResult<[]u8>.fromOk(dup);
        }
        return ExtractResult<[]u8>.fromErr(_.makeTypeError(alloc, "a string")?);
    }

    /// Extracts a Unicode `u21` char.
    fn extractChar(alloc: std.mem.Allocator): ExtractResult<u21>! {
        if (c := _.value.toChar()) {
            return ExtractResult<u21>.fromOk(c);
        }
        if (s := _.value.asStr()) {
            if (s.len > 0) {
                const seq_len: usize = std.unicode.utf8ByteSequenceLength(s[0]) catch 0;
                if (seq_len == s.len) {
                    if (cp := std.unicode.utf8Decode(s) catch null) {
                        return ExtractResult<u21>.fromOk(cp);
                    }
                }
            }
        }
        return ExtractResult<u21>.fromErr(_.makeTypeError(alloc, "a character")?);
    }

    /// Extracts a `FigmentDict` (cloned).
    fn extractDict(alloc: std.mem.Allocator): ExtractResult<FigmentDict>! {
        if (d := _.value.asDict()) {
            const cloned = d.clone(alloc)?;
            return ExtractResult<FigmentDict>.fromOk(cloned);
        }
        return ExtractResult<FigmentDict>.fromErr(_.makeTypeError(alloc, "a map")?);
    }

    /// Extracts an array of `usize` using the configured interpreter mode.
    fn extractUsizeList(alloc: std.mem.Allocator): ExtractResult<std.ArrayList(usize)>! {
        const items = _.value.asArray() orelse {
            return ExtractResult<std.ArrayList(usize)>.fromErr(_.makeTypeError(alloc, "a sequence")?);
        };
        let out = std.ArrayList(usize).empty;
        errdefer out.deinit(alloc);
        for (elem of items) {
            const sub = ConfiguredValueDe.init(elem, _.mode, _.profile, _.metadata_map);
            let elem_res = sub.extractUsize(alloc)?;
            if (!elem_res.isOk()) {
                out.deinit(alloc);
                return ExtractResult<std.ArrayList(usize)>.fromErr(elem_res.err);
            }
            out.append(alloc, elem_res.value)?;
        }
        return ExtractResult<std.ArrayList(usize)>.fromOk(out);
    }

    /// Extracts an array of `i64` using the configured interpreter mode.
    fn extractI64List(alloc: std.mem.Allocator): ExtractResult<std.ArrayList(i64)>! {
        const items = _.value.asArray() orelse {
            return ExtractResult<std.ArrayList(i64)>.fromErr(_.makeTypeError(alloc, "a sequence")?);
        };
        let out = std.ArrayList(i64).empty;
        errdefer out.deinit(alloc);
        for (elem of items) {
            const sub = ConfiguredValueDe.init(elem, _.mode, _.profile, _.metadata_map);
            let elem_res = sub.extractI64(alloc)?;
            if (!elem_res.isOk()) {
                out.deinit(alloc);
                return ExtractResult<std.ArrayList(i64)>.fromErr(elem_res.err);
            }
            out.append(alloc, elem_res.value)?;
        }
        return ExtractResult<std.ArrayList(i64)>.fromOk(out);
    }

    /// Extracts an array of owned strings.
    fn extractStringList(alloc: std.mem.Allocator): ExtractResult<std.ArrayList([]u8)>! {
        const items = _.value.asArray() orelse {
            return ExtractResult<std.ArrayList([]u8)>.fromErr(_.makeTypeError(alloc, "a sequence")?);
        };
        let out = std.ArrayList([]u8).empty;
        errdefer {
            for (s of out.items) unsafe { alloc.free(s); }
            out.deinit(alloc);
        }
        for (elem of items) {
            const sub = ConfiguredValueDe.init(elem, _.mode, _.profile, _.metadata_map);
            let elem_res = sub.extractString(alloc)?;
            if (!elem_res.isOk()) {
                for (s of out.items) unsafe { alloc.free(s); }
                out.deinit(alloc);
                return ExtractResult<std.ArrayList([]u8)>.fromErr(elem_res.err);
            }
            out.append(alloc, elem_res.value)?;
        }
        return ExtractResult<std.ArrayList([]u8)>.fromOk(out);
    }

    /// Extracts a `RelativePathBuf` magic value resolved against this value's `Metadata`.
    fn extractRelativePath(alloc: std.mem.Allocator): ExtractResult<RelativePathBuf>! {
        const s = _.value.asStr() orelse {
            return ExtractResult<RelativePathBuf>.fromErr(_.makeTypeError(alloc, "a path string")?);
        };
        let md: Metadata? = null;
        if (mm := _.metadata_map) {
            md = unsafe { mm.get(_.value.tag()) };
        }
        const rpb = RelativePathBuf.fromValueAndMetadata(alloc, s, _.value.tag(), md)?;
        return ExtractResult<RelativePathBuf>.fromOk(rpb);
    }

    /// Extracts a `Tagged<Value>` preserving the value's provenance `Tag`.
    fn extractTaggedValue(alloc: std.mem.Allocator): ExtractResult<TaggedValue>! {
        const cloned = _.value.clone(alloc)?;
        return ExtractResult<TaggedValue>.fromOk(Tagged<Value>.init(_.value.tag(), cloned));
    }

    /// Extracts a `SelectedProfile` magic value.
    fn extractSelectedProfile(alloc: std.mem.Allocator): ExtractResult<SelectedProfile>! {
        const cloned_p = _.profile.clone(alloc)?;
        return ExtractResult<SelectedProfile>.fromOk(SelectedProfile.init(cloned_p));
    }
}
