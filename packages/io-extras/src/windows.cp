// packages/io-extras/src/windows.cp — Windows RawHandleOrSocket, BorrowedHandleOrSocket, OwnedHandleOrSocket, and Stdio console UTF-8/UTF-16 support
const std = @import("std");
import {
    RawHandle,
    RawSocket,
    INVALID_RAW_HANDLE,
    INVALID_RAW_SOCKET,
    IoError,
    IoErrorKind,
    IoCountResult,
    IoUnitResult,
    IoSlice,
    IoSliceMut,
    VirtualFdTable,
    RawFd,
} from "./types.cp";

/// Standard Windows stdio handle selector (mirrors `os::windows::stdio::Stdio`).
pub enum StdioKind {
    Stdin,
    Stdout,
    Stderr,

    /// Windows standard handle constant (`STD_INPUT_HANDLE`, `STD_OUTPUT_HANDLE`, `STD_ERROR_HANDLE`).
    pub fn stdHandleId(): i32 {
        return switch (_) {
            .Stdin => -10,
            .Stdout => -11,
            .Stderr => -12,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .Stdin => "stdin",
            .Stdout => "stdout",
            .Stderr => "stderr",
        };
    }

    pub fn isReadable(): bool {
        return _ == .Stdin;
    }

    pub fn isWriteable(): bool {
        return _ == .Stdout or _ == .Stderr;
    }
}

/// Discriminant for `RawHandleOrSocket` (mirrors `os::windows::RawEnum`).
pub enum RawHandleOrSocketKind {
    Handle,
    Socket,
    Stdio,
}

/// Windows analog for POSIX `RawFd`.
/// Can represent a Windows file/pipe `RawHandle`, a Winsock `RawSocket`, or a
/// dynamic Windows `Stdio` console stream (which may require UTF-8 <-> UTF-16 translation).
pub struct RawHandleOrSocket {
    pub kind: RawHandleOrSocketKind,
    pub handleValue: RawHandle,
    pub socketValue: RawSocket,
    pub stdioKind: StdioKind,

    /// Construct an unowned `RawHandleOrSocket` from a `RawHandle`.
    pub static fn unownedFromRawHandle(rawHandle: RawHandle): RawHandleOrSocket {
        return RawHandleOrSocket {
            kind: .Handle,
            handleValue: rawHandle,
            socketValue: INVALID_RAW_SOCKET,
            stdioKind: .Stdin,
        };
    }

    /// Construct an unowned `RawHandleOrSocket` from a `RawSocket`.
    pub static fn unownedFromRawSocket(rawSocket: RawSocket): RawHandleOrSocket {
        return RawHandleOrSocket {
            kind: .Socket,
            handleValue: INVALID_RAW_HANDLE,
            socketValue: rawSocket,
            stdioKind: .Stdin,
        };
    }

    /// Construct from a `RawHandle` (matches `FromRawHandleOrSocket::from_raw_handle_or_socket`).
    pub static fn fromRawHandle(rawHandle: RawHandle): RawHandleOrSocket {
        return RawHandleOrSocket.unownedFromRawHandle(rawHandle);
    }

    /// Construct from a `RawSocket`.
    pub static fn fromRawSocket(rawSocket: RawSocket): RawHandleOrSocket {
        return RawHandleOrSocket.unownedFromRawSocket(rawSocket);
    }

    /// Return a `RawHandleOrSocket` representing Windows stdin.
    pub static fn stdin(): RawHandleOrSocket {
        return RawHandleOrSocket {
            kind: .Stdio,
            handleValue: 0,
            socketValue: INVALID_RAW_SOCKET,
            stdioKind: .Stdin,
        };
    }

    /// Return a `RawHandleOrSocket` representing Windows stdout.
    pub static fn stdout(): RawHandleOrSocket {
        return RawHandleOrSocket {
            kind: .Stdio,
            handleValue: 1,
            socketValue: INVALID_RAW_SOCKET,
            stdioKind: .Stdout,
        };
    }

    /// Return a `RawHandleOrSocket` representing Windows stderr.
    pub static fn stderr(): RawHandleOrSocket {
        return RawHandleOrSocket {
            kind: .Stdio,
            handleValue: 2,
            socketValue: INVALID_RAW_SOCKET,
            stdioKind: .Stderr,
        };
    }

    /// Extract the underlying `RawHandle` if this is a Handle or Stdio variant.
    pub fn asRawHandle(): RawHandle? {
        return switch (_.kind) {
            .Handle => _.handleValue,
            .Stdio => _.handleValue,
            .Socket => null,
        };
    }

    /// Extract the underlying `RawSocket` if this is a Socket variant.
    pub fn asRawSocket(): RawSocket? {
        return switch (_.kind) {
            .Socket => _.socketValue,
            .Handle, .Stdio => null,
        };
    }

    /// Extract the `StdioKind` if this is a Stdio variant.
    pub fn asStdioKind(): StdioKind? {
        if (_.kind == .Stdio) return _.stdioKind;
        return null;
    }

    /// Returns true if this wraps a file/pipe handle (or stdio).
    pub fn isHandle(): bool {
        return _.kind == .Handle or _.kind == .Stdio;
    }

    /// Returns true if this wraps a socket.
    pub fn isSocket(): bool {
        return _.kind == .Socket;
    }

    /// Returns true if this wraps a dynamic stdio handle.
    pub fn isStdio(): bool {
        return _.kind == .Stdio;
    }

    /// Returns true if the underlying handle or socket is null or invalid sentinel.
    pub fn isNullOrInvalid(): bool {
        return switch (_.kind) {
            .Handle => _.handleValue == 0 or _.handleValue == INVALID_RAW_HANDLE,
            .Socket => _.socketValue == INVALID_RAW_SOCKET,
            .Stdio => false,
        };
    }

    /// Value equality comparison.
    pub fn equals(other: RawHandleOrSocket): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .Handle => _.handleValue == other.handleValue,
            .Socket => _.socketValue == other.socketValue,
            .Stdio => _.stdioKind == other.stdioKind,
        };
    }

    /// Convert to a virtual `RawFd` for portable table dispatch.
    pub fn toVirtualFd(): RawFd {
        return switch (_.kind) {
            .Handle => @intCast(_.handleValue),
            .Socket => @intCast(_.socketValue),
            .Stdio => @intCast(_.handleValue),
        };
    }
}

/// A borrowed Windows handle or socket (mirrors `os::windows::BorrowedHandleOrSocket`).
pub struct BorrowedHandleOrSocket {
    raw: RawHandleOrSocket,

    /// Borrow a `RawHandleOrSocket`.
    pub static fn borrowRaw(raw: RawHandleOrSocket): BorrowedHandleOrSocket {
        return BorrowedHandleOrSocket { raw: raw };
    }

    /// Borrow a `RawHandle`.
    pub static fn borrowHandle(rawHandle: RawHandle): BorrowedHandleOrSocket {
        return BorrowedHandleOrSocket {
            raw: RawHandleOrSocket.unownedFromRawHandle(rawHandle),
        };
    }

    /// Borrow a `RawSocket`.
    pub static fn borrowSocket(rawSocket: RawSocket): BorrowedHandleOrSocket {
        return BorrowedHandleOrSocket {
            raw: RawHandleOrSocket.unownedFromRawSocket(rawSocket),
        };
    }

    /// Borrow Windows stdin.
    pub static fn stdin(): BorrowedHandleOrSocket {
        return BorrowedHandleOrSocket { raw: RawHandleOrSocket.stdin() };
    }

    /// Borrow Windows stdout.
    pub static fn stdout(): BorrowedHandleOrSocket {
        return BorrowedHandleOrSocket { raw: RawHandleOrSocket.stdout() };
    }

    /// Borrow Windows stderr.
    pub static fn stderr(): BorrowedHandleOrSocket {
        return BorrowedHandleOrSocket { raw: RawHandleOrSocket.stderr() };
    }

    /// Extract underlying `RawHandleOrSocket`.
    pub fn asRawHandleOrSocket(): RawHandleOrSocket {
        return _.raw;
    }

    /// Extract `RawHandle` if this borrows a handle.
    pub fn asHandle(): RawHandle? {
        return _.raw.asRawHandle();
    }

    /// Extract `RawSocket` if this borrows a socket.
    pub fn asSocket(): RawSocket? {
        return _.raw.asRawSocket();
    }

    /// Clone into an owned handle/socket via the virtual descriptor table.
    pub fn tryCloneToOwned(table: *VirtualFdTable): OwnedHandleOrSocket? {
        const dupFd = table.duplicate(_.raw.toVirtualFd()) orelse return null;
        const dupVal: usize = @intCast(dupFd);
        if (_.raw.isSocket()) {
            return OwnedHandleOrSocket.fromRawSocket(dupVal);
        }
        return OwnedHandleOrSocket.fromRawHandle(dupVal);
    }

    pub fn equals(other: BorrowedHandleOrSocket): bool {
        return _.raw.equals(other.raw);
    }
}

/// An owned Windows handle or socket (mirrors `os::windows::OwnedHandleOrSocket`).
pub struct OwnedHandleOrSocket {
    raw: RawHandleOrSocket,
    closed: bool,

    /// Take ownership of a `RawHandleOrSocket`.
    pub static fn fromRawHandleOrSocket(raw: RawHandleOrSocket): OwnedHandleOrSocket {
        return OwnedHandleOrSocket { raw: raw, closed: false };
    }

    /// Take ownership of a `RawHandle`.
    pub static fn fromRawHandle(rawHandle: RawHandle): OwnedHandleOrSocket {
        return OwnedHandleOrSocket {
            raw: RawHandleOrSocket.fromRawHandle(rawHandle),
            closed: false,
        };
    }

    /// Take ownership of a `RawSocket`.
    pub static fn fromRawSocket(rawSocket: RawSocket): OwnedHandleOrSocket {
        return OwnedHandleOrSocket {
            raw: RawHandleOrSocket.fromRawSocket(rawSocket),
            closed: false,
        };
    }

    /// Borrow as `BorrowedHandleOrSocket`.
    pub fn asHandleOrSocket(): BorrowedHandleOrSocket {
        return BorrowedHandleOrSocket.borrowRaw(_.raw);
    }

    /// Inspect underlying `RawHandleOrSocket` without consuming ownership.
    pub fn asRawHandleOrSocket(): RawHandleOrSocket {
        return _.raw;
    }

    /// Release ownership and return the raw handle or socket.
    pub fn intoRawHandleOrSocket(*_): RawHandleOrSocket {
        _.closed = true;
        return _.raw;
    }

    /// Try to extract as an owned `RawHandle`, returning `null` if it is a socket.
    pub fn intoHandle(*_): RawHandle? {
        const h = _.raw.asRawHandle() orelse return null;
        _.closed = true;
        return h;
    }

    /// Try to extract as an owned `RawSocket`, returning `null` if it is a handle.
    pub fn intoSocket(*_): RawSocket? {
        const s = _.raw.asRawSocket() orelse return null;
        _.closed = true;
        return s;
    }

    /// Returns true if this owned handle has been closed or released.
    pub fn isClosed(): bool {
        return _.closed;
    }

    /// Close the underlying virtual descriptor in `table`.
    pub fn close(*_, table: *VirtualFdTable): IoUnitResult {
        if (_.closed) return IoUnitResult.failKind(.ClosedDescriptor);
        _.closed = true;
        return table.closeFd(_.raw.toVirtualFd());
    }

    /// Duplicate into another `OwnedHandleOrSocket`.
    pub fn tryClone(table: *VirtualFdTable): OwnedHandleOrSocket? {
        if (_.closed) return null;
        return _.asHandleOrSocket().tryCloneToOwned(table);
    }
}

// ============================================================================
// Windows Console UTF-8 <-> UTF-16 Codec (mirrors os/windows/stdio.rs)
// ============================================================================

/// Result of encoding UTF-8 to UTF-16 code units for Windows Console writes.
pub struct Utf16EncodeResult {
    pub unitsWritten: usize,
    pub bytesConsumed: usize,
    pub valid: bool,
}

/// Encode a UTF-8 byte slice into UTF-16 code units in `dst`, stopping cleanly
/// at code point boundaries if `dst` fills up.
pub fn encodeUtf8ToUtf16(src: []const u8, dst: []u16): Utf16EncodeResult {
    let si: usize = 0;
    let di: usize = 0;

    while (si < src.len) {
        const b0 = src[si];
        let cp: u32 = 0;
        let seqLen: usize = 1;

        if (b0 < 0x80) {
            cp = b0;
            seqLen = 1;
        } else if ((b0 & 0xE0) == 0xC0) {
            if (si + 1 >= src.len) {
                return Utf16EncodeResult { unitsWritten: di, bytesConsumed: si, valid: false };
            }
            const b1 = src[si + 1];
            if ((b1 & 0xC0) != 0x80) {
                return Utf16EncodeResult { unitsWritten: di, bytesConsumed: si, valid: false };
            }
            cp = (@as(u32, b0 & 0x1F) << 6) | @as(u32, b1 & 0x3F);
            if (cp < 0x80) {
                return Utf16EncodeResult { unitsWritten: di, bytesConsumed: si, valid: false };
            }
            seqLen = 2;
        } else if ((b0 & 0xF0) == 0xE0) {
            if (si + 2 >= src.len) {
                return Utf16EncodeResult { unitsWritten: di, bytesConsumed: si, valid: false };
            }
            const b1 = src[si + 1];
            const b2 = src[si + 2];
            if ((b1 & 0xC0) != 0x80 or (b2 & 0xC0) != 0x80) {
                return Utf16EncodeResult { unitsWritten: di, bytesConsumed: si, valid: false };
            }
            cp = (@as(u32, b0 & 0x0F) << 12) | (@as(u32, b1 & 0x3F) << 6) | @as(u32, b2 & 0x3F);
            if (cp < 0x800 or (cp >= 0xD800 and cp <= 0xDFFF)) {
                return Utf16EncodeResult { unitsWritten: di, bytesConsumed: si, valid: false };
            }
            seqLen = 3;
        } else if ((b0 & 0xF8) == 0xF0) {
            if (si + 3 >= src.len) {
                return Utf16EncodeResult { unitsWritten: di, bytesConsumed: si, valid: false };
            }
            const b1 = src[si + 1];
            const b2 = src[si + 2];
            const b3 = src[si + 3];
            if ((b1 & 0xC0) != 0x80 or (b2 & 0xC0) != 0x80 or (b3 & 0xC0) != 0x80) {
                return Utf16EncodeResult { unitsWritten: di, bytesConsumed: si, valid: false };
            }
            cp = (@as(u32, b0 & 0x07) << 18) | (@as(u32, b1 & 0x3F) << 12) | (@as(u32, b2 & 0x3F) << 6) | @as(u32, b3 & 0x3F);
            if (cp < 0x10000 or cp > 0x10FFFF) {
                return Utf16EncodeResult { unitsWritten: di, bytesConsumed: si, valid: false };
            }
            seqLen = 4;
        } else {
            return Utf16EncodeResult { unitsWritten: di, bytesConsumed: si, valid: false };
        }

        if (cp <= 0xFFFF) {
            if (di + 1 > dst.len) break;
            dst[di] = @intCast(cp);
            di += 1;
        } else {
            if (di + 2 > dst.len) break;
            const v = cp - 0x10000;
            dst[di] = @intCast(0xD800 + (v >> 10));
            dst[di + 1] = @intCast(0xDC00 + (v & 0x3FF));
            di += 2;
        }
        si += seqLen;
    }

    return Utf16EncodeResult { unitsWritten: di, bytesConsumed: si, valid: true };
}

/// Result of decoding UTF-16 code units into UTF-8 bytes for Windows Console reads.
pub struct Utf8DecodeResult {
    pub bytesWritten: usize,
    pub unitsConsumed: usize,
    pub valid: bool,
}

/// Decode a UTF-16 slice into UTF-8 bytes in `dst`, stopping cleanly if `dst` fills up.
pub fn decodeUtf16ToUtf8(src: []const u16, dst: []u8): Utf8DecodeResult {
    let si: usize = 0;
    let di: usize = 0;

    while (si < src.len) {
        const unit0: u32 = src[si];
        let cp: u32 = unit0;
        let step: usize = 1;

        if (unit0 >= 0xD800 and unit0 <= 0xDBFF) {
            if (si + 1 >= src.len) {
                return Utf8DecodeResult { bytesWritten: di, unitsConsumed: si, valid: false };
            }
            const unit1: u32 = src[si + 1];
            if (unit1 < 0xDC00 or unit1 > 0xDFFF) {
                return Utf8DecodeResult { bytesWritten: di, unitsConsumed: si, valid: false };
            }
            cp = @as(u32, 0x10000) + (((unit0 - 0xD800) << 10) | (unit1 - 0xDC00));
            step = 2;
        } else if (unit0 >= 0xDC00 and unit0 <= 0xDFFF) {
            return Utf8DecodeResult { bytesWritten: di, unitsConsumed: si, valid: false };
        }

        if (cp < 0x80) {
            if (di + 1 > dst.len) break;
            dst[di] = @intCast(cp);
            di += 1;
        } else if (cp < 0x800) {
            if (di + 2 > dst.len) break;
            dst[di] = @intCast(0xC0 | (cp >> 6));
            dst[di + 1] = @intCast(0x80 | (cp & 0x3F));
            di += 2;
        } else if (cp < 0x10000) {
            if (di + 3 > dst.len) break;
            dst[di] = @intCast(0xE0 | (cp >> 12));
            dst[di + 1] = @intCast(0x80 | ((cp >> 6) & 0x3F));
            dst[di + 2] = @intCast(0x80 | (cp & 0x3F));
            di += 3;
        } else {
            if (di + 4 > dst.len) break;
            dst[di] = @intCast(0xF0 | (cp >> 18));
            dst[di + 1] = @intCast(0x80 | ((cp >> 12) & 0x3F));
            dst[di + 2] = @intCast(0x80 | ((cp >> 6) & 0x3F));
            dst[di + 3] = @intCast(0x80 | (cp & 0x3F));
            di += 4;
        }
        si += step;
    }

    return Utf8DecodeResult { bytesWritten: di, unitsConsumed: si, valid: true };
}

/// Simulated Windows Console buffer storing UTF-16 code units and translating
/// UTF-8 reads/writes cleanly (mirrors `os/windows/stdio.rs` console semantics).
pub struct WinConsoleBuffer {
    pub kind: StdioKind,
    pub units: std.ArrayListUnmanaged(u16),
    pub readCursor: usize,
    pub allocator: std.mem.Allocator,

    pub static fn init(kind: StdioKind, allocator: std.mem.Allocator): WinConsoleBuffer {
        return WinConsoleBuffer {
            kind: kind,
            units: std.ArrayListUnmanaged(u16).empty,
            readCursor: 0,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.units.deinit(_.allocator);
    }

    /// Write UTF-8 text to the console, transcoding to UTF-16.
    pub fn writeUtf8(*_, text: []const u8): IoCountResult {
        if (!_.kind.isWriteable()) return IoCountResult.failKind(.PermissionDenied);
        if (text.len == 0) return IoCountResult.ok(0);

        let tmp: [256]u16 = std.mem.zeroes([256]u16);
        let offset: usize = 0;
        while (offset < text.len) {
            const res = encodeUtf8ToUtf16(text[offset..], tmp[0..]);
            if (!res.valid and res.bytesConsumed == 0) {
                return IoCountResult.failKind(.InvalidData);
            }
            _.units.appendSlice(_.allocator, tmp[0..res.unitsWritten]) catch {
                return IoCountResult.failKind(.OutOfMemory);
            };
            offset += res.bytesConsumed;
            if (!res.valid) {
                return IoCountResult.ok(offset);
            }
        }
        return IoCountResult.ok(offset);
    }

    /// Seed UTF-16 console input for reading.
    pub fn pushInputUtf8(*_, text: []const u8): IoCountResult {
        let tmp: [256]u16 = std.mem.zeroes([256]u16);
        let offset: usize = 0;
        while (offset < text.len) {
            const res = encodeUtf8ToUtf16(text[offset..], tmp[0..]);
            if (!res.valid and res.bytesConsumed == 0) {
                return IoCountResult.failKind(.InvalidData);
            }
            _.units.appendSlice(_.allocator, tmp[0..res.unitsWritten]) catch {
                return IoCountResult.failKind(.OutOfMemory);
            };
            offset += res.bytesConsumed;
        }
        return IoCountResult.ok(offset);
    }

    /// Read UTF-8 text from the console, transcoding from UTF-16.
    pub fn readUtf8(*_, out: []u8): IoCountResult {
        if (!_.kind.isReadable()) return IoCountResult.failKind(.PermissionDenied);
        if (_.readCursor >= _.units.items.len or out.len == 0) {
            return IoCountResult.ok(0);
        }
        const res = decodeUtf16ToUtf8(_.units.items[_.readCursor..], out);
        if (!res.valid and res.bytesWritten == 0) {
            return IoCountResult.failKind(.InvalidData);
        }
        _.readCursor += res.unitsConsumed;
        return IoCountResult.ok(res.bytesWritten);
    }

    /// Return the current UTF-16 code units stored in the console buffer.
    pub fn utf16Units(): []const u16 {
        return _.units.items;
    }

    /// Reset cursor and clear buffered console data.
    pub fn clear(*_) {
        _.units.clearRetainingCapacity();
        _.readCursor = 0;
    }
}
