// Source: crates.io/cty@0.2.2 (https://github.com/japaric/cty, MIT OR Apache-2.0) | Upstream LOC: 136 -> CP LOC: 123 (90.4%)
// Portable type aliases to C ABI types (CChar, CInt, CLong, size_t, CVoid) for FFI/bindgen.

const builtin = @import("builtin");

/// Architecture-dependent signedness of C `char` (matches cty::ad::c_char).
pub fn isCharUnsigned(): bool {
    const arch = builtin.cpu.arch;
    const os = builtin.os.tag;
    if (arch == .aarch64) {
        return os != .macos && os != .ios;
    }
    return arch == .arm ||
        arch == .armeb ||
        arch == .wasm32 ||
        arch == .wasm64 ||
        arch == .powerpc ||
        arch == .powerpc64 ||
        arch == .powerpc64le ||
        arch == .s390x ||
        arch == .riscv32 ||
        arch == .riscv64 ||
        arch == .msp430;
}

/// Architecture-dependent C `char` type (`u8` on ARM/RISC-V/Wasm/Linux-aarch64, `i8` on x86/macOS).
pub const CChar = if (isCharUnsigned()) CUChar else CSChar;

/// Architecture-dependent C `int` type (`i16` on msp430, `i32` on 32/64-bit targets).
pub const CInt = if (builtin.cpu.arch == .msp430) i16 else i32;

/// Architecture-dependent C `unsigned int` type (`u16` on msp430, `u32` on 32/64-bit targets).
pub const CUInt = if (builtin.cpu.arch == .msp430) u16 else u32;

/// OS- and pointer-width-dependent C `long` type (LLP64 on Windows = i32, LP64 on Unix 64-bit = i64).
pub const CLong = if (builtin.os.tag == .windows)
    i32
else if (@bitSizeOf(usize) <= 32)
    i32
else
    i64;

/// OS- and pointer-width-dependent C `unsigned long` type.
pub const CULong = if (builtin.os.tag == .windows)
    u32
else if (@bitSizeOf(usize) <= 32)
    u32
else
    u64;

// Fixed-width exact integer types (stdint.h)
pub const int8_t = i8;
pub const int16_t = i16;
pub const int32_t = i32;
pub const int64_t = i64;

pub const uint8_t = u8;
pub const uint16_t = u16;
pub const uint32_t = u32;
pub const uint64_t = u64;

// Standard C signed and unsigned integer aliases (PascalCase avoids Zig primitive shadowing)
pub const CSChar = i8;
pub const CShort = i16;
pub const CLongLong = i64;

pub const CUChar = u8;
pub const CUShort = u16;
pub const CULongLong = u64;

// C floating-point aliases
pub const CFloat = f32;
pub const CDouble = f64;

// Maximum-width integer aliases
pub const intmax_t = i64;
pub const uintmax_t = u64;

// Pointer-width and POSIX size aliases
pub const size_t = usize;
pub const ptrdiff_t = isize;
pub const intptr_t = isize;
pub const uintptr_t = usize;
pub const ssize_t = isize;

// Opaque C void type
pub const CVoid = anyopaque;
pub const c_void = anyopaque;

/// Return the bit width of a pointer on the current target.
pub fn pointerWidthBits(): u16 {
    return @bitSizeOf(usize);
}

/// Return the bit width of C `int` on the current target.
pub fn cIntBits(): u16 {
    return @bitSizeOf(CInt);
}

/// Return the bit width of C `long` on the current target.
pub fn cLongBits(): u16 {
    return @bitSizeOf(CLong);
}

/// Return the bit width of C `char` on the current target (always 8).
pub fn cCharBits(): u16 {
    return @bitSizeOf(CChar);
}

/// Return true if C `char` is signed on the current target.
pub fn isCharSigned(): bool {
    return !isCharUnsigned();
}

/// Cast a byte value into target `CChar`.
pub fn byteToCChar(b: u8): CChar {
    return @bitCast(b);
}

/// Cast a target `CChar` back to an unsigned byte `u8`.
pub fn cCharToByte(c: CChar): u8 {
    return @bitCast(c);
}
