// W3C Baggage API: Baggage, BaggageMetadata, percent-encoding, header codec.
// Port of crates.io/opentelemetry_api/src/baggage.rs.

pub const MAX_KEY_VALUE_PAIRS: usize = 180;
pub const MAX_BYTES_FOR_ONE_PAIR: usize = 4096;
pub const MAX_LEN_OF_ALL_PAIRS: usize = 8192;

/// Optional metadata properties attached to a W3C Baggage list-member.
pub struct BaggageMetadata {
    pub raw: string,

    pub static fn empty(): BaggageMetadata {
        return BaggageMetadata { raw: "" };
    }

    pub static fn from(raw: string): BaggageMetadata {
        return BaggageMetadata { raw: std.mem.trim(u8, raw, " \t") };
    }

    pub fn asStr(): string {
        return _.raw;
    }

    pub fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    pub fn eq(other: BaggageMetadata): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }
}

/// A single W3C Baggage member `(key, value, metadata)`.
pub struct BaggageMember {
    pub key: string,
    pub value: string,
    pub metadata: BaggageMetadata,

    pub fn byteLen(): usize {
        let base: usize = _.key.len + 1 + _.value.len;
        if (!_.metadata.isEmpty()) {
            return base + 1 + _.metadata.raw.len;
        }
        return base;
    }
}

/// W3C Baggage container propagating application key-value pairs across process boundaries.
pub struct Baggage {
    pub members: std.ArrayListUnmanaged(BaggageMember),

    pub static fn empty(): Baggage {
        return Baggage {
            members: std.ArrayListUnmanaged(BaggageMember).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.members.deinit(allocator);
    }

    pub fn len(): usize {
        return _.members.items.len;
    }

    pub fn isEmpty(): bool {
        return _.members.items.len == 0;
    }

    pub fn totalEncodedBytes(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.members.items.len) : (i += 1) {
            if (i > 0) { total += 1; }
            total += _.members.items[i].byteLen();
        }
        return total;
    }

    pub fn get(key: string): string? {
        let i: usize = 0;
        while (i < _.members.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.members.items[i].key, key)) {
                return _.members.items[i].value;
            }
        }
        return null;
    }

    pub fn getWithMetadata(key: string): BaggageMember? {
        let i: usize = 0;
        while (i < _.members.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.members.items[i].key, key)) {
                return _.members.items[i];
            }
        }
        return null;
    }

    /// Insert or update `(key, value)` with optional metadata, enforcing W3C Baggage limits.
    pub fn insertWithMetadata(
        *_,
        allocator: std.mem.Allocator,
        key: string,
        value: string,
        metadata: BaggageMetadata,
    ): !bool {
        let tk = std.mem.trim(u8, key, " \t");
        let tv = std.mem.trim(u8, value, " \t");
        if (tk.len == 0) { return false; }
        let entry = BaggageMember { key: tk, value: tv, metadata: metadata };
        if (entry.byteLen() > MAX_BYTES_FOR_ONE_PAIR) {
            return false;
        }
        let i: usize = 0;
        while (i < _.members.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.members.items[i].key, tk)) {
                _.members.items[i] = entry;
                return true;
            }
        }
        if (_.members.items.len >= MAX_KEY_VALUE_PAIRS) {
            return false;
        }
        let added: usize = entry.byteLen() + (if (_.members.items.len > 0) { @as(usize, 1) } else { @as(usize, 0) });
        if (_.totalEncodedBytes() + added > MAX_LEN_OF_ALL_PAIRS) {
            return false;
        }
        try _.members.append(allocator, entry);
        return true;
    }

    pub fn insert(*_, allocator: std.mem.Allocator, key: string, value: string): !bool {
        return try _.insertWithMetadata(allocator, key, value, BaggageMetadata.empty());
    }

    pub fn remove(*_, key: string): bool {
        let i: usize = 0;
        while (i < _.members.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.members.items[i].key, key)) {
                * = _.members.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    /// Parse a W3C `baggage` HTTP header (`key1=val1;prop=1,key2=val2`).
    pub static fn parseHeader(allocator: std.mem.Allocator, header: string): !Baggage {
        let bag = Baggage.empty();
        errdefer bag.deinit(allocator);
        let it = std.mem.splitScalar(u8, header, ',');
        while (part := it.next()) {
            let trimmed = std.mem.trim(u8, part, " \t");
            if (trimmed.len == 0) { continue; }
            let semi_opt = std.mem.indexOfScalar(u8, trimmed, ';');
            let kv_part = trimmed;
            let meta_part: string = "";
            if (semi := semi_opt) {
                kv_part = trimmed[0..semi];
                meta_part = trimmed[semi + 1 ..];
            }
            let eq_opt = std.mem.indexOfScalar(u8, kv_part, '=');
            if (eq_pos := eq_opt) {
                let k = std.mem.trim(u8, kv_part[0..eq_pos], " \t");
                let v = std.mem.trim(u8, kv_part[eq_pos + 1 ..], " \t");
                if (k.len > 0) {
                    * = try bag.insertWithMetadata(allocator, k, v, BaggageMetadata.from(meta_part));
                }
            }
        }
        return bag;
    }

    /// Format this Baggage into a W3C `baggage` HTTP header string.
    pub fn formatHeader(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.members.items.len) : (i += 1) {
            if (i > 0) { try out.append(allocator, ','); }
            let m = _.members.items[i];
            try out.appendSlice(allocator, m.key);
            try out.append(allocator, '=');
            try out.appendSlice(allocator, m.value);
            if (!m.metadata.isEmpty()) {
                try out.append(allocator, ';');
                try out.appendSlice(allocator, m.metadata.raw);
            }
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn cloneBaggage(allocator: std.mem.Allocator): !Baggage {
        let out = Baggage.empty();
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.members.items.len) : (i += 1) {
            try out.members.append(allocator, _.members.items[i]);
        }
        return out;
    }
}

/// Percent-encode a string for safe inclusion in W3C Baggage headers.
pub fn percentEncode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        let b: u8 = input[i];
        let safe: bool = (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9') ||
            b == '-' || b == '_' || b == '.' || b == '~';
        if (safe) {
            try out.append(allocator, b);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, hex[b >> 4]);
            try out.append(allocator, hex[b & 0x0f]);
        }
    }
    return out.toOwnedSlice(allocator);
}

fn decodeHexDigit(c: u8): u8? {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return null;
}

/// Percent-decode a W3C Baggage encoded string.
pub fn percentDecode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            if (hi := decodeHexDigit(input[i + 1])) {
                if (lo := decodeHexDigit(input[i + 2])) {
                    try out.append(allocator, (hi << 4) | lo);
                    i += 3;
                    continue;
                }
            }
        }
        try out.append(allocator, input[i]);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}
