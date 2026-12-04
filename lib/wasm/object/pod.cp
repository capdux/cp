// Source: crates.io/object (https://github.com/gimli-rs/object)
// Tools for converting binary file format structures to and from byte slices
// mirroring `object::pod`.

const FEATURE_OBJECT_READ_CORE: bool = true;
const FEATURE_OBJECT_WRITE_CORE: bool = true;

/// Migrates `src/pod.rs::unsafe_impl_pod!` macro for marking POD binary types.
macro UnsafeImplPod(target) {}

/// Error returned by POD byte-slice conversion routines.
pub err PodError {
    /// Input byte slice is too short for the requested type or count.
    SliceTooShort,
    /// Input byte slice length is not an exact multiple of the element size.
    UnalignedLength,
    /// Arithmetic overflow when computing byte length.
    Overflow,
}

/// A trait for types that can safely be converted from and to raw byte slices.
///
/// A type that implements `Pod` must have a well-defined byte representation
/// with no invalid bit patterns and no uninitialized padding bytes.
pub trait Pod {
    /// Size of the serialized binary representation in bytes.
    fn podSize(): usize;
    /// Required byte alignment of the binary representation.
    fn podAlign(): usize;
}

/// Result of splitting a byte slice into a head slice and a tail slice.
@[derive(Clone, Copy, Debug)]
pub struct ByteSplit {
    /// Head bytes corresponding to the decoded structure or array.
    pub head: []const u8,
    /// Remaining tail bytes after the decoded structure or array.
    pub tail: []const u8,
}

/// Result of splitting a mutable byte slice into a head slice and a tail slice.
@[derive(Clone, Copy, Debug)]
pub struct ByteSplitMut {
    /// Mutable head bytes.
    pub head: []u8,
    /// Remaining mutable tail bytes.
    pub tail: []u8,
}

/// Slice the head `size` bytes of `data`, returning both the head and remaining tail.
pub fn splitBytes(data: []const u8, size: usize): PodError!ByteSplit {
    if (size > data.len) {
        return PodError.SliceTooShort;
    }
    return ByteSplit {
        head: data[0..size],
        tail: data[size..data.len],
    };
}

/// Slice the head `size` bytes of mutable `data`, returning both the head and tail.
pub fn splitBytesMut(data: []u8, size: usize): PodError!ByteSplitMut {
    if (size > data.len) {
        return PodError.SliceTooShort;
    }
    return ByteSplitMut {
        head: data[0..size],
        tail: data[size..data.len],
    };
}

/// Slice `count * elem_size` bytes from the head of `data`, checking for overflow.
pub fn splitSliceBytes(data: []const u8, count: usize, elem_size: usize): PodError!ByteSplit {
    if (elem_size != 0 && count > (0xFFFFFFFFFFFFFFFF as usize) / elem_size) {
        return PodError.Overflow;
    }
    const total = count * elem_size;
    if (total > data.len) {
        return PodError.SliceTooShort;
    }
    return ByteSplit {
        head: data[0..total],
        tail: data[total..data.len],
    };
}

/// Slice `count * elem_size` mutable bytes from the head of `data`, checking for overflow.
pub fn splitSliceBytesMut(data: []u8, count: usize, elem_size: usize): PodError!ByteSplitMut {
    if (elem_size != 0 && count > (0xFFFFFFFFFFFFFFFF as usize) / elem_size) {
        return PodError.Overflow;
    }
    const total = count * elem_size;
    if (total > data.len) {
        return PodError.SliceTooShort;
    }
    return ByteSplitMut {
        head: data[0..total],
        tail: data[total..data.len],
    };
}

/// Verify that `data` is an exact multiple of `elem_size` and return the element count.
pub fn countFromAllBytes(data: []const u8, elem_size: usize): PodError!usize {
    if (elem_size == 0) {
        return 0;
    }
    if ((data.len % elem_size) != 0) {
        return PodError.UnalignedLength;
    }
    return data.len / elem_size;
}

/// Read a single `u8` from `data` at `offset`.
pub fn readU8At(data: []const u8, offset: usize): PodError!u8 {
    if (offset >= data.len) {
        return PodError.SliceTooShort;
    }
    return data[offset];
}

/// Read a 2-byte fixed array from `data` at `offset`.
pub fn readBytes2(data: []const u8, offset: usize): PodError![2]u8 {
    if (offset + 2 > data.len) {
        return PodError.SliceTooShort;
    }
    const out: [2]u8 = [data[offset], data[offset + 1]];
    return out;
}

/// Read a 4-byte fixed array from `data` at `offset`.
pub fn readBytes4(data: []const u8, offset: usize): PodError![4]u8 {
    if (offset + 4 > data.len) {
        return PodError.SliceTooShort;
    }
    const out: [4]u8 = [
        data[offset],
        data[offset + 1],
        data[offset + 2],
        data[offset + 3],
    ];
    return out;
}

/// Read an 8-byte fixed array from `data` at `offset`.
pub fn readBytes8(data: []const u8, offset: usize): PodError![8]u8 {
    if (offset + 8 > data.len) {
        return PodError.SliceTooShort;
    }
    const out: [8]u8 = [
        data[offset],
        data[offset + 1],
        data[offset + 2],
        data[offset + 3],
        data[offset + 4],
        data[offset + 5],
        data[offset + 6],
        data[offset + 7],
    ];
    return out;
}

/// Read a 16-byte fixed array from `data` at `offset`.
pub fn readBytes16(data: []const u8, offset: usize): PodError![16]u8 {
    if (offset + 16 > data.len) {
        return PodError.SliceTooShort;
    }
    let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let i: usize = 0;
    while (i < 16) {
        out[i] = data[offset + i];
        i += 1;
    }
    return out;
}

/// Write `src` into `dst` starting at `offset`.
pub fn writeBytesAt(dst: []u8, offset: usize, src: []const u8): PodError!void {
    if (offset + src.len > dst.len) {
        return PodError.SliceTooShort;
    }
    let i: usize = 0;
    while (i < src.len) {
        dst[offset + i] = src[i];
        i += 1;
    }
}

/// Cursor-like wrapper around a byte slice for sequential POD reading (`object::Bytes`).
@[derive(Clone, Copy, Debug)]
pub struct Bytes {
    /// Underlying byte slice.
    pub data: []const u8,

    /// Wrap a byte slice in a `Bytes` reader.
    pub static fn new(data: []const u8): Bytes {
        return Bytes { data: data };
    }

    /// Return the remaining length in bytes.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Return true if no bytes remain.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Return the underlying slice.
    pub fn asSlice(): []const u8 {
        return _.data;
    }

    /// Advance past `offset` bytes in place.
    pub fn skip(*_, offset: usize): PodError!void {
        if (offset > _.data.len) {
            return PodError.SliceTooShort;
        }
        _.data = _.data[offset.._.data.len];
    }

    /// Read and consume `count` bytes from the front.
    pub fn readBytes(*_, count: usize): PodError![]const u8 {
        if (count > _.data.len) {
            return PodError.SliceTooShort;
        }
        const head = _.data[0..count];
        _.data = _.data[count.._.data.len];
        return head;
    }

    /// Read `count` bytes at `offset` without advancing the cursor.
    pub fn readBytesAt(offset: usize, count: usize): PodError![]const u8 {
        if (offset > _.data.len || count > _.data.len - offset) {
            return PodError.SliceTooShort;
        }
        return _.data[offset..(offset + count)];
    }

    /// Read a null-terminated C string starting at the current position and advance past the NUL byte.
    pub fn readString(*_): PodError![]const u8 {
        let i: usize = 0;
        while (i < _.data.len) {
            if (_.data[i] == 0) {
                const s = _.data[0..i];
                _.data = _.data[(i + 1).._.data.len];
                return s;
            }
            i += 1;
        }
        return PodError.SliceTooShort;
    }

    /// Read a null-terminated C string at `offset` without advancing the cursor.
    pub fn readStringAt(offset: usize): PodError![]const u8 {
        if (offset > _.data.len) {
            return PodError.SliceTooShort;
        }
        let i: usize = offset;
        while (i < _.data.len) {
            if (_.data[i] == 0) {
                return _.data[offset..i];
            }
            i += 1;
        }
        return PodError.SliceTooShort;
    }

    /// Read a single `u8` and advance.
    pub fn readU8(*_): PodError!u8 {
        if (_.data.len < 1) {
            return PodError.SliceTooShort;
        }
        const v = _.data[0];
        _.data = _.data[1.._.data.len];
        return v;
    }

    /// Read a little-endian `u16` and advance.
    pub fn readU16Le(*_): PodError!u16 {
        const b = _.readBytes(2)?;
        return (b[0] as u16) | ((b[1] as u16) << 8);
    }

    /// Read a big-endian `u16` and advance.
    pub fn readU16Be(*_): PodError!u16 {
        const b = _.readBytes(2)?;
        return ((b[0] as u16) << 8) | (b[1] as u16);
    }

    /// Read a little-endian `u32` and advance.
    pub fn readU32Le(*_): PodError!u32 {
        const b = _.readBytes(4)?;
        return (b[0] as u32)
            | ((b[1] as u32) << 8)
            | ((b[2] as u32) << 16)
            | ((b[3] as u32) << 24);
    }

    /// Read a big-endian `u32` and advance.
    pub fn readU32Be(*_): PodError!u32 {
        const b = _.readBytes(4)?;
        return ((b[0] as u32) << 24)
            | ((b[1] as u32) << 16)
            | ((b[2] as u32) << 8)
            | (b[3] as u32);
    }

    /// Read a little-endian `u64` and advance.
    pub fn readU64Le(*_): PodError!u64 {
        const b = _.readBytes(8)?;
        return (b[0] as u64)
            | ((b[1] as u64) << 8)
            | ((b[2] as u64) << 16)
            | ((b[3] as u64) << 24)
            | ((b[4] as u64) << 32)
            | ((b[5] as u64) << 40)
            | ((b[6] as u64) << 48)
            | ((b[7] as u64) << 56);
    }

    /// Read a big-endian `u64` and advance.
    pub fn readU64Be(*_): PodError!u64 {
        const b = _.readBytes(8)?;
        return ((b[0] as u64) << 56)
            | ((b[1] as u64) << 48)
            | ((b[2] as u64) << 40)
            | ((b[3] as u64) << 32)
            | ((b[4] as u64) << 24)
            | ((b[5] as u64) << 16)
            | ((b[6] as u64) << 8)
            | (b[7] as u64);
    }
}
