// packages/actix-router/src/quoter.cp — Partial percent-decoding Quoter and Url wrapper
// Ported 1:1 from actix-router 0.5.6 `src/quoter.rs` & `src/url.rs`

/// 128-bit ASCII bitmap for O(1) protected-character lookup.
pub struct AsciiBitmap {
    /// 16 bytes = 128 bits covering ASCII `0..128`.
    pub array: [16]u8,

    /// Construct an empty bitmap (all bits cleared).
    pub static fn default(): AsciiBitmap {
        return AsciiBitmap { array: [0; 16] };
    }

    /// Set the bit for ASCII byte `ch` (`0..128`) to `true`.
    pub fn setBit(*_, ch: u8) {
        if (ch >= 128) return;
        const idx = usize(ch >> 3);
        const shift: u3 = (ch & 0b111) as u3;
        _.array[idx] = _.array[idx] | ((1 as u8) << shift);
    }

    /// Return `true` if the bit for ASCII byte `ch` (`0..128`) is set.
    pub fn bitAt(ch: u8): bool {
        if (ch >= 128) return false;
        const idx = usize(ch >> 3);
        const shift: u3 = (ch & 0b111) as u3;
        return (_.array[idx] & ((1 as u8) << shift)) != 0;
    }
}

/// Decode a single ASCII hex digit (`0-9`, `a-f`, `A-F`) to `0..15`, or `null` if invalid.
fn hexDigit(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return (c - 'a') + 10;
    if (c >= 'A' && c <= 'F') return (c - 'A') + 10;
    return null;
}

/// Decode an ASCII hex-encoded pair to a byte.
///
/// Returns `null` if either byte is not a valid hexadecimal digit.
/// - `('3', '0') => 0x30 ('0')`
/// - `('4', '1') => 0x41 ('A')`
/// - `('6', '1') => 0x61 ('a')`
pub fn hexPairToChar(d1: u8, d2: u8): u8? {
    const hi = hexDigit(d1);
    const lo = hexDigit(d2);
    if (hi == null || lo == null) return null;
    return (hi.? << 4) | lo.?;
}

/// Result of scanning for the next decodable `%XX` escape sequence.
struct NextEscape {
    /// Bytes preceding the `%XX` escape.
    prefix: []const u8,
    /// Decoded byte value.
    decoded: u8,
    /// Remaining bytes after the `%XX` escape.
    rest: []const u8,
}

/// Partial percent-decoding.
///
/// Performs percent-decoding on a byte slice while selectively skipping
/// escape sequences whose decoded ASCII byte is in the protected set.
pub struct Quoter {
    /// Bitmap of protected ASCII bytes (`0..128`) that must NOT be decoded.
    protected_table: AsciiBitmap,

    /// Construct a new `Quoter` given a set of protected ASCII bytes.
    ///
    /// The first argument (`_unused`) is ignored and kept for upstream API parity.
    pub static fn new(_unused: []const u8, protected: []const u8): Quoter {
        let table = AsciiBitmap.default();
        let i: usize = 0;
        while (i < protected.len) {
            table.setBit(protected[i]);
            i += 1;
        }
        return Quoter { protected_table: table };
    }

    /// Construct the default URL quoter protecting `%/+` (matches `DEFAULT_QUOTER`).
    pub static fn defaultUrl(): Quoter {
        return Quoter.new("", "%/+");
    }

    /// Construct a full percent-decoding quoter with no protected characters (`FULL_QUOTER`).
    pub static fn full(): Quoter {
        return Quoter.new("", "");
    }

    /// Find the next decodable `%XX` sequence in `val`.
    fn decodeNext(val: []const u8): NextEscape? {
        let i: usize = 0;
        while (i + 2 < val.len) {
            if (val[i] == '%') {
                const ch_opt = hexPairToChar(val[i + 1], val[i + 2]);
                if (ch := ch_opt) {
                    const is_protected = (ch < 128) && _.protected_table.bitAt(ch);
                    if (!is_protected) {
                        return NextEscape {
                            prefix: val[0..i],
                            decoded: ch,
                            rest: val[i + 3..val.len],
                        };
                    }
                }
            }
            i += 1;
        }
        return null;
    }

    /// Partially percent-decode `val` into caller-supplied buffer `dst`.
    ///
    /// Returns `null` when no modification was required (zero-copy fast path),
    /// or `Some(written_len)` when at least one `%XX` escape was decoded.
    /// Returns `null` if `dst` is too small.
    pub fn requoteInto(val: []const u8, dst: []u8): usize? {
        const first_opt = _.decodeNext(val);
        if (first_opt == null) return null;
        const first = first_opt.?;

        let pos: usize = 0;
        if (pos + first.prefix.len + 1 > dst.len) return null;
        let k: usize = 0;
        while (k < first.prefix.len) {
            dst[pos + k] = first.prefix[k];
            k += 1;
        }
        pos += first.prefix.len;
        dst[pos] = first.decoded;
        pos += 1;

        let remaining = first.rest;
        while (true) {
            const next_opt = _.decodeNext(remaining);
            if (next_opt == null) break;
            const next = next_opt.?;
            if (pos + next.prefix.len + 1 > dst.len) return null;
            k = 0;
            while (k < next.prefix.len) {
                dst[pos + k] = next.prefix[k];
                k += 1;
            }
            pos += next.prefix.len;
            dst[pos] = next.decoded;
            pos += 1;
            remaining = next.rest;
        }

        if (pos + remaining.len > dst.len) return null;
        k = 0;
        while (k < remaining.len) {
            dst[pos + k] = remaining[k];
            k += 1;
        }
        pos += remaining.len;
        return pos;
    }

    /// Partially percent-decode `val`, allocating a new owned slice on the heap if modified.
    ///
    /// Returns `null` when no modification to `val` was required.
    pub fn requote(val: []const u8): ([]u8)? {
        const first_opt = _.decodeNext(val);
        if (first_opt == null) return null;
        const alloc = std.heap.page_allocator;
        let buf = unsafe { alloc.alloc(u8, val.len) } catch return null;
        const n_opt = _.requoteInto(val, buf);
        if (n := n_opt) {
            return buf[0..n];
        }
        unsafe { alloc.free(buf); }
        return null;
    }
}

/// URL wrapper storing the raw URI path alongside an optional percent-decoded path.
pub struct Url {
    /// Raw URI string.
    pub raw_uri: []const u8,
    /// Optional decoded path buffer (max 1024 bytes inline for zero-heap fast path).
    decoded_buf: [1024]u8,
    /// Active length of `decoded_buf`.
    decoded_len: usize,
    /// Whether `decoded_buf` contains a modified decoded path.
    has_decoded: bool,

    /// Construct a `Url` from a raw URI path using the default quoter (`%/+` protected).
    pub static fn new(uri_path: []const u8): Url {
        const q = Quoter.defaultUrl();
        return Url.newWithQuoter(uri_path, q);
    }

    /// Construct a `Url` from a raw URI path using a custom `Quoter`.
    pub static fn newWithQuoter(uri_path: []const u8, quoter: Quoter): Url {
        let u = Url {
            raw_uri: uri_path,
            decoded_buf: [0; 1024],
            decoded_len: 0,
            has_decoded: false,
        };
        if (n := quoter.requoteInto(uri_path, u.decoded_buf[0..1024])) {
            u.decoded_len = n;
            u.has_decoded = true;
        }
        return u;
    }

    /// Returns the raw URI string.
    pub fn uri(): []const u8 {
        return _.raw_uri;
    }

    /// Returns the decoded path (or original URI if no decoding was needed).
    pub fn path(): []const u8 {
        if (_.has_decoded) {
            return _.decoded_buf[0.._.decoded_len];
        }
        return _.raw_uri;
    }

    /// Update the URL with a new URI path using the default quoter.
    pub fn update(*_, uri_path: []const u8) {
        const q = Quoter.defaultUrl();
        _.updateWithQuoter(uri_path, q);
    }

    /// Update the URL with a new URI path using a custom `Quoter`.
    pub fn updateWithQuoter(*_, uri_path: []const u8, quoter: Quoter) {
        _.raw_uri = uri_path;
        _.decoded_len = 0;
        _.has_decoded = false;
        if (n := quoter.requoteInto(uri_path, _.decoded_buf[0..1024])) {
            _.decoded_len = n;
            _.has_decoded = true;
        }
    }
}
