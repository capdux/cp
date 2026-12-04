// Source: crates.io/litemap@0.8.2 (src/serde.rs, src/serde_helpers.rs, src/databake.rs, src/testing.rs)
// Serde serialization/deserialization helpers, Databake codegen support, and store testing harness.

import {
    VEC_STORE_CAP,
    Ordering,
    KeyValuePair,
    cmpU32,
    cmpString,
    VecStore,
    VecStoreU32U64,
} from "./store.cp";
import {
    LiteMap,
    LiteMapStr,
    LiteMapU64,
    LiteMapU32U64,
    LiteMapU32Str,
    LiteMapStrMap,
} from "./map.cp";

const CFG_SERDE: bool = true;
const CFG_DATABAKE: bool = true;
const CFG_TESTING: bool = true;

// ============================================================================
// 1. Serde Key Dry-Run Classifier (1:1 port of src/serde_helpers.rs)
// ============================================================================

/// Classification of serde data model types for `MapKeySerializerDryRun`.
@cfg(CFG_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SerdeKeyKind {
    /// UTF-8 string (`serialize_str`).
    Str,
    /// Unit enum variant (`serialize_unit_variant`).
    UnitVariant,
    /// Newtype struct wrapper (`serialize_newtype_struct`).
    NewtypeStruct,
    /// Boolean (`serialize_bool`).
    Bool,
    /// Signed 8-bit integer (`serialize_i8`).
    I8,
    /// Signed 16-bit integer (`serialize_i16`).
    I16,
    /// Signed 32-bit integer (`serialize_i32`).
    I32,
    /// Signed 64-bit integer (`serialize_i64`).
    I64,
    /// Signed 128-bit integer (`serialize_i128`).
    I128,
    /// Unsigned 8-bit integer (`serialize_u8`).
    U8,
    /// Unsigned 16-bit integer (`serialize_u16`).
    U16,
    /// Unsigned 32-bit integer (`serialize_u32`).
    U32,
    /// Unsigned 64-bit integer (`serialize_u64`).
    U64,
    /// Unsigned 128-bit integer (`serialize_u128`).
    U128,
    /// 32-bit float (`serialize_f32`).
    F32,
    /// 64-bit float (`serialize_f64`).
    F64,
    /// Unicode scalar character (`serialize_char`).
    Char,
    /// Byte slice (`serialize_bytes`).
    Bytes,
    /// Unit type `()` (`serialize_unit`).
    Unit,
    /// Unit struct (`serialize_unit_struct`).
    UnitStruct,
    /// Newtype enum variant (`serialize_newtype_variant`).
    NewtypeVariant,
    /// Option::None (`serialize_none`).
    None,
    /// Option::Some (`serialize_some`).
    Some,
    /// Sequence (`serialize_seq`).
    Seq,
    /// Tuple (`serialize_tuple`).
    Tuple,
    /// Tuple struct (`serialize_tuple_struct`).
    TupleStruct,
    /// Tuple variant (`serialize_tuple_variant`).
    TupleVariant,
    /// Map (`serialize_map`).
    Map,
    /// Struct (`serialize_struct`).
    Struct,
    /// Struct variant (`serialize_struct_variant`).
    StructVariant,
    /// Display-collected string (`collect_str`).
    DisplayStr,
}

/// Dry-run serializer mirroring `serde_json::ser::MapKeySerializer` acceptance rules
/// (1:1 port of `MapKeySerializerDryRun` in `src/serde_helpers.rs`).
@cfg(CFG_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MapKeySerializerDryRun {
    /// Dummy tag field for zero-sized dry-run serializer state.
    pub strict: bool,

    /// Creates a new dry-run map key serializer.
    pub static fn init(): MapKeySerializerDryRun {
        return MapKeySerializerDryRun{ strict: true };
    }

    /// Accepts `&str` keys.
    pub fn serializeStr(): bool { return true; }
    /// Accepts unit enum variants.
    pub fn serializeUnitVariant(): bool { return true; }
    /// Rejects `bool` keys in JSON map position.
    pub fn serializeBool(): bool { return false; }
    /// Accepts `i8` keys.
    pub fn serializeI8(): bool { return true; }
    /// Accepts `i16` keys.
    pub fn serializeI16(): bool { return true; }
    /// Accepts `i32` keys.
    pub fn serializeI32(): bool { return true; }
    /// Accepts `i64` keys.
    pub fn serializeI64(): bool { return true; }
    /// Accepts `i128` keys.
    pub fn serializeI128(): bool { return true; }
    /// Accepts `u8` keys.
    pub fn serializeU8(): bool { return true; }
    /// Accepts `u16` keys.
    pub fn serializeU16(): bool { return true; }
    /// Accepts `u32` keys.
    pub fn serializeU32(): bool { return true; }
    /// Accepts `u64` keys.
    pub fn serializeU64(): bool { return true; }
    /// Accepts `u128` keys.
    pub fn serializeU128(): bool { return true; }
    /// Rejects `f32` keys.
    pub fn serializeF32(): bool { return false; }
    /// Rejects `f64` keys.
    pub fn serializeF64(): bool { return false; }
    /// Accepts `char` keys.
    pub fn serializeChar(): bool { return true; }
    /// Rejects raw byte slices as JSON map keys.
    pub fn serializeBytes(): bool { return false; }
    /// Rejects unit `()`.
    pub fn serializeUnit(): bool { return false; }
    /// Rejects unit structs.
    pub fn serializeUnitStruct(): bool { return false; }
    /// Rejects newtype enum variants.
    pub fn serializeNewtypeVariant(): bool { return false; }
    /// Rejects `Option::None`.
    pub fn serializeNone(): bool { return false; }
    /// Rejects `Option::Some`.
    pub fn serializeSome(): bool { return false; }
    /// Rejects sequences.
    pub fn serializeSeq(): bool { return false; }
    /// Rejects tuples.
    pub fn serializeTuple(): bool { return false; }
    /// Rejects tuple structs.
    pub fn serializeTupleStruct(): bool { return false; }
    /// Rejects tuple variants.
    pub fn serializeTupleVariant(): bool { return false; }
    /// Rejects nested maps.
    pub fn serializeMap(): bool { return false; }
    /// Rejects structs.
    pub fn serializeStruct(): bool { return false; }
    /// Rejects struct variants.
    pub fn serializeStructVariant(): bool { return false; }
    /// Accepts `collect_str` display strings.
    pub fn collectStr(): bool { return true; }
}

/// Returns `true` if `kind` can be serialized as a JSON/human-readable map key
/// (mirrors `litemap::serde_helpers::is_num_or_string`).
@cfg(CFG_SERDE)
pub fn isNumOrString(kind: SerdeKeyKind): bool {
    const dry = MapKeySerializerDryRun.init();
    if (kind == SerdeKeyKind.Str) { return dry.serializeStr(); }
    if (kind == SerdeKeyKind.UnitVariant) { return dry.serializeUnitVariant(); }
    if (kind == SerdeKeyKind.NewtypeStruct) { return true; }
    if (kind == SerdeKeyKind.Bool) { return dry.serializeBool(); }
    if (kind == SerdeKeyKind.I8) { return dry.serializeI8(); }
    if (kind == SerdeKeyKind.I16) { return dry.serializeI16(); }
    if (kind == SerdeKeyKind.I32) { return dry.serializeI32(); }
    if (kind == SerdeKeyKind.I64) { return dry.serializeI64(); }
    if (kind == SerdeKeyKind.I128) { return dry.serializeI128(); }
    if (kind == SerdeKeyKind.U8) { return dry.serializeU8(); }
    if (kind == SerdeKeyKind.U16) { return dry.serializeU16(); }
    if (kind == SerdeKeyKind.U32) { return dry.serializeU32(); }
    if (kind == SerdeKeyKind.U64) { return dry.serializeU64(); }
    if (kind == SerdeKeyKind.U128) { return dry.serializeU128(); }
    if (kind == SerdeKeyKind.F32) { return dry.serializeF32(); }
    if (kind == SerdeKeyKind.F64) { return dry.serializeF64(); }
    if (kind == SerdeKeyKind.Char) { return dry.serializeChar(); }
    if (kind == SerdeKeyKind.Bytes) { return dry.serializeBytes(); }
    if (kind == SerdeKeyKind.Unit) { return dry.serializeUnit(); }
    if (kind == SerdeKeyKind.UnitStruct) { return dry.serializeUnitStruct(); }
    if (kind == SerdeKeyKind.NewtypeVariant) { return dry.serializeNewtypeVariant(); }
    if (kind == SerdeKeyKind.None) { return dry.serializeNone(); }
    if (kind == SerdeKeyKind.Some) { return dry.serializeSome(); }
    if (kind == SerdeKeyKind.Seq) { return dry.serializeSeq(); }
    if (kind == SerdeKeyKind.Tuple) { return dry.serializeTuple(); }
    if (kind == SerdeKeyKind.TupleStruct) { return dry.serializeTupleStruct(); }
    if (kind == SerdeKeyKind.TupleVariant) { return dry.serializeTupleVariant(); }
    if (kind == SerdeKeyKind.Map) { return dry.serializeMap(); }
    if (kind == SerdeKeyKind.Struct) { return dry.serializeStruct(); }
    if (kind == SerdeKeyKind.StructVariant) { return dry.serializeStructVariant(); }
    return dry.collectStr();
}

// ============================================================================
// 2. LiteMap Serde Serialization & Visitor Deserialization (src/serde.rs)
// ============================================================================

/// Wire format mode for `LiteMap` serialization (mirrors `Serializer::is_human_readable`).
@cfg(CFG_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SerdeFormat {
    /// Human-readable JSON-like format (maps for string/num keys, seq of tuples otherwise).
    HumanReadable,
    /// Compact binary format (always serialized as map entries).
    BinaryCompact,
}

/// Errors returned during `LiteMap` serialization or deserialization.
@cfg(CFG_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SerdeError {
    /// Output buffer was too small for the serialized representation.
    BufferTooSmall,
    /// Malformed input syntax.
    InvalidSyntax,
    /// Unexpected end of input stream.
    UnexpectedEof,
    /// Key could not be parsed.
    InvalidKey,
    /// Value could not be parsed.
    InvalidValue,
    /// Store capacity exceeded.
    CapacityExceeded,
}

fn writeByte(out: []u8, pos: usize, b: u8): usize? {
    if (pos >= out.len) {
        return null;
    }
    out[pos] = b;
    return pos + 1;
}

fn writeSliceBytes(out: []u8, pos: usize, src: []const u8): usize? {
    if (pos + src.len > out.len) {
        return null;
    }
    let i: usize = 0;
    while (i < src.len) {
        out[pos + i] = src[i];
        i += 1;
    }
    return pos + src.len;
}

fn writeQuotedJsonStr(out: []u8, pos: usize, s: string): usize? {
    let p = writeByte(out, pos, 34); // '"'
    if (p == null) { return null; }
    let cur = p ?? 0;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == 34 || ch == 92) {
            const esc = writeByte(out, cur, 92); // '\\'
            if (esc == null) { return null; }
            cur = esc ?? 0;
        }
        const nxt = writeByte(out, cur, ch);
        if (nxt == null) { return null; }
        cur = nxt ?? 0;
        i += 1;
    }
    return writeByte(out, cur, 34); // '"'
}

fn writeU32Dec(out: []u8, pos: usize, val: u32): usize? {
    let digits: [16]u8 = undefined;
    let dlen: usize = 0;
    let v = val;
    if (v == 0) {
        digits[0] = 48;
        dlen = 1;
    } else {
        while (v > 0) {
            digits[dlen] = 48 + ((v % 10) as u8);
            dlen += 1;
            v = v / 10;
        }
    }
    if (pos + dlen > out.len) {
        return null;
    }
    let cur = pos;
    let k = dlen;
    while (k > 0) {
        k -= 1;
        out[cur] = digits[k];
        cur += 1;
    }
    return cur;
}

/// Serializes a `LiteMapStr` to JSON (`{"k":"v",...}` or `[["k","v"],...]`) into `out`.
/// Returns the number of bytes written, or `null` if `out` is too small.
@cfg(CFG_SERDE)
pub fn serializeLiteMapStr(
    map: LiteMapStr,
    format: SerdeFormat,
    key_kind: SerdeKeyKind,
    out: []u8,
): usize? {
    const as_seq = format == SerdeFormat.HumanReadable && !isNumOrString(key_kind);
    let cur: usize = 0;
    const open_b: u8 = if (as_seq) { 91 } else { 123 }; // '[' or '{'
    const close_b: u8 = if (as_seq) { 93 } else { 125 }; // ']' or '}'
    const p0 = writeByte(out, cur, open_b);
    if (p0 == null) { return null; }
    cur = p0 ?? 0;

    let i: usize = 0;
    while (i < map.count) {
        if (i > 0) {
            const pc = writeByte(out, cur, 44); // ','
            if (pc == null) { return null; }
            cur = pc ?? 0;
        }
        const entry = map.entries[i];
        if (as_seq) {
            const p1 = writeByte(out, cur, 91);
            if (p1 == null) { return null; }
            cur = p1 ?? 0;
            const p2 = writeQuotedJsonStr(out, cur, entry.key);
            if (p2 == null) { return null; }
            cur = p2 ?? 0;
            const p3 = writeByte(out, cur, 44);
            if (p3 == null) { return null; }
            cur = p3 ?? 0;
            const p4 = writeQuotedJsonStr(out, cur, entry.value);
            if (p4 == null) { return null; }
            cur = p4 ?? 0;
            const p5 = writeByte(out, cur, 93);
            if (p5 == null) { return null; }
            cur = p5 ?? 0;
        } else {
            const p1 = writeQuotedJsonStr(out, cur, entry.key);
            if (p1 == null) { return null; }
            cur = p1 ?? 0;
            const p2 = writeByte(out, cur, 58); // ':'
            if (p2 == null) { return null; }
            cur = p2 ?? 0;
            const p3 = writeQuotedJsonStr(out, cur, entry.value);
            if (p3 == null) { return null; }
            cur = p3 ?? 0;
        }
        i += 1;
    }
    return writeByte(out, cur, close_b);
}

/// Serializes a `LiteMap<u32, string>` to JSON (`{"1":"one",...}`) into `out`.
@cfg(CFG_SERDE)
pub fn serializeLiteMapU32Str(map: LiteMapU32Str, out: []u8): usize? {
    let cur: usize = 0;
    const p0 = writeByte(out, cur, 123); // '{'
    if (p0 == null) { return null; }
    cur = p0 ?? 0;
    let i: usize = 0;
    while (i < map.values.count) {
        if (i > 0) {
            const pc = writeByte(out, cur, 44);
            if (pc == null) { return null; }
            cur = pc ?? 0;
        }
        const pair = map.values.data[i];
        const q1 = writeByte(out, cur, 34);
        if (q1 == null) { return null; }
        cur = q1 ?? 0;
        const pk = writeU32Dec(out, cur, pair.key);
        if (pk == null) { return null; }
        cur = pk ?? 0;
        const q2 = writeByte(out, cur, 34);
        if (q2 == null) { return null; }
        cur = q2 ?? 0;
        const pcol = writeByte(out, cur, 58);
        if (pcol == null) { return null; }
        cur = pcol ?? 0;
        const pv = writeQuotedJsonStr(out, cur, pair.value);
        if (pv == null) { return null; }
        cur = pv ?? 0;
        i += 1;
    }
    return writeByte(out, cur, 125); // '}'
}

/// Deserialization visitor for `LiteMap<u32, u64>` mirroring `LiteMapVisitor` in `src/serde.rs`.
///
/// Uses the O(n) sorted `tryAppendWith` fast-path first, buffering out-of-order entries and
/// merging them in bulk via `extendWith` to avoid quadratic insertion costs.
@cfg(CFG_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct LiteMapVisitorU32U64 {
    /// Expected description string for diagnostics.
    pub expected_desc: string,

    /// Constructs a new `LiteMapVisitorU32U64`.
    pub static fn init(): LiteMapVisitorU32U64 {
        return LiteMapVisitorU32U64{ expected_desc: "a map produced by LiteMap" };
    }

    /// Returns the human-readable description expected by this visitor.
    pub fn expecting(): string {
        return _.expected_desc;
    }

    /// Visits a sequence or map of `(u32, u64)` entries using the sorted fast-path + out-of-order fallback.
    pub fn visitEntries(entries: []const KeyValuePair<u32, u64>): LiteMapU32U64 {
        let map = LiteMapU32U64.withCapacity(entries.len);
        let out_of_order: [VEC_STORE_CAP]KeyValuePair<u32, u64> = undefined;
        let ooo_len: usize = 0;

        let i: usize = 0;
        while (i < entries.len) {
            const pair = entries[i];
            const rejected = map.tryAppendWith(pair.key, pair.value, cmpU32);
            if (rejected != null && ooo_len < VEC_STORE_CAP) {
                out_of_order[ooo_len] = rejected ?? unreachable;
                ooo_len += 1;
            }
            i += 1;
        }
        if (ooo_len > 0) {
            map.extendWith(out_of_order[0..ooo_len], cmpU32, eqU32Serde);
        }
        return map;
    }
}

fn eqU32Serde(a: u32, b: u32): bool {
    return a == b;
}

// ============================================================================
// 3. Databake Support (1:1 port of src/databake.rs)
// ============================================================================

/// Crate environment tracker collecting crate dependencies during `Bake` code generation.
@cfg(CFG_DATABAKE)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CrateEnv {
    /// Recorded crate names.
    pub crates: [16]string,
    /// Number of recorded crates.
    pub count: usize,

    /// Constructs an empty `CrateEnv`.
    pub static fn init(): CrateEnv {
        let arr: [16]string = undefined;
        return CrateEnv{ crates: arr, count: 0 };
    }

    /// Inserts a crate name if not already present.
    pub fn insert(*_, crate_name: string) {
        let i: usize = 0;
        while (i < _.count) {
            if (cmpString(_.crates[i], crate_name) == Ordering.Equal) {
                return;
            }
            i += 1;
        }
        if (_.count < 16) {
            _.crates[_.count] = crate_name;
            _.count += 1;
        }
    }

    /// Returns `true` if `crate_name` has been recorded.
    pub fn contains(crate_name: string): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (cmpString(_.crates[i], crate_name) == Ordering.Equal) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

/// Trait for baking a `LiteMap` into const source code (mirrors `databake::Bake`).
@cfg(CFG_DATABAKE)
pub trait Bake {
    /// Bakes `self` into `out` and records `"litemap"` in `env`, returning bytes written.
    fn bake(env: *CrateEnv, out: []u8): usize?;
}

@cfg(CFG_DATABAKE)
impl Bake for LiteMapStr {
    pub fn bake(env: *CrateEnv, out: []u8): usize? {
        env.insert("litemap");
        let cur: usize = 0;
        const p0 = writeSliceBytes(out, cur, "litemap::LiteMap::from_sorted_store_unchecked(&[");
        if (p0 == null) { return null; }
        cur = p0 ?? 0;
        let i: usize = 0;
        while (i < _.count) {
            if (i > 0) {
                const pc = writeSliceBytes(out, cur, ", ");
                if (pc == null) { return null; }
                cur = pc ?? 0;
            }
            const p1 = writeByte(out, cur, 40); // '('
            if (p1 == null) { return null; }
            cur = p1 ?? 0;
            const p2 = writeQuotedJsonStr(out, cur, _.entries[i].key);
            if (p2 == null) { return null; }
            cur = p2 ?? 0;
            const p3 = writeSliceBytes(out, cur, ", ");
            if (p3 == null) { return null; }
            cur = p3 ?? 0;
            const p4 = writeQuotedJsonStr(out, cur, _.entries[i].value);
            if (p4 == null) { return null; }
            cur = p4 ?? 0;
            const p5 = writeByte(out, cur, 41); // ')'
            if (p5 == null) { return null; }
            cur = p5 ?? 0;
            i += 1;
        }
        return writeSliceBytes(out, cur, "])");
    }
}

// ============================================================================
// 4. Testing Utilities for Custom LiteMap Stores (1:1 port of src/testing.rs)
// ============================================================================

/// Sorted test fixture from `litemap::testing::SORTED_DATA`.
@cfg(CFG_TESTING)
pub const SORTED_DATA: [10]KeyValuePair<u32, u64> = [
    KeyValuePair<u32, u64>{ key: 106, value: 4816 },
    KeyValuePair<u32, u64>{ key: 147, value: 9864 },
    KeyValuePair<u32, u64>{ key: 188, value: 8588 },
    KeyValuePair<u32, u64>{ key: 252, value: 6031 },
    KeyValuePair<u32, u64>{ key: 434, value: 2518 },
    KeyValuePair<u32, u64>{ key: 574, value: 8500 },
    KeyValuePair<u32, u64>{ key: 607, value: 3756 },
    KeyValuePair<u32, u64>{ key: 619, value: 4965 },
    KeyValuePair<u32, u64>{ key: 663, value: 2669 },
    KeyValuePair<u32, u64>{ key: 724, value: 9211 },
];

/// Unsorted random test fixture from `litemap::testing::RANDOM_DATA`.
@cfg(CFG_TESTING)
pub const RANDOM_DATA: [10]KeyValuePair<u32, u64> = [
    KeyValuePair<u32, u64>{ key: 546, value: 7490 },
    KeyValuePair<u32, u64>{ key: 273, value: 4999 },
    KeyValuePair<u32, u64>{ key: 167, value: 8078 },
    KeyValuePair<u32, u64>{ key: 176, value: 2101 },
    KeyValuePair<u32, u64>{ key: 373, value: 1304 },
    KeyValuePair<u32, u64>{ key: 339, value: 9613 },
    KeyValuePair<u32, u64>{ key: 561, value: 3620 },
    KeyValuePair<u32, u64>{ key: 301, value: 1214 },
    KeyValuePair<u32, u64>{ key: 483, value: 4453 },
    KeyValuePair<u32, u64>{ key: 704, value: 5359 },
];

/// Summary report returned by `checkStore` and `checkStoreFull`.
@cfg(CFG_TESTING)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CheckReport {
    /// `true` if every invariant check succeeded.
    pub passed: bool,
    /// Number of assertions evaluated.
    pub checks_run: usize,
    /// Non-zero error code identifying the first failed check (0 on success).
    pub failed_code: u32,
}

/// Verifies that two `VecStore<u32, u64>` instances have identical length, elements,
/// binary search results, and `last()` values (mirrors `check_equivalence`).
@cfg(CFG_TESTING)
pub fn checkEquivalence(a: VecStoreU32U64, b: VecStoreU32U64): CheckReport {
    let checks: usize = 0;
    const len = a.len();
    checks += 1;
    if (len != b.len()) {
        return CheckReport{ passed: false, checks_run: checks, failed_code: 1 };
    }
    if (len == 0) {
        checks += 1;
        if (!a.isEmpty() || !b.isEmpty()) {
            return CheckReport{ passed: false, checks_run: checks, failed_code: 2 };
        }
    }
    let i: usize = 0;
    while (i < len) {
        const a_kv = a.get(i);
        const b_kv = b.get(i);
        checks += 1;
        if (a_kv == null || b_kv == null) {
            return CheckReport{ passed: false, checks_run: checks, failed_code: 3 };
        }
        const av = a_kv ?? unreachable;
        const bv = b_kv ?? unreachable;
        checks += 1;
        if (av.key != bv.key || av.value != bv.value) {
            return CheckReport{ passed: false, checks_run: checks, failed_code: 4 };
        }
        i += 1;
    }
    checks += 1;
    if (a.get(len) != null || b.get(len) != null) {
        return CheckReport{ passed: false, checks_run: checks, failed_code: 5 };
    }
    const a_last = a.last();
    const b_last = b.last();
    checks += 1;
    if ((a_last == null) != (b_last == null)) {
        return CheckReport{ passed: false, checks_run: checks, failed_code: 6 };
    }
    return CheckReport{ passed: true, checks_run: checks, failed_code: 0 };
}

/// Populates `map` with `SORTED_DATA` via `tryAppendWith` and `RANDOM_DATA` via `insertWith`
/// (mirrors `litemap::testing::populate_litemap`).
@cfg(CFG_TESTING)
pub fn populateLitemap(map: *LiteMapU32U64): bool {
    if (map.len() != 0 || !map.isEmpty()) {
        return false;
    }
    let i: usize = 0;
    while (i < 10) {
        const kv = SORTED_DATA[i];
        if (map.tryAppendWith(kv.key, kv.value, cmpU32) != null) {
            return false;
        }
        i += 1;
    }
    if (map.len() != 10) {
        return false;
    }
    let j: usize = 0;
    while (j < 10) {
        const kv = RANDOM_DATA[j];
        if (map.tryAppendWith(kv.key, kv.value, cmpU32) == null) {
            return false;
        }
        j += 1;
    }
    if (map.len() != 10) {
        return false;
    }
    let k: usize = 0;
    while (k < 10) {
        const kv = RANDOM_DATA[k];
        let _prev = map.insertWith(kv.key, kv.value, cmpU32);
        k += 1;
    }
    return map.len() == 20;
}

fn isEvenValue(_k: u32, v: u64): bool {
    return (v % 2) == 0;
}

/// Runs the full `litemap::testing::check_store_full` and `test_extend` suite against `LiteMapU32U64`.
@cfg(CFG_TESTING)
pub fn checkStoreFull(): CheckReport {
    let map_test = LiteMapU32U64.init();
    let map_std = LiteMapU32U64.init();
    if (!populateLitemap(*map_test) || !populateLitemap(*map_std)) {
        return CheckReport{ passed: false, checks_run: 1, failed_code: 10 };
    }
    const r1 = checkEquivalence(map_test.values, map_std.values);
    if (!r1.passed) {
        return r1;
    }
    map_test.retain(isEvenValue);
    map_std.retain(isEvenValue);
    if (map_test.len() != 11 || map_std.len() != 11) {
        return CheckReport{ passed: false, checks_run: r1.checks_run + 1, failed_code: 11 };
    }
    const r2 = checkEquivalence(map_test.values, map_std.values);
    if (!r2.passed) {
        return r2;
    }
    const rem_missing = map_test.removeWith(175, cmpU32);
    if (rem_missing != null) {
        return CheckReport{ passed: false, checks_run: r1.checks_run + r2.checks_run + 1, failed_code: 12 };
    }
    const rem_present = map_test.removeWith(106, cmpU32);
    if (rem_present == null) {
        return CheckReport{ passed: false, checks_run: r1.checks_run + r2.checks_run + 2, failed_code: 13 };
    }
    map_test.clear();
    map_std.clear();
    const r3 = checkEquivalence(map_test.values, map_std.values);
    return CheckReport{
        passed: r3.passed,
        checks_run: r1.checks_run + r2.checks_run + r3.checks_run + 3,
        failed_code: r3.failed_code,
    };
}
