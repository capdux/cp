// RFC 3986 Section 3.5 Fragment component (mirroring uriparse/src/fragment.rs).
const std = @import("std");
import {
    percentEncodedEquality,
    percentEncodedHash,
    normalizePercentEncoded,
    validatePercentEncodedSlice,
} from "./utility.cp";

pub error FragmentError {
    InvalidCharacter,
    InvalidPercentEncoding,
    OutOfMemory,
}

/// RFC 3986 Section 3.5 Fragment component (`*( pchar / "/" / "?" )`).
pub struct Fragment {
    pub raw: []const u8,
    pub owned: ([]u8)?,
    pub alloc: std.mem.Allocator?,
    pub normalized: bool,

    pub static fn parse(value: []const u8): FragmentError!Fragment {
        let norm = true;
        if (!validatePercentEncodedSlice(value, true, true, true, true, true, &norm)) {
            return FragmentError.InvalidCharacter;
        }
        return Fragment {
            raw: value,
            owned: null,
            alloc: null,
            normalized: norm,
        };
    }

    pub static fn empty(): Fragment {
        return Fragment { raw: "", owned: null, alloc: null, normalized: true };
    }

    pub fn deinit(*_) {
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
            _.owned = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Fragment {
        const dup = try unsafe { alloc.dupe(u8, _.raw) };
        return Fragment { raw: dup, owned: dup, alloc: alloc, normalized: _.normalized };
    }

    pub fn asStr(): []const u8 { return _.raw; }
    pub fn len(): usize { return _.raw.len; }
    pub fn isEmpty(): bool { return _.raw.len == 0; }
    pub fn isNormalized(): bool { return _.normalized; }

    pub fn normalize(*_, alloc: std.mem.Allocator): !void {
        if (_.normalized) return;
        const norm_s = try normalizePercentEncoded(alloc, _.raw, true);
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
        }
        _.raw = norm_s;
        _.owned = norm_s;
        _.alloc = alloc;
        _.normalized = true;
    }

    pub fn eql(other: Fragment): bool {
        return percentEncodedEquality(_.raw, other.raw, true);
    }

    pub fn eqlStr(s: []const u8): bool {
        return percentEncodedEquality(_.raw, s, true);
    }

    pub fn hashVal(): u64 {
        return percentEncodedHash(_.raw, true);
    }
}
