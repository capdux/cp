// RFC 7541 Appendix A Static Table (ported from hpack.js/lib/hpack/static-table.js)
const std = @import("std");

pub struct StaticEntry {
    pub name: []const u8,
    pub value: []const u8,
    pub name_size: usize,
    pub total_size: usize,
}

pub const STATIC_TABLE_LEN: usize = 61;

pub const STATIC_TABLE: [61]StaticEntry = [
    // Index 1
    StaticEntry{
        name: ":authority",
        value: "",
        name_size: 10,
        total_size: 42,
    },
    // Index 2
    StaticEntry{
        name: ":method",
        value: "GET",
        name_size: 7,
        total_size: 42,
    },
    // Index 3
    StaticEntry{
        name: ":method",
        value: "POST",
        name_size: 7,
        total_size: 43,
    },
    // Index 4
    StaticEntry{
        name: ":path",
        value: "/",
        name_size: 5,
        total_size: 38,
    },
    // Index 5
    StaticEntry{
        name: ":path",
        value: "/index.html",
        name_size: 5,
        total_size: 48,
    },
    // Index 6
    StaticEntry{
        name: ":scheme",
        value: "http",
        name_size: 7,
        total_size: 43,
    },
    // Index 7
    StaticEntry{
        name: ":scheme",
        value: "https",
        name_size: 7,
        total_size: 44,
    },
    // Index 8
    StaticEntry{
        name: ":status",
        value: "200",
        name_size: 7,
        total_size: 42,
    },
    // Index 9
    StaticEntry{
        name: ":status",
        value: "204",
        name_size: 7,
        total_size: 42,
    },
    // Index 10
    StaticEntry{
        name: ":status",
        value: "206",
        name_size: 7,
        total_size: 42,
    },
    // Index 11
    StaticEntry{
        name: ":status",
        value: "304",
        name_size: 7,
        total_size: 42,
    },
    // Index 12
    StaticEntry{
        name: ":status",
        value: "400",
        name_size: 7,
        total_size: 42,
    },
    // Index 13
    StaticEntry{
        name: ":status",
        value: "404",
        name_size: 7,
        total_size: 42,
    },
    // Index 14
    StaticEntry{
        name: ":status",
        value: "500",
        name_size: 7,
        total_size: 42,
    },
    // Index 15
    StaticEntry{
        name: "accept-charset",
        value: "",
        name_size: 14,
        total_size: 46,
    },
    // Index 16
    StaticEntry{
        name: "accept-encoding",
        value: "gzip, deflate",
        name_size: 15,
        total_size: 60,
    },
    // Index 17
    StaticEntry{
        name: "accept-language",
        value: "",
        name_size: 15,
        total_size: 47,
    },
    // Index 18
    StaticEntry{
        name: "accept-ranges",
        value: "",
        name_size: 13,
        total_size: 45,
    },
    // Index 19
    StaticEntry{
        name: "accept",
        value: "",
        name_size: 6,
        total_size: 38,
    },
    // Index 20
    StaticEntry{
        name: "access-control-allow-origin",
        value: "",
        name_size: 27,
        total_size: 59,
    },
    // Index 21
    StaticEntry{
        name: "age",
        value: "",
        name_size: 3,
        total_size: 35,
    },
    // Index 22
    StaticEntry{
        name: "allow",
        value: "",
        name_size: 5,
        total_size: 37,
    },
    // Index 23
    StaticEntry{
        name: "authorization",
        value: "",
        name_size: 13,
        total_size: 45,
    },
    // Index 24
    StaticEntry{
        name: "cache-control",
        value: "",
        name_size: 13,
        total_size: 45,
    },
    // Index 25
    StaticEntry{
        name: "content-disposition",
        value: "",
        name_size: 19,
        total_size: 51,
    },
    // Index 26
    StaticEntry{
        name: "content-encoding",
        value: "",
        name_size: 16,
        total_size: 48,
    },
    // Index 27
    StaticEntry{
        name: "content-language",
        value: "",
        name_size: 16,
        total_size: 48,
    },
    // Index 28
    StaticEntry{
        name: "content-length",
        value: "",
        name_size: 14,
        total_size: 46,
    },
    // Index 29
    StaticEntry{
        name: "content-location",
        value: "",
        name_size: 16,
        total_size: 48,
    },
    // Index 30
    StaticEntry{
        name: "content-range",
        value: "",
        name_size: 13,
        total_size: 45,
    },
    // Index 31
    StaticEntry{
        name: "content-type",
        value: "",
        name_size: 12,
        total_size: 44,
    },
    // Index 32
    StaticEntry{
        name: "cookie",
        value: "",
        name_size: 6,
        total_size: 38,
    },
    // Index 33
    StaticEntry{
        name: "date",
        value: "",
        name_size: 4,
        total_size: 36,
    },
    // Index 34
    StaticEntry{
        name: "etag",
        value: "",
        name_size: 4,
        total_size: 36,
    },
    // Index 35
    StaticEntry{
        name: "expect",
        value: "",
        name_size: 6,
        total_size: 38,
    },
    // Index 36
    StaticEntry{
        name: "expires",
        value: "",
        name_size: 7,
        total_size: 39,
    },
    // Index 37
    StaticEntry{
        name: "from",
        value: "",
        name_size: 4,
        total_size: 36,
    },
    // Index 38
    StaticEntry{
        name: "host",
        value: "",
        name_size: 4,
        total_size: 36,
    },
    // Index 39
    StaticEntry{
        name: "if-match",
        value: "",
        name_size: 8,
        total_size: 40,
    },
    // Index 40
    StaticEntry{
        name: "if-modified-since",
        value: "",
        name_size: 17,
        total_size: 49,
    },
    // Index 41
    StaticEntry{
        name: "if-none-match",
        value: "",
        name_size: 13,
        total_size: 45,
    },
    // Index 42
    StaticEntry{
        name: "if-range",
        value: "",
        name_size: 8,
        total_size: 40,
    },
    // Index 43
    StaticEntry{
        name: "if-unmodified-since",
        value: "",
        name_size: 19,
        total_size: 51,
    },
    // Index 44
    StaticEntry{
        name: "last-modified",
        value: "",
        name_size: 13,
        total_size: 45,
    },
    // Index 45
    StaticEntry{
        name: "link",
        value: "",
        name_size: 4,
        total_size: 36,
    },
    // Index 46
    StaticEntry{
        name: "location",
        value: "",
        name_size: 8,
        total_size: 40,
    },
    // Index 47
    StaticEntry{
        name: "max-forwards",
        value: "",
        name_size: 12,
        total_size: 44,
    },
    // Index 48
    StaticEntry{
        name: "proxy-authenticate",
        value: "",
        name_size: 18,
        total_size: 50,
    },
    // Index 49
    StaticEntry{
        name: "proxy-authorization",
        value: "",
        name_size: 19,
        total_size: 51,
    },
    // Index 50
    StaticEntry{
        name: "range",
        value: "",
        name_size: 5,
        total_size: 37,
    },
    // Index 51
    StaticEntry{
        name: "referer",
        value: "",
        name_size: 7,
        total_size: 39,
    },
    // Index 52
    StaticEntry{
        name: "refresh",
        value: "",
        name_size: 7,
        total_size: 39,
    },
    // Index 53
    StaticEntry{
        name: "retry-after",
        value: "",
        name_size: 11,
        total_size: 43,
    },
    // Index 54
    StaticEntry{
        name: "server",
        value: "",
        name_size: 6,
        total_size: 38,
    },
    // Index 55
    StaticEntry{
        name: "set-cookie",
        value: "",
        name_size: 10,
        total_size: 42,
    },
    // Index 56
    StaticEntry{
        name: "strict-transport-security",
        value: "",
        name_size: 25,
        total_size: 57,
    },
    // Index 57
    StaticEntry{
        name: "transfer-encoding",
        value: "",
        name_size: 17,
        total_size: 49,
    },
    // Index 58
    StaticEntry{
        name: "user-agent",
        value: "",
        name_size: 10,
        total_size: 42,
    },
    // Index 59
    StaticEntry{
        name: "vary",
        value: "",
        name_size: 4,
        total_size: 36,
    },
    // Index 60
    StaticEntry{
        name: "via",
        value: "",
        name_size: 3,
        total_size: 35,
    },
    // Index 61
    StaticEntry{
        name: "www-authenticate",
        value: "",
        name_size: 16,
        total_size: 48,
    },
];

/// Look up a 1-based static table index (1..=61).
pub fn lookupStatic(index: usize): StaticEntry? {
    if (index == 0 || index > STATIC_TABLE_LEN) return null;
    return STATIC_TABLE[index - 1];
}

/// Reverse lookup in static table.
/// Returns positive 1-based index for exact (name, value) match,
/// negative 1-based index for name-only match, or 0 if not found.
pub fn reverseLookupStatic(name: []const u8, value: []const u8): isize {
    let name_match: isize = 0;
    for (i of 0..STATIC_TABLE_LEN) {
        const entry = STATIC_TABLE[i];
        if (std.mem.eql(u8, entry.name, name)) {
            if (std.mem.eql(u8, entry.value, value)) {
                return (i + 1) as isize;
            }
            if (name_match == 0) {
                name_match = -((i + 1) as isize);
            }
        }
    }
    return name_match;
}

/// Find the first 1-based static index matching `name`, or 0 if absent.
pub fn findStaticNameIndex(name: []const u8): usize {
    for (i of 0..STATIC_TABLE_LEN) {
        if (std.mem.eql(u8, STATIC_TABLE[i].name, name)) return i + 1;
    }
    return 0;
}
