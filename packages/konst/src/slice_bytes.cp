// konst/src/slice_bytes.cp — Byte-slice chunks, windows, split, split_off, subslice search, and CStr.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/slice/slice_iter_methods.rs`, `src/slice/slice_split_off.rs`, `src/ffi/cstr.rs`).

import { Vec } from "cap:collections";
import { Ordering, eqBytes, cmpBytes } from "./ordering.cp";

pub fn findSubslice(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) {
        return 0;
    }
    if (needle.len > haystack.len) {
        return null;
    }
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (eqBytes(haystack[i .. i + needle.len], needle)) {
            return i;
        }
        i += 1;
    }
    return null;
}

pub fn rfindSubslice(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) {
        return haystack.len;
    }
    if (needle.len > haystack.len) {
        return null;
    }
    let i = haystack.len - needle.len + 1;
    while (i > 0) {
        i -= 1;
        if (eqBytes(haystack[i .. i + needle.len], needle)) {
            return i;
        }
    }
    return null;
}

pub struct BytesChunks {
    rem: []const u8 = "";
    chunk_size: usize = 1;

    pub static fn new(data: []const u8, chunk_size: usize): BytesChunks {
        return BytesChunks{
            rem: data,
            chunk_size: if (chunk_size == 0) 1 else chunk_size,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.rem.len == 0) {
            return null;
        }
        const n = if (_.chunk_size < _.rem.len) _.chunk_size else _.rem.len;
        const out = _.rem[0 .. n];
        _.rem = _.rem[n .. _.rem.len];
        return out;
    }

    pub fn nextBack(*_): ([]const u8)? {
        if (_.rem.len == 0) {
            return null;
        }
        const rem_mod = _.rem.len % _.chunk_size;
        const n = if (rem_mod == 0) _.chunk_size else rem_mod;
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
}

pub struct BytesChunksExact {
    rem: []const u8 = "";
    remainder_slice: []const u8 = "";
    chunk_size: usize = 1;

    pub static fn new(data: []const u8, chunk_size: usize): BytesChunksExact {
        const cs = if (chunk_size == 0) 1 else chunk_size;
        const exact_len = (data.len / cs) * cs;
        return BytesChunksExact{
            rem: data[0 .. exact_len],
            remainder_slice: data[exact_len .. data.len],
            chunk_size: cs,
        };
    }

    pub fn remainder(): []const u8 {
        return _.remainder_slice;
    }

    pub fn next(*_): ([]const u8)? {
        if (_.rem.len < _.chunk_size) {
            return null;
        }
        const out = _.rem[0 .. _.chunk_size];
        _.rem = _.rem[_.chunk_size .. _.rem.len];
        return out;
    }

    pub fn nextBack(*_): ([]const u8)? {
        if (_.rem.len < _.chunk_size) {
            return null;
        }
        const out = _.rem[_.rem.len - _.chunk_size .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - _.chunk_size];
        return out;
    }
}

pub struct BytesWindows {
    data: []const u8 = "";
    window_size: usize = 1;
    pos: usize = 0;

    pub static fn new(data: []const u8, window_size: usize): BytesWindows {
        return BytesWindows{
            data: data,
            window_size: if (window_size == 0) 1 else window_size,
            pos: 0,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos + _.window_size > _.data.len) {
            return null;
        }
        const out = _.data[_.pos .. _.pos + _.window_size];
        _.pos += 1;
        return out;
    }

    pub fn remaining(): usize {
        if (_.pos + _.window_size > _.data.len) {
            return 0;
        }
        return _.data.len - _.window_size - _.pos + 1;
    }
}

pub struct BytesSplitOff {
    slice: []const u8 = "";

    pub static fn new(data: []const u8): BytesSplitOff {
        return BytesSplitOff{ slice: data };
    }

    pub fn splitOffFirst(*_): u8? {
        if (_.slice.len == 0) {
            return null;
        }
        const b = _.slice[0];
        _.slice = _.slice[1 .. _.slice.len];
        return b;
    }

    pub fn splitOffLast(*_): u8? {
        if (_.slice.len == 0) {
            return null;
        }
        const b = _.slice[_.slice.len - 1];
        _.slice = _.slice[0 .. _.slice.len - 1];
        return b;
    }

    pub fn splitOffPrefix(*_, n: usize): ([]const u8)? {
        if (n > _.slice.len) {
            return null;
        }
        const out = _.slice[0 .. n];
        _.slice = _.slice[n .. _.slice.len];
        return out;
    }

    pub fn splitOffSuffix(*_, n: usize): ([]const u8)? {
        if (n > _.slice.len) {
            return null;
        }
        const out = _.slice[_.slice.len - n .. _.slice.len];
        _.slice = _.slice[0 .. _.slice.len - n];
        return out;
    }

    pub fn remaining(): []const u8 {
        return _.slice;
    }
}

// ============================================================================
// CStr const operations (from src/ffi/cstr.rs)
// ============================================================================

pub struct CStrView {
    bytes_with_nul: []const u8 = "\0";

    pub static fn fromBytesWithNul(bytes: []const u8): CStrView? {
        if (bytes.len == 0 || bytes[bytes.len - 1] != 0) {
            return null;
        }
        let i: usize = 0;
        while (i + 1 < bytes.len) {
            if (bytes[i] == 0) {
                return null;
            }
            i += 1;
        }
        return CStrView{ bytes_with_nul: bytes };
    }

    pub static fn fromBytesUntilNul(bytes: []const u8): CStrView? {
        let i: usize = 0;
        while (i < bytes.len) {
            if (bytes[i] == 0) {
                return CStrView{ bytes_with_nul: bytes[0 .. i + 1] };
            }
            i += 1;
        }
        return null;
    }

    pub fn toBytes(): []const u8 {
        if (_.bytes_with_nul.len == 0) {
            return "";
        }
        return _.bytes_with_nul[0 .. _.bytes_with_nul.len - 1];
    }

    pub fn toBytesWithNul(): []const u8 {
        return _.bytes_with_nul;
    }

    pub fn len(): usize {
        return _.toBytes().len;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn eq(other: CStrView): bool {
        return eqBytes(_.toBytes(), other.toBytes());
    }

    pub fn cmp(other: CStrView): Ordering {
        return cmpBytes(_.toBytes(), other.toBytes());
    }
}
