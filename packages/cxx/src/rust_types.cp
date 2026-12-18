// packages/cxx/src/rust_types.cp — C++-visible RustSlice, RustStr, RustString, RustVec, and FFI ABI layout descriptors
// Ported 1:1 from crates.io/cxx@1.0.206 (src/rust_{slice,str,string,vec,type}.rs, src/symbols/rust_*.rs, src/function.rs)

import { CpVec } from "cap:collections";
import { isValidUtf8 as checkValidUtf8, cxxHashBytes, compareBytes } from "./lossy.cp";

/// ABI-compatible view of a Rust `&[T]` slice exported to C++ (`rust::Slice<T>`, mirrors `src/rust_slice.rs`).
pub struct RustSlice<T> {
    pub data: []const T;

    pub static fn empty(): RustSlice<T> {
        const empty_arr: [0]T = [];
        return RustSlice<T> { data: empty_arr[0..0] };
    }

    pub static fn fromSlice(slice: []const T): RustSlice<T> {
        return RustSlice<T> { data: slice };
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    pub fn get(index: usize): T? {
        if (index >= _.data.len) {
            return null;
        }
        return _.data[index];
    }

    pub fn subslice(start: usize, end: usize): RustSlice<T> {
        const s = if (start > _.data.len) { _.data.len } else { start };
        const e = if (end > _.data.len) { _.data.len } else { end };
        if (s >= e) {
            return RustSlice<T>.empty();
        }
        return RustSlice<T> { data: _.data[s..e] };
    }

    pub fn asSlice(): []const T {
        return _.data;
    }
}

/// ABI-compatible view of a Rust `&str` exported to C++ (`rust::Str`, mirrors `src/rust_str.rs`).
pub struct RustStr {
    pub data: string;

    pub static fn empty(): RustStr {
        return RustStr { data: "" };
    }

    pub static fn fromStr(s: string): RustStr {
        return RustStr { data: s };
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    pub fn asStr(): string {
        return _.data;
    }

    pub fn asBytes(): []const u8 {
        return _.data;
    }

    pub fn isValidUtf8(): bool {
        return checkValidUtf8(_.data);
    }

    pub fn hash(): u64 {
        return cxxHashBytes(_.data);
    }

    pub fn eq(other: RustStr): bool {
        return compareBytes(_.data, other.data) == 0;
    }
}

/// Owned UTF-8 Rust `String` bridged across C++ FFI (`rust::String`, mirrors `src/rust_string.rs` + `symbols/rust_string.rs`).
pub struct RustString {
    pub buf: CpVec<u8>;

    pub static fn new(): RustString {
        return RustString { buf: CpVec<u8>.new() };
    }

    pub static fn fromStr(s: string): RustString {
        let v = CpVec<u8>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) {
            v.push(s[i]);
            i += 1;
        }
        return RustString { buf: v };
    }

    /// Lossily constructs a `RustString` from potentially non-UTF-8 bytes (mirrors `cxxbridge1$string$init`).
    pub static fn fromLossyBytes(bytes: []const u8): RustString {
        let v = CpVec<u8>.withCapacity(bytes.len);
        let i: usize = 0;
        while (i < bytes.len) {
            const b = bytes[i];
            if (b < 0x80) {
                v.push(b);
            } else {
                v.push(0xEF);
                v.push(0xBF);
                v.push(0xBD);
            }
            i += 1;
        }
        return RustString { buf: v };
    }

    pub fn deinit(*_) {
        _.buf.deinit();
    }

    pub fn len(): usize {
        return _.buf.len;
    }

    pub fn isEmpty(): bool {
        return _.buf.len == 0;
    }

    pub fn pushStr(*_, s: string) {
        let i: usize = 0;
        while (i < s.len) {
            _.buf.push(s[i]);
            i += 1;
        }
    }

    pub fn clear(*_) {
        _.buf.clear();
    }

    pub fn asStr(): string {
        return _.buf.asSlice();
    }

    pub fn toRustStr(): RustStr {
        return RustStr.fromStr(_.buf.asSlice());
    }

    pub fn hash(): u64 {
        return cxxHashBytes(_.buf.asSlice());
    }
}

/// Owned Rust `Vec<T>` bridged across C++ FFI (`rust::Vec<T>`, mirrors `src/rust_vec.rs` + `symbols/rust_vec.rs`).
pub struct RustVec<T> {
    pub items: CpVec<T>;

    pub static fn new(): RustVec<T> {
        return RustVec<T> { items: CpVec<T>.new() };
    }

    pub static fn withCapacity(cap: usize): RustVec<T> {
        return RustVec<T> { items: CpVec<T>.withCapacity(cap) };
    }

    pub fn deinit(*_) {
        _.items.deinit();
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }

    pub fn push(*_, val: T) {
        _.items.push(val);
    }

    pub fn pop(*_): T? {
        return _.items.pop();
    }

    pub fn get(index: usize): T? {
        if (index >= _.items.len) {
            return null;
        }
        return _.items.get(index);
    }

    pub fn clear(*_) {
        _.items.clear();
    }

    pub fn asRustSlice(): RustSlice<T> {
        return RustSlice<T>.fromSlice(_.items.asSlice());
    }
}

/// Metadata descriptor for a C++ `rust::Fn<Ret(Args...)>` trampoline (mirrors `src/function.rs`).
pub struct CxxFnSpec {
    pub name: string;
    pub ret_type: string;
    pub arg_count: usize;
    pub is_noexcept: bool;

    pub static fn create(name: string, ret_type: string, arg_count: usize, is_noexcept: bool): CxxFnSpec {
        return CxxFnSpec {
            name: name,
            ret_type: ret_type,
            arg_count: arg_count,
            is_noexcept: is_noexcept,
        };
    }
}

/// ABI layout verification descriptor for `#[repr(C)]` FFI types (mirrors `src/rust_type.rs` & `symbols/*`).
pub struct AbiLayoutSpec {
    pub symbol: string;
    pub size_bytes: usize;
    pub align_bytes: usize;
    pub is_repr_c: bool;

    pub static fn create(symbol: string, size_bytes: usize, align_bytes: usize): AbiLayoutSpec {
        return AbiLayoutSpec {
            symbol: symbol,
            size_bytes: size_bytes,
            align_bytes: align_bytes,
            is_repr_c: true,
        };
    }

    pub fn matches(expected_size: usize, expected_align: usize): bool {
        return _.size_bytes == expected_size && _.align_bytes == expected_align && _.is_repr_c;
    }
}

/// Standard `cxxbridge1` ABI layout specifications for 64-bit targets.
pub const ABI_RUST_STR: AbiLayoutSpec = AbiLayoutSpec {
    symbol: "cxxbridge1$str",
    size_bytes: 16,
    align_bytes: 8,
    is_repr_c: true,
};

pub const ABI_RUST_STRING: AbiLayoutSpec = AbiLayoutSpec {
    symbol: "cxxbridge1$string",
    size_bytes: 24,
    align_bytes: 8,
    is_repr_c: true,
};

pub const ABI_RUST_SLICE: AbiLayoutSpec = AbiLayoutSpec {
    symbol: "cxxbridge1$slice",
    size_bytes: 16,
    align_bytes: 8,
    is_repr_c: true,
};

pub const ABI_RUST_VEC: AbiLayoutSpec = AbiLayoutSpec {
    symbol: "cxxbridge1$vec",
    size_bytes: 24,
    align_bytes: 8,
    is_repr_c: true,
};
