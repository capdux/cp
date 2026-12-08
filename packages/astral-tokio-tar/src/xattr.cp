// POSIX / SCHILY.xattr.* and LIBARCHIVE.xattr.* extended attribute extraction and encoding.
const std = @import("std");
import { paxExtensions, appendPaxRecord } from "./pax.cp";

pub const SCHILY_XATTR_PREFIX: []const u8 = "SCHILY.xattr.";
pub const LIBARCHIVE_XATTR_PREFIX: []const u8 = "LIBARCHIVE.xattr.";

/// A single extended filesystem attribute (`name` -> `value`) extracted from PAX headers.
pub const XattrEntry = struct {
    name: []u8,
    value: []u8,
};

/// Collection of extended attributes parsed from an entry's PAX extension records.
pub const XattrList = struct {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(XattrEntry),

    pub static fn init(allocator: std.mem.Allocator): XattrList {
        return XattrList {
            allocator: allocator,
            items: std.ArrayListUnmanaged(XattrEntry).empty,
        };
    }

    pub fn deinit(*_) {
        for (e in _.items.items) {
            _.allocator.free(e.name);
            _.allocator.free(e.value);
        }
        _.items.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (e in _.items.items) {
            if (std.mem.eql(u8, e.name, name)) return e.value;
        }
        return null;
    }

    pub fn set(*_, name: []const u8, value: []const u8): !void {
        for (i in 0.._.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i].name, name)) {
                const new_val = _.allocator.dupe(u8, value)?;
                _.allocator.free(_.items.items[i].value);
                _.items.items[i].value = new_val;
                return;
            }
        }
        const n = _.allocator.dupe(u8, name)?;
        errdefer _.allocator.free(n);
        const v = _.allocator.dupe(u8, value)?;
        errdefer _.allocator.free(v);
        _.items.append(_.allocator, XattrEntry { name: n, value: v })?;
    }

    /// Parses all `SCHILY.xattr.*` and `LIBARCHIVE.xattr.*` entries from a raw PAX block.
    pub static fn parseFromPax(allocator: std.mem.Allocator, pax_raw: []const u8): !XattrList {
        let list = XattrList.init(allocator);
        errdefer list.deinit();

        let it = paxExtensions(pax_raw);
        while (ext := it.next()?) {
            const k = ext.keyBytes();
            const v = ext.valueBytes();
            if (std.mem.startsWith(u8, k, SCHILY_XATTR_PREFIX)) {
                const attr_name = k[SCHILY_XATTR_PREFIX.len..];
                if (attr_name.len > 0) {
                    list.set(attr_name, v)?;
                }
            } else if (std.mem.startsWith(u8, k, LIBARCHIVE_XATTR_PREFIX)) {
                const enc_name = k[LIBARCHIVE_XATTR_PREFIX.len..];
                if (enc_name.len > 0) {
                    const dec_name = percentDecode(allocator, enc_name)?;
                    defer allocator.free(dec_name);
                    list.set(dec_name, v)?;
                }
            }
        }

        return list;
    }

    /// Serializes all xattrs into `SCHILY.xattr.<name>` PAX records.
    pub fn encodeToPax(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);

        for (e in _.items.items) {
            let key_buf = std.ArrayListUnmanaged(u8).empty;
            defer key_buf.deinit(allocator);
            key_buf.appendSlice(allocator, SCHILY_XATTR_PREFIX)?;
            key_buf.appendSlice(allocator, e.name)?;
            appendPaxRecord(allocator, &out, key_buf.items, e.value)?;
        }

        return out.toOwnedSlice(allocator);
    }
};

fn hexVal(ch: u8): u8? {
    if (ch >= '0' and ch <= '9') return ch - '0';
    if (ch >= 'a' and ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' and ch <= 'F') return ch - 'A' + 10;
    return null;
}

/// Decodes `%XX` percent-encoded attribute names used in `LIBARCHIVE.xattr.*` keys.
pub fn percentDecode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' and i + 2 < input.len) {
            if (hi := hexVal(input[i + 1])) {
                if (lo := hexVal(input[i + 2])) {
                    out.append(allocator, (hi << 4) | lo)?;
                    i += 3;
                    continue;
                }
            }
        }
        out.append(allocator, input[i])?;
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}
