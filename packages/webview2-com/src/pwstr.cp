// UTF-16 PWSTR / PCWSTR and CoTaskMemAlloc RAII wrappers (ported from webview2-com/src/pwstr.rs)
const std = @import("std");
import { WebView2Error } from "./error.cp";

/// Constant view over a null-terminated UTF-16 string buffer (analogous to Win32 PCWSTR).
pub struct Pcwstr {
    pub units: ([]const u16)?,

    pub static fn nullPtr(): Pcwstr {
        return Pcwstr { units: null };
    }

    pub static fn fromSlice(units: []const u16): Pcwstr {
        return Pcwstr { units: units };
    }

    pub fn isNull(): bool {
        return _.units == null;
    }

    /// Equivalent to Win32 lstrlenW: returns length in UTF-16 code units before the first NUL.
    pub fn lenW(): usize {
        if (slice := _.units) {
            let i: usize = 0;
            while (i < slice.len) {
                if (slice[i] == 0) return i;
                i += 1;
            }
            return slice.len;
        }
        return 0;
    }

    pub fn isEmpty(): bool {
        return _.lenW() == 0;
    }

    pub fn codeUnits(): []const u16 {
        if (slice := _.units) {
            return slice[0.._.lenW()];
        }
        return &.{};
    }
}

/// Mutable view over a null-terminated UTF-16 string buffer (analogous to Win32 PWSTR).
pub struct Pwstr {
    pub units: ([]u16)?,

    pub static fn nullPtr(): Pwstr {
        return Pwstr { units: null };
    }

    pub static fn fromSlice(units: []u16): Pwstr {
        return Pwstr { units: units };
    }

    pub fn isNull(): bool {
        return _.units == null;
    }

    pub fn asPcwstr(): Pcwstr {
        if (slice := _.units) {
            return Pcwstr { units: slice };
        }
        return Pcwstr.nullPtr();
    }

    pub fn lenW(): usize {
        return _.asPcwstr().lenW();
    }

    pub fn capacityW(): usize {
        if (slice := _.units) return slice.len;
        return 0;
    }

    pub fn free(*_, allocator: std.mem.Allocator) {
        if (slice := _.units) {
            allocator.free(slice);
            _.units = null;
        }
    }
}

/// Constant guard tied to the lifetime of a CoTaskMemPwstr.
pub struct CoTaskMemRef {
    pub inner: Pcwstr,

    pub fn asPcwstr(): Pcwstr {
        return _.inner;
    }

    pub fn isNull(): bool {
        return _.inner.isNull();
    }

    pub fn lenW(): usize {
        return _.inner.lenW();
    }
}

/// Mutable guard tied to the lifetime of a CoTaskMemPwstr.
pub struct CoTaskMemMut {
    pub inner: Pwstr,

    pub fn asPwstr(): Pwstr {
        return _.inner;
    }

    pub fn isNull(): bool {
        return _.inner.isNull();
    }
}

/// RAII holder for a PWSTR allocated with CoTaskMemAlloc and freed with CoTaskMemFree.
pub struct CoTaskMemPwstr {
    pub ptr: Pwstr,
    pub owned: bool,

    pub static fn empty(): CoTaskMemPwstr {
        return CoTaskMemPwstr {
            ptr: Pwstr.nullPtr(),
            owned: false,
        };
    }

    pub static fn fromPwstr(raw: Pwstr): CoTaskMemPwstr {
        return CoTaskMemPwstr {
            ptr: raw,
            owned: !raw.isNull(),
        };
    }

    pub static fn fromStr(allocator: std.mem.Allocator, value: []const u8): !CoTaskMemPwstr {
        if (value.len == 0) {
            return CoTaskMemPwstr.empty();
        }
        const encoded = try encodeUtf16LeNullTerminated(allocator, value);
        return CoTaskMemPwstr {
            ptr: Pwstr.fromSlice(encoded),
            owned: true,
        };
    }

    pub fn asRef(): CoTaskMemRef {
        return CoTaskMemRef { inner: _.ptr.asPcwstr() };
    }

    pub fn asMut(): CoTaskMemMut {
        return CoTaskMemMut { inner: _.ptr };
    }

    /// Hand off ownership of the PWSTR so deinit does not free it.
    pub fn take(*_): Pwstr {
        const result = _.ptr;
        _.ptr = Pwstr.nullPtr();
        _.owned = false;
        return result;
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return stringFromPcwstr(allocator, _.asRef().asPcwstr());
    }

    pub fn isNull(): bool {
        return _.ptr.isNull();
    }

    pub fn lenW(): usize {
        return _.ptr.lenW();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            _.ptr.free(allocator);
            _.owned = false;
        }
    }
}

/// Encode UTF-8 string into a NUL-terminated UTF-16 code unit buffer (handling BMP & surrogate pairs).
pub fn encodeUtf16LeNullTerminated(allocator: std.mem.Allocator, source: []const u8): ![]u16 {
    let out: std.ArrayList(u16) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < source.len) {
        const b0 = source[i];
        let cp: u32 = 0;
        let seq_len: usize = 1;

        if (b0 < 0x80) {
            cp = @as(u32, b0);
            seq_len = 1;
        } else if ((b0 & 0xE0) == 0xC0 and i + 1 < source.len) {
            cp = (@as(u32, b0 & 0x1F) << 6) | @as(u32, source[i + 1] & 0x3F);
            seq_len = 2;
        } else if ((b0 & 0xF0) == 0xE0 and i + 2 < source.len) {
            cp = (@as(u32, b0 & 0x0F) << 12) |
                (@as(u32, source[i + 1] & 0x3F) << 6) |
                @as(u32, source[i + 2] & 0x3F);
            seq_len = 3;
        } else if ((b0 & 0xF8) == 0xF0 and i + 3 < source.len) {
            cp = (@as(u32, b0 & 0x07) << 18) |
                (@as(u32, source[i + 1] & 0x3F) << 12) |
                (@as(u32, source[i + 2] & 0x3F) << 6) |
                @as(u32, source[i + 3] & 0x3F);
            seq_len = 4;
        } else {
            cp = 0xFFFD;
            seq_len = 1;
        }

        if (cp <= 0xFFFF) {
            try out.append(allocator, @truncate(cp));
        } else {
            const adjusted = cp - 0x10000;
            const high: u16 = @truncate(0xD800 + (adjusted >> 10));
            const low: u16 = @truncate(0xDC00 + (adjusted & 0x3FF));
            try out.append(allocator, high);
            try out.append(allocator, low);
        }
        i += seq_len;
    }

    try out.append(allocator, 0);
    return out.toOwnedSlice(allocator);
}

/// Lossy UTF-16 to UTF-8 decoder (replaces unpaired surrogates with U+FFFD).
pub fn decodeUtf16Lossy(allocator: std.mem.Allocator, units: []const u16): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < units.len) {
        const u = units[i];
        let cp: u32 = 0;

        if (u >= 0xD800 and u <= 0xDBFF) {
            if (i + 1 < units.len) {
                const next = units[i + 1];
                if (next >= 0xDC00 and next <= 0xDFFF) {
                    const hi: u32 = @as(u32, u - 0xD800);
                    const lo: u32 = @as(u32, next - 0xDC00);
                    cp = 0x10000 + (hi << 10) + lo;
                    i += 2;
                } else {
                    cp = 0xFFFD;
                    i += 1;
                }
            } else {
                cp = 0xFFFD;
                i += 1;
            }
        } else if (u >= 0xDC00 and u <= 0xDFFF) {
            cp = 0xFFFD;
            i += 1;
        } else {
            cp = @as(u32, u);
            i += 1;
        }

        if (cp < 0x80) {
            try out.append(allocator, @truncate(cp));
        } else if (cp < 0x800) {
            try out.append(allocator, @truncate(0xC0 | (cp >> 6)));
            try out.append(allocator, @truncate(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            try out.append(allocator, @truncate(0xE0 | (cp >> 12)));
            try out.append(allocator, @truncate(0x80 | ((cp >> 6) & 0x3F)));
            try out.append(allocator, @truncate(0x80 | (cp & 0x3F)));
        } else {
            try out.append(allocator, @truncate(0xF0 | (cp >> 18)));
            try out.append(allocator, @truncate(0x80 | ((cp >> 12) & 0x3F)));
            try out.append(allocator, @truncate(0x80 | ((cp >> 6) & 0x3F)));
            try out.append(allocator, @truncate(0x80 | (cp & 0x3F)));
        }
    }

    return out.toOwnedSlice(allocator);
}

/// Copy a PCWSTR from an input parameter into a newly allocated UTF-8 string.
pub fn stringFromPcwstr(allocator: std.mem.Allocator, source: Pcwstr): ![]u8 {
    if (source.isNull()) {
        return allocator.dupe(u8, "");
    }
    const len = source.lenW();
    if (len == 0) {
        return allocator.dupe(u8, "");
    }
    return decodeUtf16Lossy(allocator, source.codeUnits());
}

/// Copy a PWSTR allocated with CoTaskMemAlloc into a UTF-8 string and free the original buffer.
pub fn takePwstr(allocator: std.mem.Allocator, source: Pwstr): ![]u8 {
    let holder = CoTaskMemPwstr.fromPwstr(source);
    defer holder.deinit(allocator);
    return holder.toString(allocator);
}

/// Allocate a NUL-terminated UTF-16 PWSTR from a UTF-8 string (caller owns the returned buffer).
pub fn pwstrFromStr(allocator: std.mem.Allocator, source: []const u8): !Pwstr {
    let holder = try CoTaskMemPwstr.fromStr(allocator, source);
    return holder.take();
}

/// Compare two PCWSTR values for code-unit equality.
pub fn pcwstrEql(a: Pcwstr, b: Pcwstr): bool {
    const au = a.codeUnits();
    const bu = b.codeUnits();
    if (au.len != bu.len) return false;
    let i: usize = 0;
    while (i < au.len) {
        if (au[i] != bu[i]) return false;
        i += 1;
    }
    return true;
}
