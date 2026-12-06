// Source: crates.io/error-code@3.4.0 (https://github.com/DoumanAsh/error-code, BSL-1.0) | Upstream LOC: 872 -> CP LOC: 857 (98.3%)
//
// Error code library providing a generic errno / OS error wrapper with
// extensible error categories (`Category`, `POSIX_CATEGORY`, `SYSTEM_CATEGORY`,
// `ErrorCode`, and custom category builders mirroring `define_category!`).
//
// 1:1 port of Rust `error-code` v3.4.0 (`lib.rs`, `defs.rs`, `posix.rs`,
// `system.rs`, `types.rs`, `utils.rs`).

const std = @import("std");

// ============================================================================
// Core Constants & Types (`lib.rs`, `types.rs`)
// ============================================================================

/// Text to return when cannot map error (deprecated upstream).
pub const UNKNOWN_ERROR: []const u8 = "Unknown error";

/// Text to return when error fails to be converted into UTF-8.
pub const FAIL_ERROR_FORMAT: []const u8 = "Failed to format error into utf-8";

/// Error message buffer size (256 bytes).
pub const MESSAGE_BUF_SIZE: usize = 256;

/// Type alias for buffer to hold error code description.
pub type MessageBuf = [256]u8;

/// C type `int` (32-bit signed on standard 32/64-bit targets, mirrors `types::c_int`).
pub type CInt = i32;

/// C type `unsigned int` (32-bit unsigned on standard 32/64-bit targets, mirrors `types::c_uint`).
pub type CUInt = u32;

/// C type `unsigned long` (64-bit unsigned on LP64 Unix targets, mirrors `types::c_ulong`).
pub type CULong = u64;

/// C type `int` for 16-bit targets (AVR / MSP430).
pub type CInt16 = i16;

/// C type `unsigned int` for 16-bit targets (AVR / MSP430).
pub type CUInt16 = u16;

/// C type `unsigned long` for 32-bit / Windows LLP64 targets.
pub type CULong32 = u32;

// ============================================================================
// Platform Error Definitions (`defs.rs`)
// ============================================================================

/// Platform-specific `EAGAIN` on Linux / Android / Solaris / Illumos / AIX / Newlib / L4Re.
pub const EAGAIN_LINUX: CInt = 11;
/// Platform-specific `EWOULDBLOCK` on Linux / Android / Solaris / Illumos / AIX / L4Re.
pub const EWOULDBLOCK_LINUX: CInt = EAGAIN_LINUX;

/// Platform-specific `EAGAIN` on macOS / iOS / tvOS / watchOS / FreeBSD / OpenBSD / NetBSD / DragonFly.
pub const EAGAIN_DARWIN: CInt = 35;
/// Platform-specific `EWOULDBLOCK` on Darwin / BSD.
pub const EWOULDBLOCK_DARWIN: CInt = EAGAIN_DARWIN;

/// Platform-specific `EAGAIN` on Windows CRT.
pub const EAGAIN_WINDOWS: CInt = 11;
/// Platform-specific `EWOULDBLOCK` on Windows CRT.
pub const EWOULDBLOCK_WINDOWS: CInt = 140;
/// WinSock `WSAEWOULDBLOCK` error code (10035).
pub const WSAEWOULDBLOCK: CInt = 10035;

/// Platform-specific `EAGAIN` on WASI.
pub const EAGAIN_WASI: CInt = 6;
/// Platform-specific `EWOULDBLOCK` on WASI.
pub const EWOULDBLOCK_WASI: CInt = EAGAIN_WASI;

/// Platform-specific `EAGAIN` on Fuchsia.
pub const EAGAIN_FUCHSIA: CInt = 11;
/// Platform-specific `EWOULDBLOCK` on Fuchsia.
pub const EWOULDBLOCK_FUCHSIA: CInt = EAGAIN_FUCHSIA;

/// Platform-specific `EAGAIN` on SOLID ASP3.
pub const EAGAIN_SOLID_ASP3: CInt = 11;
/// Platform-specific `EWOULDBLOCK` on SOLID ASP3.
pub const EWOULDBLOCK_SOLID_ASP3: CInt = EAGAIN_SOLID_ASP3;

/// Platform-specific `EAGAIN` on VxWorks.
pub const EAGAIN_VXWORKS: CInt = 11;
/// Platform-specific `EWOULDBLOCK` on VxWorks.
pub const EWOULDBLOCK_VXWORKS: CInt = 70;

/// Platform-specific `EAGAIN` on TeeOS.
pub const EAGAIN_TEEOS: CInt = 11;
/// Platform-specific `EWOULDBLOCK` on TeeOS.
pub const EWOULDBLOCK_TEEOS: CInt = EAGAIN_TEEOS;

/// Platform-specific `EAGAIN` on Redox.
pub const EAGAIN_REDOX: CInt = 11;
/// Platform-specific `EWOULDBLOCK` on Redox.
pub const EWOULDBLOCK_REDOX: CInt = 41;

/// Platform-specific `EAGAIN` on Haiku.
pub const EAGAIN_HAIKU: CInt = -2147483637;
/// Platform-specific `EWOULDBLOCK` on Haiku.
pub const EWOULDBLOCK_HAIKU: CInt = EAGAIN_HAIKU;

/// Platform-specific `EAGAIN` on Emscripten.
pub const EAGAIN_EMSCRIPTEN: CInt = 6;
/// Platform-specific `EWOULDBLOCK` on Emscripten.
pub const EWOULDBLOCK_EMSCRIPTEN: CInt = EAGAIN_EMSCRIPTEN;

/// Active host `EAGAIN` value (Linux default).
pub const EAGAIN: CInt = EAGAIN_LINUX;

/// Active host `EWOULDBLOCK` value (Linux default).
pub const EWOULDBLOCK: CInt = EWOULDBLOCK_LINUX;

/// Windows FormatMessageW constants (from `system.rs`).
pub const WIN_CP_UTF8: CULong = 65001;
pub const WIN_FORMAT_MESSAGE_FROM_SYSTEM: CULong = 0x00001000;
pub const WIN_FORMAT_MESSAGE_IGNORE_INSERTS: CULong = 0x00000200;
pub const WIN_FMT_FLAGS: CULong = WIN_FORMAT_MESSAGE_IGNORE_INSERTS | WIN_FORMAT_MESSAGE_FROM_SYSTEM;
pub const WIN_ERROR_INSUFFICIENT_BUFFER: CInt = 122;
pub const WIN_ERROR_MR_MID_NOT_FOUND: CInt = 317;

/// Common POSIX errno constants (Linux x86_64 / generic POSIX).
pub const EPERM: CInt = 1;
pub const ENOENT: CInt = 2;
pub const ESRCH: CInt = 3;
pub const EINTR: CInt = 4;
pub const EIO: CInt = 5;
pub const ENXIO: CInt = 6;
pub const E2BIG: CInt = 7;
pub const ENOEXEC: CInt = 8;
pub const EBADF: CInt = 9;
pub const ECHILD: CInt = 10;
pub const ENOMEM: CInt = 12;
pub const EACCES: CInt = 13;
pub const EFAULT: CInt = 14;
pub const EBUSY: CInt = 16;
pub const EEXIST: CInt = 17;
pub const EXDEV: CInt = 18;
pub const ENODEV: CInt = 19;
pub const ENOTDIR: CInt = 20;
pub const EISDIR: CInt = 21;
pub const EINVAL: CInt = 22;
pub const ENFILE: CInt = 23;
pub const EMFILE: CInt = 24;
pub const ENOTTY: CInt = 25;
pub const EFBIG: CInt = 27;
pub const ENOSPC: CInt = 28;
pub const ESPIPE: CInt = 29;
pub const EROFS: CInt = 30;
pub const EMLINK: CInt = 31;
pub const EPIPE: CInt = 32;
pub const EDOM: CInt = 33;
pub const ERANGE: CInt = 34;
pub const EDEADLK: CInt = 35;
pub const ENAMETOOLONG: CInt = 36;
pub const ENOSYS: CInt = 38;
pub const ENOTEMPTY: CInt = 39;
pub const ELOOP: CInt = 40;
pub const ETIMEDOUT: CInt = 110;
pub const ECONNREFUSED: CInt = 111;
pub const EHOSTUNREACH: CInt = 113;
pub const EALREADY: CInt = 114;
pub const EINPROGRESS: CInt = 115;

// ============================================================================
// Utilities (`utils.rs`)
// ============================================================================

/// Fixed-buffer formatting cursor over a `MessageBuf`, mirroring `utils::FmtCursor`.
///
/// Writes UTF-8 bytes into the destination buffer without heap allocation,
/// truncating cleanly if the buffer capacity (`MESSAGE_BUF_SIZE`) is reached.
pub struct FmtCursor {
    buf: *MessageBuf,
    cursor: usize,

    /// Creates a new `FmtCursor` positioned at offset 0 of `buf`.
    pub static fn new(buf: *MessageBuf): FmtCursor {
        return FmtCursor {
            buf: buf,
            cursor: 0,
        };
    }

    /// Returns the number of bytes written so far.
    pub fn len(): usize {
        return _.cursor;
    }

    /// Returns the remaining writable capacity in bytes.
    pub fn remaining(): usize {
        if (_.cursor >= MESSAGE_BUF_SIZE) {
            return 0;
        }
        return MESSAGE_BUF_SIZE - _.cursor;
    }

    /// Appends `text` into the buffer, truncating if necessary.
    pub fn writeStr(*_, text: []const u8) {
        const rem = _.remaining();
        let size = text.len;
        if (size > rem) {
            size = rem;
        }
        let i: usize = 0;
        while (i < size) {
            _.buf.*[_.cursor + i] = text[i];
            i += 1;
        }
        _.cursor += size;
    }

    /// Appends a single byte into the buffer if space remains.
    pub fn writeByte(*_, b: u8) {
        if (_.cursor < MESSAGE_BUF_SIZE) {
            _.buf.*[_.cursor] = b;
            _.cursor += 1;
        }
    }

    /// Appends a signed 32-bit decimal integer into the buffer.
    pub fn writeInt(*_, val: CInt) {
        let num: i64 = @as(i64, val);
        if (num < 0) {
            _.writeByte('-');
            num = -num;
        }
        if (num == 0) {
            _.writeByte('0');
            return;
        }
        let digits: [20]u8 = undefined;
        let count: usize = 0;
        while (num > 0) {
            const rem: u8 = @as(u8, @intCast(@rem(num, 10)));
            digits[count] = '0' + rem;
            count += 1;
            num = @divTrunc(num, 10);
        }
        let idx: usize = count;
        while (idx > 0) {
            idx -= 1;
            _.writeByte(digits[idx]);
        }
    }

    /// Returns the written slice as a UTF-8 byte slice.
    pub fn asStr(): []const u8 {
        return _.buf.*[0.._.cursor];
    }
}

/// Maps an arbitrary raw error code to a generic textual description.
///
/// Returns `"Success"` for `0` and `"Operation failed"` otherwise.
pub fn genericMapErrorCode(code: CInt): []const u8 {
    if (code == 0) {
        return "Success";
    }
    return "Operation failed";
}

/// Writes `text` into `out` and returns the written slice.
pub fn writeMessageBuf(out: *MessageBuf, text: []const u8): []const u8 {
    let formatter = FmtCursor.new(out);
    formatter.writeStr(text);
    return formatter.asStr();
}

/// Writes the generic fallback message for `code` into `out` and returns the written slice.
pub fn writeFallbackCode(out: *MessageBuf, code: CInt): []const u8 {
    let formatter = FmtCursor.new(out);
    formatter.writeStr(genericMapErrorCode(code));
    return formatter.asStr();
}

/// Helper to create a zero-initialized `MessageBuf`.
pub fn newMessageBuf(): MessageBuf {
    let buf: MessageBuf = undefined;
    let i: usize = 0;
    while (i < MESSAGE_BUF_SIZE) {
        buf[i] = 0;
        i += 1;
    }
    return buf;
}

/// Helper to check whether two byte slices are equal.
pub fn sliceEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

// ============================================================================
// POSIX Error Message Mapping (`posix.rs`)
// ============================================================================

/// Maps standard POSIX errno values to human-readable descriptions.
/// Returns `null` when the code is not in the built-in POSIX table.
pub fn mapPosixCode(code: CInt): ([]const u8)? {
    if (code == 0) { return "Success"; }
    if (code == 1) { return "Operation not permitted"; }
    if (code == 2) { return "No such file or directory"; }
    if (code == 3) { return "No such process"; }
    if (code == 4) { return "Interrupted system call"; }
    if (code == 5) { return "Input/output error"; }
    if (code == 6) { return "No such device or address"; }
    if (code == 7) { return "Argument list too long"; }
    if (code == 8) { return "Exec format error"; }
    if (code == 9) { return "Bad file descriptor"; }
    if (code == 10) { return "No child processes"; }
    if (code == 11) { return "Resource temporarily unavailable"; }
    if (code == 12) { return "Cannot allocate memory"; }
    if (code == 13) { return "Permission denied"; }
    if (code == 14) { return "Bad address"; }
    if (code == 15) { return "Block device required"; }
    if (code == 16) { return "Device or resource busy"; }
    if (code == 17) { return "File exists"; }
    if (code == 18) { return "Invalid cross-device link"; }
    if (code == 19) { return "No such device"; }
    if (code == 20) { return "Not a directory"; }
    if (code == 21) { return "Is a directory"; }
    if (code == 22) { return "Invalid argument"; }
    if (code == 23) { return "Too many open files in system"; }
    if (code == 24) { return "Too many open files"; }
    if (code == 25) { return "Inappropriate ioctl for device"; }
    if (code == 26) { return "Text file busy"; }
    if (code == 27) { return "File too large"; }
    if (code == 28) { return "No space left on device"; }
    if (code == 29) { return "Illegal seek"; }
    if (code == 30) { return "Read-only file system"; }
    if (code == 31) { return "Too many links"; }
    if (code == 32) { return "Broken pipe"; }
    if (code == 33) { return "Numerical argument out of domain"; }
    if (code == 34) { return "Numerical result out of range"; }
    if (code == 35) { return "Resource deadlock avoided"; }
    if (code == 36) { return "File name too long"; }
    if (code == 37) { return "No locks available"; }
    if (code == 38) { return "Function not implemented"; }
    if (code == 39) { return "Directory not empty"; }
    if (code == 40) { return "Too many levels of symbolic links"; }
    if (code == 42) { return "No message of desired type"; }
    if (code == 43) { return "Identifier removed"; }
    if (code == 71) { return "Protocol error"; }
    if (code == 74) { return "Bad message"; }
    if (code == 75) { return "Value too large for defined data type"; }
    if (code == 84) { return "Invalid or incomplete multibyte or wide character"; }
    if (code == 88) { return "Socket operation on non-socket"; }
    if (code == 89) { return "Destination address required"; }
    if (code == 90) { return "Message too long"; }
    if (code == 91) { return "Protocol wrong type for socket"; }
    if (code == 92) { return "Protocol not available"; }
    if (code == 93) { return "Protocol not supported"; }
    if (code == 95) { return "Operation not supported"; }
    if (code == 97) { return "Address family not supported by protocol"; }
    if (code == 98) { return "Address already in use"; }
    if (code == 99) { return "Cannot assign requested address"; }
    if (code == 100) { return "Network is down"; }
    if (code == 101) { return "Network is unreachable"; }
    if (code == 102) { return "Network dropped connection on reset"; }
    if (code == 103) { return "Software caused connection abort"; }
    if (code == 104) { return "Connection reset by peer"; }
    if (code == 105) { return "No buffer space available"; }
    if (code == 106) { return "Transport endpoint is already connected"; }
    if (code == 107) { return "Transport endpoint is not connected"; }
    if (code == 108) { return "Cannot send after transport endpoint shutdown"; }
    if (code == 110) { return "Connection timed out"; }
    if (code == 111) { return "Connection refused"; }
    if (code == 112) { return "Host is down"; }
    if (code == 113) { return "No route to host"; }
    if (code == 114) { return "Operation already in progress"; }
    if (code == 115) { return "Operation now in progress"; }
    if (code == 116) { return "Stale file handle"; }
    if (code == 125) { return "Operation canceled"; }
    return null;
}

/// Internal last-error state for pure-CP environments where C errno is not linked.
let g_last_posix_error: CInt = 0;
let g_last_system_error: CInt = 0;

/// Sets the simulated last POSIX error code (useful for testing / pure-CP environments).
pub fn setLastPosixError(code: CInt) {
    g_last_posix_error = code;
}

/// Gets the last POSIX error code (`posix::get_last_error`).
pub fn getLastPosixError(): CInt {
    return g_last_posix_error;
}

/// Sets the simulated last System error code (useful for testing / pure-CP environments).
pub fn setLastSystemError(code: CInt) {
    g_last_system_error = code;
}

/// Gets the last System error code (`system::get_last_error`).
pub fn getLastSystemError(): CInt {
    return g_last_system_error;
}

/// Formats a POSIX error code into `out`, falling back to `writeFallbackCode`.
pub fn posixMessage(code: CInt, out: *MessageBuf): []const u8 {
    let formatter = FmtCursor.new(out);
    if (msg := mapPosixCode(code)) {
        formatter.writeStr(msg);
    } else {
        formatter.writeStr(genericMapErrorCode(code));
    }
    return formatter.asStr();
}

/// Checks whether a POSIX error code represents a WouldBlock condition (`EWOULDBLOCK` or `EAGAIN`).
pub fn posixIsWouldBlock(code: CInt): bool {
    return code == EWOULDBLOCK || code == EAGAIN;
}

/// Checks whether a Windows/System error code represents a WouldBlock condition.
pub fn windowsIsWouldBlock(code: CInt): bool {
    return code == WSAEWOULDBLOCK || posixIsWouldBlock(code);
}

// ============================================================================
// Category & ErrorCode (`lib.rs`, `posix.rs`, `system.rs`)
// ============================================================================

/// Function pointer type for formatting an error code into a `MessageBuf`.
pub type MessageFn = fn (CInt, *MessageBuf): []const u8;

/// Function pointer type for checking whether two error codes are equivalent.
pub type EquivalentFn = fn (CInt, ErrorCode): bool;

/// Function pointer type for checking whether an error code indicates WouldBlock.
pub type IsWouldBlockFn = fn (CInt): bool;

/// Interface for an error category.
///
/// Implemented with function pointers and a unique identity tag (`id`) to avoid
/// generics or fat-pointer overhead, matching upstream `error_code::Category`.
pub struct Category {
    /// Category name (e.g. `"PosixError"`, `"OSError"`, `"MyError"`).
    pub name: []const u8,
    /// Unique category identity (mirrors `core::ptr::eq` identity comparison).
    pub id: u64,
    /// Maps error code and writes descriptive error message into `MessageBuf`.
    pub messageFn: MessageFn,
    /// Checks whether error code is equivalent to another `ErrorCode`.
    pub equivalentFn: EquivalentFn,
    /// Returns `true` if supplied error code indicates WouldBlock-like error.
    pub isWouldBlockFn: IsWouldBlockFn,

    /// Constructs a new `Category` with explicit callbacks.
    pub static fn new(
        name: []const u8,
        id: u64,
        messageFn: MessageFn,
        equivalentFn: EquivalentFn,
        isWouldBlockFn: IsWouldBlockFn,
    ): Category {
        return Category {
            name: name,
            id: id,
            messageFn: messageFn,
            equivalentFn: equivalentFn,
            isWouldBlockFn: isWouldBlockFn,
        };
    }

    /// Checks whether two categories refer to the same category identity.
    pub fn sameCategory(other: Category): bool {
        return _.id == other.id;
    }
}

/// Built-in category IDs.
pub const POSIX_CATEGORY_ID: u64 = 1;
pub const SYSTEM_CATEGORY_ID: u64 = 2;

/// Equivalence check for `POSIX_CATEGORY`.
pub fn posixEquivalent(code: CInt, other: ErrorCode): bool {
    return other.cat.id == POSIX_CATEGORY_ID && code == other.code;
}

/// Equivalence check for `SYSTEM_CATEGORY`.
pub fn systemEquivalent(code: CInt, other: ErrorCode): bool {
    return other.cat.id == SYSTEM_CATEGORY_ID && code == other.code;
}

/// Posix error category, suitable for all environments.
///
/// In presence of OS, it identifies POSIX error codes.
pub const POSIX_CATEGORY: Category = Category {
    name: "PosixError",
    id: POSIX_CATEGORY_ID,
    messageFn: posixMessage,
    equivalentFn: posixEquivalent,
    isWouldBlockFn: posixIsWouldBlock,
};

/// System error category, suitable for all environments.
///
/// On UNIX systems it uses POSIX error formatting and would-block semantics,
/// while maintaining a distinct category identity (`"OSError"`).
pub const SYSTEM_CATEGORY: Category = Category {
    name: "OSError",
    id: SYSTEM_CATEGORY_ID,
    messageFn: posixMessage,
    equivalentFn: systemEquivalent,
    isWouldBlockFn: posixIsWouldBlock,
};

/// Describes an error code belonging to a particular `Category`.
pub struct ErrorCode {
    /// Raw platform / category integer error code.
    code: CInt,
    /// Category describing how to format and compare this error code.
    cat: Category,

    /// Initializes an error code with the provided `Category`.
    pub static fn new(code: CInt, cat: Category): ErrorCode {
        return ErrorCode {
            code: code,
            cat: cat,
        };
    }

    /// Creates a new POSIX error code.
    pub static fn newPosix(code: CInt): ErrorCode {
        return ErrorCode.new(code, POSIX_CATEGORY);
    }

    /// Creates a new System error code.
    pub static fn newSystem(code: CInt): ErrorCode {
        return ErrorCode.new(code, SYSTEM_CATEGORY);
    }

    /// Gets the last POSIX error.
    pub static fn lastPosix(): ErrorCode {
        return ErrorCode.newPosix(getLastPosixError());
    }

    /// Gets the last System error.
    pub static fn lastSystem(): ErrorCode {
        return ErrorCode.newSystem(getLastSystemError());
    }

    /// Converts an optional raw OS error (mirroring `From<std::io::Error>`) into `ErrorCode`.
    /// Maps `null` to POSIX error `-1`.
    pub static fn fromRawOsError(raw: CInt?): ErrorCode {
        if (val := raw) {
            return ErrorCode.newPosix(val);
        }
        return ErrorCode.newPosix(-1);
    }

    /// Gets the raw integer error code.
    pub fn rawCode(): CInt {
        return _.code;
    }

    /// Gets the underlying `Category`.
    pub fn category(): Category {
        return _.cat;
    }

    /// Returns `true` if the underlying error indicates the operation can be retried later.
    pub fn isWouldBlock(): bool {
        return _.cat.isWouldBlockFn(_.code);
    }

    /// Checks equivalence with another `ErrorCode` via the category's `equivalentFn`.
    pub fn eq(other: ErrorCode): bool {
        return _.cat.equivalentFn(_.code, other);
    }

    /// Computes a hash of the error code (hashes `_.code`, matching upstream `Hash`).
    pub fn hash(): u64 {
        const bits: u32 = @bitCast(_.code);
        let h: u64 = 14695981039346656037;
        h = (h ^ @as(u64, bits & 0xFF)) *% 1099511628211;
        h = (h ^ @as(u64, (bits >> 8) & 0xFF)) *% 1099511628211;
        h = (h ^ @as(u64, (bits >> 16) & 0xFF)) *% 1099511628211;
        h = (h ^ @as(u64, (bits >> 24) & 0xFF)) *% 1099511628211;
        return h;
    }

    /// Formats the category-specific error message into `out`.
    pub fn message(out: *MessageBuf): []const u8 {
        return _.cat.messageFn(_.code, out);
    }

    /// Formats `Display` representation: `"<CategoryName>(<code>): <message>"`.
    pub fn formatDisplay(out: *MessageBuf): []const u8 {
        let msg_buf = newMessageBuf();
        const msg = _.cat.messageFn(_.code, &msg_buf);
        let cursor = FmtCursor.new(out);
        cursor.writeStr(_.cat.name);
        cursor.writeByte('(');
        cursor.writeInt(_.code);
        cursor.writeStr("): ");
        cursor.writeStr(msg);
        return cursor.asStr();
    }

    /// Formats `Debug` representation: `"<CategoryName> { code: <code>, message: \"<message>\" }"`.
    pub fn formatDebug(out: *MessageBuf): []const u8 {
        let msg_buf = newMessageBuf();
        const msg = _.cat.messageFn(_.code, &msg_buf);
        let cursor = FmtCursor.new(out);
        cursor.writeStr(_.cat.name);
        cursor.writeStr(" { code: ");
        cursor.writeInt(_.code);
        cursor.writeStr(", message: \"");
        cursor.writeStr(msg);
        cursor.writeStr("\" }");
        return cursor.asStr();
    }
}

// ============================================================================
// Custom Category Definition (`define_category!` macro equivalent)
// ============================================================================

/// Maximum number of variants in a `CustomCategoryDef`.
pub const MAX_CATEGORY_VARIANTS: usize = 64;

/// A single `(code, message)` variant entry inside a custom error category.
pub struct CategoryVariant {
    pub code: CInt,
    pub msg: []const u8,

    /// Creates a new `CategoryVariant`.
    pub static fn new(code: CInt, msg: []const u8): CategoryVariant {
        return CategoryVariant {
            code: code,
            msg: msg,
        };
    }
}

/// Monotonic category ID generator for user-defined categories.
let g_next_category_id: u64 = 1000;

/// Allocates a globally unique category ID.
pub fn nextCategoryId(): u64 {
    const id = g_next_category_id;
    g_next_category_id += 1;
    return id;
}

/// Custom error category definition mirroring Rust's `define_category!` macro.
///
/// Each `CustomCategoryDef` gets a unique `id`, so two distinct categories with
/// identical variant names, codes, and messages will never compare equal
/// (preserving upstream `core::ptr::eq` category identity semantics).
pub struct CustomCategoryDef {
    pub name: []const u8,
    pub id: u64,
    variants: [64]CategoryVariant,
    variant_count: usize,
    would_block_code: CInt?,

    /// Creates a new empty `CustomCategoryDef` with a unique category ID.
    pub static fn new(name: []const u8): CustomCategoryDef {
        let arr: [64]CategoryVariant = undefined;
        let i: usize = 0;
        while (i < MAX_CATEGORY_VARIANTS) {
            arr[i] = CategoryVariant { code: 0, msg: "" };
            i += 1;
        }
        return CustomCategoryDef {
            name: name,
            id: nextCategoryId(),
            variants: arr,
            variant_count: 0,
            would_block_code: null,
        };
    }

    /// Adds a variant `(code, msg)` to this custom category.
    /// Returns `false` if the message exceeds `MESSAGE_BUF_SIZE` or table is full.
    pub fn addVariant(*_, code: CInt, msg: []const u8): bool {
        if (msg.len > MESSAGE_BUF_SIZE) {
            return false;
        }
        if (_.variant_count >= MAX_CATEGORY_VARIANTS) {
            return false;
        }
        _.variants[_.variant_count] = CategoryVariant { code: code, msg: msg };
        _.variant_count += 1;
        return true;
    }

    /// Marks an optional raw code as a WouldBlock error for this category.
    pub fn setWouldBlockCode(*_, code: CInt) {
        _.would_block_code = code;
    }

    /// Maps a raw error code to its configured message, or `null` if unknown.
    pub fn mapCode(code: CInt): ([]const u8)? {
        let i: usize = 0;
        while (i < _.variant_count) {
            if (_.variants[i].code == code) {
                return _.variants[i].msg;
            }
            i += 1;
        }
        return null;
    }

    /// Formats a message for `code` into `out`, falling back to `genericMapErrorCode`.
    pub fn formatMessage(code: CInt, out: *MessageBuf): []const u8 {
        let formatter = FmtCursor.new(out);
        if (msg := _.mapCode(code)) {
            formatter.writeStr(msg);
        } else {
            formatter.writeStr(genericMapErrorCode(code));
        }
        return formatter.asStr();
    }

    /// Checks whether `code` is a WouldBlock error in this category.
    pub fn isWouldBlockCode(code: CInt): bool {
        if (wb := _.would_block_code) {
            return code == wb;
        }
        return false;
    }

    /// Converts a variant raw code into a `CustomErrorCode` bound to this category.
    pub fn makeError(code: CInt): CustomErrorCode {
        return CustomErrorCode {
            code: code,
            category_id: _.id,
            category_name: _.name,
        };
    }

    /// Formats `Display` string for a code in this category: `"<Name>(<code>): <msg>"`.
    pub fn formatDisplay(code: CInt, out: *MessageBuf): []const u8 {
        let msg_buf = newMessageBuf();
        const msg = _.formatMessage(code, &msg_buf);
        let cursor = FmtCursor.new(out);
        cursor.writeStr(_.name);
        cursor.writeByte('(');
        cursor.writeInt(code);
        cursor.writeStr("): ");
        cursor.writeStr(msg);
        return cursor.asStr();
    }

    /// Returns the number of registered variants.
    pub fn variantCount(): usize {
        return _.variant_count;
    }
}

/// Lightweight value representing a code from a `CustomCategoryDef`.
pub struct CustomErrorCode {
    pub code: CInt,
    pub category_id: u64,
    pub category_name: []const u8,

    /// Returns the raw integer code.
    pub fn rawCode(): CInt {
        return _.code;
    }

    /// Checks equality against another `CustomErrorCode` (requires same category ID and code).
    pub fn eq(other: CustomErrorCode): bool {
        return _.category_id == other.category_id && _.code == other.code;
    }

    /// Checks equality against a generic `ErrorCode`.
    pub fn eqErrorCode(other: ErrorCode): bool {
        return _.category_id == other.category().id && _.code == other.rawCode();
    }
}

// ============================================================================
// Result Helper (`type Result<T, E = ErrorCode>`)
// ============================================================================

/// Generic result container mirroring `error_code::Result<T, E = ErrorCode>`.
pub struct ErrorResult<T> {
    ok_val: T?,
    err_val: ErrorCode?,

    /// Constructs a successful `ErrorResult`.
    pub static fn ok(val: T): ErrorResult<T> {
        return ErrorResult<T> {
            ok_val: val,
            err_val: null,
        };
    }

    /// Constructs an error `ErrorResult`.
    pub static fn err(code: ErrorCode): ErrorResult<T> {
        return ErrorResult<T> {
            ok_val: null,
            err_val: code,
        };
    }

    /// Returns `true` if the result is `Ok`.
    pub fn isOk(): bool {
        return _.err_val == null;
    }

    /// Returns `true` if the result is `Err`.
    pub fn isErr(): bool {
        return _.err_val != null;
    }

    /// Returns the `Ok` value if present.
    pub fn okValue(): T? {
        return _.ok_val;
    }

    /// Returns the `ErrorCode` if present.
    pub fn errValue(): ErrorCode? {
        return _.err_val;
    }
}

// ============================================================================
// Re-exported Convenience Constructors (matching Rust crate root)
// ============================================================================

/// Helper to create a POSIX `ErrorCode`.
pub fn posixError(code: CInt): ErrorCode {
    return ErrorCode.newPosix(code);
}

/// Helper to create a System `ErrorCode`.
pub fn systemError(code: CInt): ErrorCode {
    return ErrorCode.newSystem(code);
}

/// Helper to check whether a raw POSIX code is `EAGAIN` or `EWOULDBLOCK` on a given OS family.
pub fn isWouldBlockForPlatform(code: CInt, is_windows: bool, is_darwin: bool): bool {
    if (is_windows) {
        return code == WSAEWOULDBLOCK || code == EWOULDBLOCK_WINDOWS || code == EAGAIN_WINDOWS;
    }
    if (is_darwin) {
        return code == EAGAIN_DARWIN;
    }
    return code == EAGAIN_LINUX || code == EWOULDBLOCK_LINUX;
}
