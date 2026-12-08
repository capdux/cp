// goblin/src/strtab.cp — Byte-offset based string table (ELF, Unix archives, COFF/PE)

import { GoblinError } from "./error.cp";
import { ParseOptions } from "./options.cp";
import { checkedAdd, preadDelimitedStr } from "./container.cp";

pub struct StrtabEntry {
    pub offset: usize;
    pub value: []const u8;
}

pub struct StrtabIter {
    bytes: []const u8;
    delim: u8;
    pos: usize;

    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.bytes.len) return null;
        let i: usize = _.pos;
        while (i < _.bytes.len and _.bytes[i] != _.delim) {
            i += 1;
        }
        const s = _.bytes[_.pos..i];
        if (i < _.bytes.len) {
            _.pos = i + 1;
        } else {
            _.pos = _.bytes.len;
        }
        return s;
    }
}

/// A common string table format indexed by byte offsets.
pub struct Strtab {
    pub delim: u8;
    pub bytes: []const u8;
    pub strings: std.ArrayListUnmanaged(StrtabEntry);
    pub allocator: std.mem.Allocator?;

    pub static fn empty(): Strtab {
        return Strtab{
            delim: 0,
            bytes: "",
            strings: std.ArrayListUnmanaged(StrtabEntry).empty,
            allocator: null,
        };
    }

    /// Creates a `Strtab` without preparsing.
    pub static fn init(bytes: []const u8, delim: u8): Strtab {
        return Strtab.fromSliceUnparsed(bytes, 0, bytes.len, delim);
    }

    /// Creates a `Strtab` directly from a sub-slice without preparsing.
    pub static fn fromSliceUnparsed(bytes: []const u8, offset: usize, length: usize, delim: u8): Strtab {
        const start = if (offset <= bytes.len) offset else bytes.len;
        const max_len = bytes.len - start;
        const actual = if (length <= max_len) length else max_len;
        return Strtab{
            delim: delim,
            bytes: bytes[start .. start + actual],
            strings: std.ArrayListUnmanaged(StrtabEntry).empty,
            allocator: null,
        };
    }

    /// Parses and preparses a `Strtab` from `bytes[offset..offset+length]` with strict options.
    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8, offset: usize, length: usize, delim: u8): !Strtab {
        return Strtab.parseWithOpts(allocator, bytes, offset, length, delim, ParseOptions.defaultOptions());
    }

    /// Parses a `Strtab` with configurable permissive options.
    pub static fn parseWithOpts(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        offset: usize,
        length: usize,
        delim: u8,
        opts: ParseOptions,
    ): !Strtab {
        const permissive = opts.isPermissive();

        if (offset > bytes.len) {
            if (permissive) {
                return Strtab{
                    delim: delim,
                    bytes: "",
                    strings: std.ArrayListUnmanaged(StrtabEntry).empty,
                    allocator: allocator,
                };
            }
            return GoblinError.Malformed;
        }

        let actual_len: usize = length;
        const end_opt: usize? = checkedAdd(offset, length) catch null;
        if (end_val := end_opt) {
            if (end_val > bytes.len) {
                if (permissive) {
                    actual_len = bytes.len - offset;
                } else {
                    return GoblinError.Malformed;
                }
            }
        } else {
            if (permissive) {
                actual_len = bytes.len - offset;
            } else {
                return GoblinError.Malformed;
            }
        }

        let result = Strtab.fromSliceUnparsed(bytes, offset, actual_len, delim);
        result.allocator = allocator;

        let i: usize = 0;
        while (i < result.bytes.len) {
            const entry_str = preadDelimitedStr(result.bytes, i, result.delim) catch |e| {
                if (permissive) {
                    let j: usize = i;
                    while (j < result.bytes.len and result.bytes[j] != result.delim) {
                        j += 1;
                    }
                    result.strings.append(allocator, StrtabEntry{ offset: i, value: "" }) catch return GoblinError.OutOfMemory;
                    i = j + 1;
                    continue;
                }
                return e;
            };
            result.strings.append(allocator, StrtabEntry{ offset: i, value: entry_str }) catch return GoblinError.OutOfMemory;
            i += entry_str.len + 1;
        }
        return result;
    }

    /// Preparses an entire slice as a `Strtab`.
    pub static fn newPreparsed(allocator: std.mem.Allocator, bytes: []const u8, delim: u8): !Strtab {
        return Strtab.parse(allocator, bytes, 0, bytes.len, delim);
    }

    pub fn deinit(*_) {
        if (alloc := _.allocator) {
            _.strings.deinit(alloc);
        }
        _.strings = std.ArrayListUnmanaged(StrtabEntry).empty;
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    pub fn iter(): StrtabIter {
        return StrtabIter{
            bytes: _.bytes,
            delim: _.delim,
            pos: 0,
        };
    }

    /// Safely gets a string reference starting at byte `offset` using binary search on preparsed entries,
    /// falling back to direct scan if unparsed.
    pub fn getAt(offset: usize): ([]const u8)? {
        if (offset >= _.bytes.len) return null;
        if (_.strings.items.len == 0) {
            return preadDelimitedStr(_.bytes, offset, _.delim) catch null;
        }

        // Binary search by entry offset
        let lo: usize = 0;
        let hi: usize = _.strings.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const key = _.strings.items[mid].offset;
            if (key == offset) {
                return _.strings.items[mid].value;
            } else if (key < offset) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo == 0) return null;
        const prev = _.strings.items[lo - 1];
        const rel = offset - prev.offset;
        if (rel > prev.value.len) return null;
        const sub = prev.value[rel..];
        if (!std.unicode.utf8ValidateSlice(sub)) return null;
        return sub;
    }

    /// Gets a string directly from backing bytes at `offset` (returns error on invalid UTF-8).
    pub fn get(offset: usize): !([]const u8)? {
        if (offset >= _.bytes.len) return null;
        const s = try preadDelimitedStr(_.bytes, offset, _.delim);
        return s;
    }

    /// Converts the string table to a list of string slices.
    pub fn toVec(allocator: std.mem.Allocator): !std.ArrayListUnmanaged([]const u8) {
        let out = std.ArrayListUnmanaged([]const u8).empty;
        errdefer out.deinit(allocator);
        if (_.strings.items.len > 0) {
            let idx: usize = 0;
            while (idx < _.strings.items.len) {
                out.append(allocator, _.strings.items[idx].value) catch return GoblinError.OutOfMemory;
                idx += 1;
            }
            return out;
        }
        let i: usize = 0;
        while (i < _.bytes.len) {
            const s = try preadDelimitedStr(_.bytes, i, _.delim);
            out.append(allocator, s) catch return GoblinError.OutOfMemory;
            i += s.len + 1;
        }
        return out;
    }
}
