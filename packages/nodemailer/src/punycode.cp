// packages/nodemailer/src/punycode.cp
// Complete RFC 3492 Punycode implementation (encode, decode, toASCII, toUnicode)
// migrated from nodemailer@10.6.4 `punycode/index.js`.

const std = @import("std");

pub const PUNYCODE_BASE: u32 = 36;
pub const PUNYCODE_TMIN: u32 = 1;
pub const PUNYCODE_TMAX: u32 = 26;
pub const PUNYCODE_SKEW: u32 = 38;
pub const PUNYCODE_DAMP: u32 = 700;
pub const PUNYCODE_INITIAL_BIAS: u32 = 72;
pub const PUNYCODE_INITIAL_N: u32 = 128;
pub const PUNYCODE_DELIMITER: u8 = '-';
pub const MAX_INT: u32 = 0x7FFFFFFF;

pub fn adaptBias(delta_in: u32, num_points: u32, first_time: bool): u32 {
    let delta: u32 = if (first_time) delta_in / PUNYCODE_DAMP else delta_in >> 1;
    delta += delta / num_points;
    let k: u32 = 0;
    const limit = ((PUNYCODE_BASE - PUNYCODE_TMIN) * PUNYCODE_TMAX) >> 1;
    while (delta > limit) {
        delta /= (PUNYCODE_BASE - PUNYCODE_TMIN);
        k += PUNYCODE_BASE;
    }
    return k + (((PUNYCODE_BASE - PUNYCODE_TMIN + 1) * delta) / (delta + PUNYCODE_SKEW));
}

pub fn digitToBasic(digit: u32): u8 {
    if (digit < 26) return @truncate(digit + 'a');
    return @truncate(digit - 26 + '0');
}

pub fn basicToDigit(ch: u8): u32? {
    if (ch >= 'a' and ch <= 'z') return u32(ch - 'a');
    if (ch >= 'A' and ch <= 'Z') return u32(ch - 'A');
    if (ch >= '0' and ch <= '9') return u32(ch - '0') + 26;
    return null;
}

pub fn utf8ToCodepoints(alloc: std.mem.Allocator, input: []const u8): ![]u21 {
    let out: std.ArrayList(u21) = .empty;
    errdefer out.deinit(alloc);
    let view = std.unicode.Utf8View.init(input) catch return error.InvalidUtf8;
    let it = view.iterator();
    while (cp := it.nextCodepoint()) {
        try out.append(alloc, cp);
    }
    return try out.toOwnedSlice(alloc);
}

pub fn codepointsToUtf8(alloc: std.mem.Allocator, cps: []const u21): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let buf: [4]u8 = undefined;
    for (cp of cps) {
        const n = std.unicode.utf8Encode(cp, &buf) catch return error.InvalidCodepoint;
        try out.appendSlice(alloc, buf[0..n]);
    }
    return try out.toOwnedSlice(alloc);
}

/// Encode a single Unicode label (without xn-- prefix) into RFC 3492 Punycode.
pub fn punycodeEncode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    const cps = try utf8ToCodepoints(alloc, input);
    defer alloc.free(cps);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let basic_count: u32 = 0;
    for (cp of cps) {
        if (cp < 0x80) {
            try out.append(alloc, @truncate(cp));
            basic_count += 1;
        }
    }

    let handled: u32 = basic_count;
    if (basic_count > 0) {
        try out.append(alloc, PUNYCODE_DELIMITER);
    }

    let n: u32 = PUNYCODE_INITIAL_N;
    let delta: u32 = 0;
    let bias: u32 = PUNYCODE_INITIAL_BIAS;
    const total_len: u32 = @intCast(cps.len);

    while (handled < total_len) {
        let m: u32 = MAX_INT;
        for (cp of cps) {
            const v: u32 = u32(cp);
            if (v >= n and v < m) m = v;
        }

        const h_plus_1 = handled + 1;
        if (m - n > (MAX_INT - delta) / h_plus_1) return error.Overflow;
        delta += (m - n) * h_plus_1;
        n = m;

        for (cp of cps) {
            const v: u32 = u32(cp);
            if (v < n) {
                delta += 1;
                if (delta == 0) return error.Overflow;
            }
            if (v == n) {
                let q: u32 = delta;
                let k: u32 = PUNYCODE_BASE;
                while (true) {
                    const t: u32 = if (k <= bias)
                        PUNYCODE_TMIN
                    else if (k >= bias + PUNYCODE_TMAX)
                        PUNYCODE_TMAX
                    else
                        k - bias;
                    if (q < t) break;
                    const q_minus_t = q - t;
                    const base_minus_t = PUNYCODE_BASE - t;
                    try out.append(alloc, digitToBasic(t + (q_minus_t % base_minus_t)));
                    q = q_minus_t / base_minus_t;
                    k += PUNYCODE_BASE;
                }
                try out.append(alloc, digitToBasic(q));
                bias = adaptBias(delta, handled + 1, handled == basic_count);
                delta = 0;
                handled += 1;
            }
        }
        delta += 1;
        n += 1;
    }

    return try out.toOwnedSlice(alloc);
}

/// Decode a single RFC 3492 Punycode label (without xn-- prefix) into UTF-8.
pub fn punycodeDecode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let cps: std.ArrayList(u21) = .empty;
    defer cps.deinit(alloc);

    let basic_end: usize = 0;
    if (delim := std.mem.lastIndexOfScalar(u8, input, PUNYCODE_DELIMITER)) {
        basic_end = delim;
        for (idx of 0..basic_end) {
            const ch = input[idx];
            if (ch >= 0x80) return error.InvalidInput;
            try cps.append(alloc, ch);
        }
    }

    let index: usize = if (basic_end > 0) basic_end + 1 else 0;
    if (std.mem.lastIndexOfScalar(u8, input, PUNYCODE_DELIMITER) != null and basic_end == 0) {
        index = 1;
    }

    let n: u32 = PUNYCODE_INITIAL_N;
    let i: u32 = 0;
    let bias: u32 = PUNYCODE_INITIAL_BIAS;

    while (index < input.len) {
        const old_i = i;
        let w: u32 = 1;
        let k: u32 = PUNYCODE_BASE;
        while (true) {
            if (index >= input.len) return error.InvalidInput;
            const digit = basicToDigit(input[index]) orelse return error.InvalidInput;
            index += 1;
            if (digit > (MAX_INT - i) / w) return error.Overflow;
            i += digit * w;
            const t: u32 = if (k <= bias)
                PUNYCODE_TMIN
            else if (k >= bias + PUNYCODE_TMAX)
                PUNYCODE_TMAX
            else
                k - bias;
            if (digit < t) break;
            const base_minus_t = PUNYCODE_BASE - t;
            if (w > MAX_INT / base_minus_t) return error.Overflow;
            w *= base_minus_t;
            k += PUNYCODE_BASE;
        }
        const out_len: u32 = @intCast(cps.items.len + 1);
        bias = adaptBias(i - old_i, out_len, old_i == 0);
        if (i / out_len > MAX_INT - n) return error.Overflow;
        n += i / out_len;
        i %= out_len;
        if (n > 0x10FFFF) return error.InvalidCodepoint;
        try cps.insert(alloc, usize(i), @intCast(n));
        i += 1;
    }

    return try codepointsToUtf8(alloc, cps.items);
}

pub fn hasNonAscii(s: []const u8): bool {
    for (b of s) {
        if (b >= 0x80) return true;
    }
    return false;
}

/// Convert an internationalized domain name or email address to Punycode ASCII.
pub fn punycodeToASCII(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    if (at := std.mem.lastIndexOfScalar(u8, input, '@')) {
        const local = input[0..at];
        const domain = input[at + 1 ..];
        const ascii_dom = try domainToASCII(alloc, domain);
        defer alloc.free(ascii_dom);
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, local);
        try out.append(alloc, '@');
        try out.appendSlice(alloc, ascii_dom);
        return try out.toOwnedSlice(alloc);
    }
    return try domainToASCII(alloc, input);
}

pub fn domainToASCII(alloc: std.mem.Allocator, domain: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let it = std.mem.splitScalar(u8, domain, '.');
    let first = true;
    while (label := it.next()) {
        if (!first) try out.append(alloc, '.');
        first = false;
        if (hasNonAscii(label)) {
            try out.appendSlice(alloc, "xn--");
            const enc = try punycodeEncode(alloc, label);
            defer alloc.free(enc);
            try out.appendSlice(alloc, enc);
        } else {
            for (c of label) try out.append(alloc, std.ascii.toLower(c));
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Convert a Punycode ASCII domain name or email address back to Unicode UTF-8.
pub fn punycodeToUnicode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    if (at := std.mem.lastIndexOfScalar(u8, input, '@')) {
        const local = input[0..at];
        const domain = input[at + 1 ..];
        const uni_dom = try domainToUnicode(alloc, domain);
        defer alloc.free(uni_dom);
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, local);
        try out.append(alloc, '@');
        try out.appendSlice(alloc, uni_dom);
        return try out.toOwnedSlice(alloc);
    }
    return try domainToUnicode(alloc, input);
}

pub fn domainToUnicode(alloc: std.mem.Allocator, domain: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let it = std.mem.splitScalar(u8, domain, '.');
    let first = true;
    while (label := it.next()) {
        if (!first) try out.append(alloc, '.');
        first = false;
        if (label.len >= 4 and std.ascii.eqlIgnoreCase(label[0..4], "xn--")) {
            const decoded = try punycodeDecode(alloc, label[4..]);
            defer alloc.free(decoded);
            try out.appendSlice(alloc, decoded);
        } else {
            try out.appendSlice(alloc, label);
        }
    }
    return try out.toOwnedSlice(alloc);
}
