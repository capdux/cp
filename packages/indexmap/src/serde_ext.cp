// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Serialization, binary encoding, streaming values, and fuzz-generator extensions
// ported 1:1 from Rust `indexmap-2.14.2/src/serde.rs`, `src/map/serde_seq.rs`,
// `src/borsh.rs`, `src/sval.rs`, and `src/arbitrary.rs`.

import { Vec } from "cap:collections";
import {
    Bucket,
    BuildHasherDefault,
    KeyValuePair,
    RandomState,
    eqI64,
    eqString,
    eqU64,
} from "./util.cp";
import {
    IndexMap,
    randomHashI64,
    randomHashString,
    randomHashU64,
} from "./map.cp";
import { IndexSet } from "./set.cp";

/// Compile-time feature gate mirroring Cargo `serde` feature.
const FEATURE_SERDE: bool = true;
/// Compile-time feature gate mirroring Cargo `borsh` feature.
const FEATURE_BORSH: bool = true;
/// Compile-time feature gate mirroring Cargo `sval` feature.
const FEATURE_SVAL: bool = true;
/// Compile-time feature gate mirroring Cargo `arbitrary` feature.
const FEATURE_ARBITRARY: bool = true;

// ============================================================================
// 1. Serde Wire Format & `map::serde_seq` (mirroring `src/serde.rs` & `src/map/serde_seq.rs`)
// ============================================================================

/// Error returned during Serde / Borsh deserialization.
@cfg(FEATURE_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SerdeErrorKind {
    /// Input stream ended before expected bytes were read.
    UnexpectedEof,
    /// Encountered malformed syntax or tag byte.
    InvalidSyntax,
    /// Declared collection length exceeded safety cap.
    LengthOverflow,
    /// Invalid UTF-8 or escape sequence in string.
    InvalidString,
}

/// Deserialization error carrying kind and byte offset.
@cfg(FEATURE_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SerdeError {
    /// Error category.
    pub kind: SerdeErrorKind,
    /// Byte offset where the error occurred.
    pub offset: usize,

    /// Construct a `SerdeError`.
    pub static fn new(kind: SerdeErrorKind, offset: usize): SerdeError {
        return SerdeError{ kind: kind, offset: offset };
    }
}

/// Result of deserializing an `IndexMap` or `IndexSet`.
@cfg(FEATURE_SERDE)
@[Clone, Debug]
pub struct SerdeResult<T> {
    /// Decoded value when `err == null`.
    pub value: T?,
    /// Error when deserialization failed.
    pub err: SerdeError?,

    /// Construct a successful `SerdeResult<T>`.
    pub static fn ok(v: T): SerdeResult<T> {
        return SerdeResult<T>{ value: v, err: null };
    }

    /// Construct an error `SerdeResult<T>`.
    pub static fn fromErr(e: SerdeError): SerdeResult<T> {
        return SerdeResult<T>{ value: null, err: e };
    }

    /// Return `true` if deserialization succeeded.
    pub fn isOk(): bool {
        return _.err == null;
    }
}

/// Structured event emitted by Serde/Sval serializers for maps and sequences.
@cfg(FEATURE_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SerdeEventKind {
    /// Start of a map `{ ... }` with known length.
    MapStart,
    /// End of a map.
    MapEnd,
    /// Start of a sequence `[ ... ]` with known length (used by `IndexSet` and `serde_seq`).
    SeqStart,
    /// End of a sequence.
    SeqEnd,
    /// Start of a 2-tuple `(key, value)` inside `serde_seq`.
    TupleStart,
    /// End of a 2-tuple.
    TupleEnd,
    /// Unsigned 64-bit integer value.
    U64Val,
    /// Signed 64-bit integer value.
    I64Val,
    /// UTF-8 string value.
    StrVal,
}

/// Single serialization event record for deterministic, allocation-friendly Serde/Sval testing.
@cfg(FEATURE_SERDE)
@[Clone, Debug]
pub struct SerdeEvent {
    /// Event kind.
    pub kind: SerdeEventKind,
    /// Length hint or integer payload (`u64`).
    pub u64_val: u64,
    /// Signed integer payload (`i64`).
    pub i64_val: i64,
    /// String payload (for `StrVal`).
    pub str_val: string,

    /// Construct a map-start event with `count` entries.
    pub static fn mapStart(count: usize): SerdeEvent {
        return SerdeEvent{ kind: SerdeEventKind.MapStart, u64_val: count as u64, i64_val: 0, str_val: "" };
    }

    /// Construct a map-end event.
    pub static fn mapEnd(): SerdeEvent {
        return SerdeEvent{ kind: SerdeEventKind.MapEnd, u64_val: 0, i64_val: 0, str_val: "" };
    }

    /// Construct a sequence-start event with `count` elements.
    pub static fn seqStart(count: usize): SerdeEvent {
        return SerdeEvent{ kind: SerdeEventKind.SeqStart, u64_val: count as u64, i64_val: 0, str_val: "" };
    }

    /// Construct a sequence-end event.
    pub static fn seqEnd(): SerdeEvent {
        return SerdeEvent{ kind: SerdeEventKind.SeqEnd, u64_val: 0, i64_val: 0, str_val: "" };
    }

    /// Construct a tuple-start event with `arity`.
    pub static fn tupleStart(arity: usize): SerdeEvent {
        return SerdeEvent{ kind: SerdeEventKind.TupleStart, u64_val: arity as u64, i64_val: 0, str_val: "" };
    }

    /// Construct a tuple-end event.
    pub static fn tupleEnd(): SerdeEvent {
        return SerdeEvent{ kind: SerdeEventKind.TupleEnd, u64_val: 0, i64_val: 0, str_val: "" };
    }

    /// Construct a `u64` scalar event.
    pub static fn fromU64(v: u64): SerdeEvent {
        return SerdeEvent{ kind: SerdeEventKind.U64Val, u64_val: v, i64_val: 0, str_val: "" };
    }

    /// Construct an `i64` scalar event.
    pub static fn fromI64(v: i64): SerdeEvent {
        return SerdeEvent{ kind: SerdeEventKind.I64Val, u64_val: 0, i64_val: v, str_val: "" };
    }

    /// Construct a `string` scalar event.
    pub static fn fromStr(s: string): SerdeEvent {
        return SerdeEvent{ kind: SerdeEventKind.StrVal, u64_val: 0, i64_val: 0, str_val: s };
    }
}

/// Serialize an `IndexMap<u64, i64, S>` into a Serde map event stream
/// (mirrors `Serialize for IndexMap` in `src/serde.rs`).
@cfg(FEATURE_SERDE)
pub fn serdeSerializeMapU64<S>(map: IndexMap<u64, i64, S>): Vec<SerdeEvent> {
    let out = Vec<SerdeEvent>.withCapacity(map.len() * 2 + 2);
    out.push(SerdeEvent.mapStart(map.len()));
    let i: usize = 0;
    let n = map.len();
    while (i < n) {
        let b = map.core.entries.get(i);
        out.push(SerdeEvent.fromU64(b.key));
        out.push(SerdeEvent.fromI64(b.value));
        i += 1;
    }
    out.push(SerdeEvent.mapEnd());
    return out;
}

/// Serialize an `IndexMap<string, i64, S>` into a Serde map event stream.
@cfg(FEATURE_SERDE)
pub fn serdeSerializeMapStr<S>(map: IndexMap<string, i64, S>): Vec<SerdeEvent> {
    let out = Vec<SerdeEvent>.withCapacity(map.len() * 2 + 2);
    out.push(SerdeEvent.mapStart(map.len()));
    let i: usize = 0;
    let n = map.len();
    while (i < n) {
        let b = map.core.entries.get(i);
        out.push(SerdeEvent.fromStr(b.key));
        out.push(SerdeEvent.fromI64(b.value));
        i += 1;
    }
    out.push(SerdeEvent.mapEnd());
    return out;
}

/// Serialize an `IndexMap<u64, i64, S>` as an ordered sequence of `(K, V)` 2-tuples
/// (mirrors `indexmap::map::serde_seq::serialize` in `src/map/serde_seq.rs`).
@cfg(FEATURE_SERDE)
pub fn serdeSeqSerializeMapU64<S>(map: IndexMap<u64, i64, S>): Vec<SerdeEvent> {
    let out = Vec<SerdeEvent>.withCapacity(map.len() * 4 + 2);
    out.push(SerdeEvent.seqStart(map.len()));
    let i: usize = 0;
    let n = map.len();
    while (i < n) {
        let b = map.core.entries.get(i);
        out.push(SerdeEvent.tupleStart(2));
        out.push(SerdeEvent.fromU64(b.key));
        out.push(SerdeEvent.fromI64(b.value));
        out.push(SerdeEvent.tupleEnd());
        i += 1;
    }
    out.push(SerdeEvent.seqEnd());
    return out;
}

/// Deserialize an `IndexMap<u64, i64, RandomState>` from a Serde map event stream
/// (mirrors `Deserialize for IndexMap` in `src/serde.rs`).
@cfg(FEATURE_SERDE)
pub fn serdeDeserializeMapU64(events: []const SerdeEvent): SerdeResult<IndexMap<u64, i64, RandomState> > {
    if (events.len < 2 || events[0].kind != SerdeEventKind.MapStart) {
        return SerdeResult<IndexMap<u64, i64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.InvalidSyntax, 0));
    }
    let hint = events[0].u64_val as usize;
    let map = IndexMap<u64, i64, RandomState>.withCapacityAndHasher(hint, RandomState.new(), randomHashU64, eqU64);
    let pos: usize = 1;
    while (pos < events.len) {
        if (events[pos].kind == SerdeEventKind.MapEnd) {
            return SerdeResult<IndexMap<u64, i64, RandomState> >.ok(map);
        }
        if (pos + 1 >= events.len) {
            return SerdeResult<IndexMap<u64, i64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.UnexpectedEof, pos));
        }
        if (events[pos].kind != SerdeEventKind.U64Val || events[pos + 1].kind != SerdeEventKind.I64Val) {
            return SerdeResult<IndexMap<u64, i64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.InvalidSyntax, pos));
        }
        * = map.insert(events[pos].u64_val, events[pos + 1].i64_val);
        pos += 2;
    }
    return SerdeResult<IndexMap<u64, i64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.UnexpectedEof, pos));
}

/// Deserialize an `IndexMap<u64, i64, RandomState>` from an ordered `serde_seq` event stream
/// (mirrors `indexmap::map::serde_seq::deserialize` in `src/map/serde_seq.rs`).
@cfg(FEATURE_SERDE)
pub fn serdeSeqDeserializeMapU64(events: []const SerdeEvent): SerdeResult<IndexMap<u64, i64, RandomState> > {
    if (events.len < 2 || events[0].kind != SerdeEventKind.SeqStart) {
        return SerdeResult<IndexMap<u64, i64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.InvalidSyntax, 0));
    }
    let hint = events[0].u64_val as usize;
    let map = IndexMap<u64, i64, RandomState>.withCapacityAndHasher(hint, RandomState.new(), randomHashU64, eqU64);
    let pos: usize = 1;
    while (pos < events.len) {
        if (events[pos].kind == SerdeEventKind.SeqEnd) {
            return SerdeResult<IndexMap<u64, i64, RandomState> >.ok(map);
        }
        if (pos + 3 >= events.len) {
            return SerdeResult<IndexMap<u64, i64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.UnexpectedEof, pos));
        }
        if (
            events[pos].kind != SerdeEventKind.TupleStart ||
            events[pos + 1].kind != SerdeEventKind.U64Val ||
            events[pos + 2].kind != SerdeEventKind.I64Val ||
            events[pos + 3].kind != SerdeEventKind.TupleEnd
        ) {
            return SerdeResult<IndexMap<u64, i64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.InvalidSyntax, pos));
        }
        * = map.insert(events[pos + 1].u64_val, events[pos + 2].i64_val);
        pos += 4;
    }
    return SerdeResult<IndexMap<u64, i64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.UnexpectedEof, pos));
}

/// Serialize an `IndexSet<u64, S>` into a Serde sequence event stream
/// (mirrors `Serialize for IndexSet` in `src/serde.rs`).
@cfg(FEATURE_SERDE)
pub fn serdeSerializeSetU64<S>(set: IndexSet<u64, S>): Vec<SerdeEvent> {
    let out = Vec<SerdeEvent>.withCapacity(set.len() + 2);
    out.push(SerdeEvent.seqStart(set.len()));
    let i: usize = 0;
    let n = set.len();
    while (i < n) {
        out.push(SerdeEvent.fromU64(set.map.core.entries.get(i).key));
        i += 1;
    }
    out.push(SerdeEvent.seqEnd());
    return out;
}

/// Deserialize an `IndexSet<u64, RandomState>` from a Serde sequence event stream
/// (mirrors `Deserialize for IndexSet` in `src/serde.rs`).
@cfg(FEATURE_SERDE)
pub fn serdeDeserializeSetU64(events: []const SerdeEvent): SerdeResult<IndexSet<u64, RandomState> > {
    if (events.len < 2 || events[0].kind != SerdeEventKind.SeqStart) {
        return SerdeResult<IndexSet<u64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.InvalidSyntax, 0));
    }
    let hint = events[0].u64_val as usize;
    let set = IndexSet<u64, RandomState>.withCapacityAndHasher(hint, RandomState.new(), randomHashU64, eqU64);
    let pos: usize = 1;
    while (pos < events.len) {
        if (events[pos].kind == SerdeEventKind.SeqEnd) {
            return SerdeResult<IndexSet<u64, RandomState> >.ok(set);
        }
        if (events[pos].kind != SerdeEventKind.U64Val) {
            return SerdeResult<IndexSet<u64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.InvalidSyntax, pos));
        }
        * = set.insert(events[pos].u64_val);
        pos += 1;
    }
    return SerdeResult<IndexSet<u64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.UnexpectedEof, pos));
}

// ============================================================================
// 2. Borsh Binary Wire Encoding (mirroring `src/borsh.rs`)
// ============================================================================

/// Write a little-endian `u32` into `out`.
@cfg(FEATURE_BORSH)
pub fn borshWriteU32(out: *Vec<u8>, v: u32) {
    out.push((v & 0xFF) as u8);
    out.push(((v >> 8) & 0xFF) as u8);
    out.push(((v >> 16) & 0xFF) as u8);
    out.push(((v >> 24) & 0xFF) as u8);
}

/// Write a little-endian `u64` into `out`.
@cfg(FEATURE_BORSH)
pub fn borshWriteU64(out: *Vec<u8>, v: u64) {
    let i: u64 = 0;
    let cur = v;
    while (i < 8) {
        out.push((cur & 0xFF) as u8);
        cur = cur >> 8;
        i += 1;
    }
}

/// Read a little-endian `u32` from `data` at `*pos`.
@cfg(FEATURE_BORSH)
pub fn borshReadU32(data: []const u8, pos: *usize): u32? {
    if (pos.* + 4 > data.len) {
        return null;
    }
    let p = pos.*;
    let v: u32 = (data[p] as u32) |
        ((data[p + 1] as u32) << 8) |
        ((data[p + 2] as u32) << 16) |
        ((data[p + 3] as u32) << 24);
    pos.* = p + 4;
    return v;
}

/// Read a little-endian `u64` from `data` at `*pos`.
@cfg(FEATURE_BORSH)
pub fn borshReadU64(data: []const u8, pos: *usize): u64? {
    if (pos.* + 8 > data.len) {
        return null;
    }
    let p = pos.*;
    let v: u64 = 0;
    let i: usize = 0;
    while (i < 8) {
        v = v | ((data[p + i] as u64) << ((i * 8) as u6));
        i += 1;
    }
    pos.* = p + 8;
    return v;
}

/// Borsh-serialize an `IndexMap<u64, i64, S>` (`u32` count + `(u64, i64)` pairs in order)
/// (mirrors `BorshSerialize for IndexMap` in `src/borsh.rs`).
@cfg(FEATURE_BORSH)
pub fn borshSerializeMapU64<S>(map: IndexMap<u64, i64, S>): Vec<u8> {
    let out = Vec<u8>.withCapacity(4 + map.len() * 16);
    borshWriteU32(*out, map.len() as u32);
    let i: usize = 0;
    let n = map.len();
    while (i < n) {
        let b = map.core.entries.get(i);
        borshWriteU64(*out, b.key);
        borshWriteU64(*out, b.value as u64);
        i += 1;
    }
    return out;
}

/// Borsh-deserialize an `IndexMap<u64, i64, RandomState>`
/// (mirrors `BorshDeserialize for IndexMap` in `src/borsh.rs`).
@cfg(FEATURE_BORSH)
pub fn borshDeserializeMapU64(data: []const u8): SerdeResult<IndexMap<u64, i64, RandomState> > {
    let pos: usize = 0;
    let count_opt = borshReadU32(data, *pos);
    if (count_opt == null) {
        return SerdeResult<IndexMap<u64, i64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.UnexpectedEof, 0));
    }
    let count: usize = (count_opt ?? 0) as usize;
    let map = IndexMap<u64, i64, RandomState>.withCapacityAndHasher(count, RandomState.new(), randomHashU64, eqU64);
    let i: usize = 0;
    while (i < count) {
        let k_opt = borshReadU64(data, *pos);
        if (k_opt == null) {
            return SerdeResult<IndexMap<u64, i64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.UnexpectedEof, pos));
        }
        let v_opt = borshReadU64(data, *pos);
        if (v_opt == null) {
            return SerdeResult<IndexMap<u64, i64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.UnexpectedEof, pos));
        }
        * = map.insert(k_opt ?? 0, (v_opt ?? 0) as i64);
        i += 1;
    }
    return SerdeResult<IndexMap<u64, i64, RandomState> >.ok(map);
}

/// Borsh-serialize an `IndexSet<u64, S>` (`u32` count + `u64` values in order)
/// (mirrors `BorshSerialize for IndexSet` in `src/borsh.rs`).
@cfg(FEATURE_BORSH)
pub fn borshSerializeSetU64<S>(set: IndexSet<u64, S>): Vec<u8> {
    let out = Vec<u8>.withCapacity(4 + set.len() * 8);
    borshWriteU32(*out, set.len() as u32);
    let i: usize = 0;
    let n = set.len();
    while (i < n) {
        borshWriteU64(*out, set.map.core.entries.get(i).key);
        i += 1;
    }
    return out;
}

/// Borsh-deserialize an `IndexSet<u64, RandomState>`
/// (mirrors `BorshDeserialize for IndexSet` in `src/borsh.rs`).
@cfg(FEATURE_BORSH)
pub fn borshDeserializeSetU64(data: []const u8): SerdeResult<IndexSet<u64, RandomState> > {
    let pos: usize = 0;
    let count_opt = borshReadU32(data, *pos);
    if (count_opt == null) {
        return SerdeResult<IndexSet<u64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.UnexpectedEof, 0));
    }
    let count: usize = (count_opt ?? 0) as usize;
    let set = IndexSet<u64, RandomState>.withCapacityAndHasher(count, RandomState.new(), randomHashU64, eqU64);
    let i: usize = 0;
    while (i < count) {
        let v_opt = borshReadU64(data, *pos);
        if (v_opt == null) {
            return SerdeResult<IndexSet<u64, RandomState> >.fromErr(SerdeError.new(SerdeErrorKind.UnexpectedEof, pos));
        }
        * = set.insert(v_opt ?? 0);
        i += 1;
    }
    return SerdeResult<IndexSet<u64, RandomState> >.ok(set);
}

// ============================================================================
// 3. Sval Streaming Values (mirroring `src/sval.rs`)
// ============================================================================

/// Stream an `IndexMap<u64, i64, S>` to an event sink (mirrors `sval::Value for IndexMap`).
@cfg(FEATURE_SVAL)
pub fn svalStreamMapU64<S>(map: IndexMap<u64, i64, S>, emit: fn(SerdeEvent)) {
    emit(SerdeEvent.mapStart(map.len()));
    let i: usize = 0;
    let n = map.len();
    while (i < n) {
        let b = map.core.entries.get(i);
        emit(SerdeEvent.fromU64(b.key));
        emit(SerdeEvent.fromI64(b.value));
        i += 1;
    }
    emit(SerdeEvent.mapEnd());
}

/// Stream an `IndexSet<u64, S>` to an event sink (mirrors `sval::Value for IndexSet`).
@cfg(FEATURE_SVAL)
pub fn svalStreamSetU64<S>(set: IndexSet<u64, S>, emit: fn(SerdeEvent)) {
    emit(SerdeEvent.seqStart(set.len()));
    let i: usize = 0;
    let n = set.len();
    while (i < n) {
        emit(SerdeEvent.fromU64(set.map.core.entries.get(i).key));
        i += 1;
    }
    emit(SerdeEvent.seqEnd());
}

// ============================================================================
// 4. Arbitrary / Quickcheck Generators (mirroring `src/arbitrary.rs`)
// ============================================================================

/// Byte-buffer entropy source mirroring `arbitrary::Unstructured`.
@cfg(FEATURE_ARBITRARY)
@[Clone, Debug]
pub struct Unstructured {
    /// Raw fuzz input bytes.
    pub data: []const u8,
    /// Current read cursor.
    pub pos: usize,

    /// Create an `Unstructured` view over `data`.
    pub static fn new(data: []const u8): Unstructured {
        return Unstructured{ data: data, pos: 0 };
    }

    /// Return the number of unread bytes remaining.
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        return _.data.len - _.pos;
    }

    /// Read a `u8` from the entropy buffer, or `null` if exhausted.
    pub fn nextU8(*_): u8? {
        if (_.pos >= _.data.len) {
            return null;
        }
        let b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    /// Read a `u64` from the entropy buffer (little-endian), or `null` if `< 8` bytes remain.
    pub fn nextU64(*_): u64? {
        if (_.pos + 8 > _.data.len) {
            return null;
        }
        let v: u64 = 0;
        let i: usize = 0;
        while (i < 8) {
            v = v | ((_.data[_.pos + i] as u64) << ((i * 8) as u6));
            i += 1;
        }
        _.pos += 8;
        return v;
    }
}

/// Generate an arbitrary `IndexMap<u64, i64, RandomState>` from `Unstructured` bytes
/// (mirrors `arbitrary::Arbitrary for IndexMap` in `src/arbitrary.rs`).
@cfg(FEATURE_ARBITRARY)
pub fn arbitraryIndexMapU64(u: *Unstructured): IndexMap<u64, i64, RandomState> {
    let map = IndexMap<u64, i64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    while (u.remaining() >= 17) {
        let flag = u.nextU8() ?? 0;
        if ((flag & 1) == 0) {
            break;
        }
        let k = u.nextU64() ?? 0;
        let v = (u.nextU64() ?? 0) as i64;
        * = map.insert(k, v);
    }
    return map;
}

/// Generate an arbitrary `IndexSet<u64, RandomState>` from `Unstructured` bytes
/// (mirrors `arbitrary::Arbitrary for IndexSet` in `src/arbitrary.rs`).
@cfg(FEATURE_ARBITRARY)
pub fn arbitraryIndexSetU64(u: *Unstructured): IndexSet<u64, RandomState> {
    let set = IndexSet<u64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    while (u.remaining() >= 9) {
        let flag = u.nextU8() ?? 0;
        if ((flag & 1) == 0) {
            break;
        }
        let v = u.nextU64() ?? 0;
        * = set.insert(v);
    }
    return set;
}
