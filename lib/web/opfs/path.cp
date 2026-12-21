// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-opfs/src/path.rs | Synced: 2026-12-03
// Origin isolation key sanitization, strict WHATWG File System Access name validation,
// path traversal defense, and virtual OpfsPath operations.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { OpfsError } from "./types.cp";

pub const MAX_NAME_LEN: usize = 255;

/// Strict validation of a single OPFS entry name.
/// Rejects empty strings, ".", "..", '/', '\', NUL (0x00), control chars (< 0x20), and > 255 bytes.
pub fn validateName(name: []const u8): void! {
    if (name.len == 0 || name.len > MAX_NAME_LEN) {
        return OpfsError.InvalidName;
    }
    if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) {
        return OpfsError.InvalidName;
    }
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        const ch = name[i];
        if (ch == '/' || ch == '\\' || ch == 0 || ch < 0x20) {
            return OpfsError.InvalidName;
        }
    }
}

/// Hash an arbitrary origin string (e.g. "https://example.com:8443") into a safe
/// deterministic sandbox directory name ("origin_<16-hex>") immune to path traversal.
pub fn sanitizeOriginKey(alloc: std.mem.Allocator, origin: []const u8): []u8! {
    if (origin.len == 0) {
        return OpfsError.SecurityError;
    }
    // Reject NUL bytes in origin identifier.
    let i: usize = 0;
    while (i < origin.len) : (i += 1) {
        if (origin[i] == 0) return OpfsError.SecurityError;
    }
    // FNV-1a 64-bit hash + length mixing for collision resistance.
    let h: u64 = 0xcbf29ce484222325;
    let j: usize = 0;
    while (j < origin.len) : (j += 1) {
        h ^= @as(u64, origin[j]);
        h = h *% 0x100000001b3;
    }
    h ^= @as(u64, origin.len);
    h = h *% 0x100000001b3;

    let h2: u64 = 0x84222325cbf29ce4;
    let k: usize = origin.len;
    while (k > 0) {
        k -= 1;
        h2 ^= @as(u64, origin[k]);
        h2 = h2 *% 0x100000001b3;
    }

    const hex_chars = "0123456789abcdef";
    let out = unsafe { alloc.alloc(u8, 7 + 32) } catch return OpfsError.OutOfMemory;
    std.mem.copyForwards(u8, out[0..7], "origin_");
    let b: usize = 0;
    while (b < 16) : (b += 1) {
        const shift: u6 = @intCast((15 - b) * 4);
        const idx1: usize = @intCast((h >> shift) & 0xF);
        const idx2: usize = @intCast((h2 >> shift) & 0xF);
        out[7 + b] = hex_chars[idx1];
        out[23 + b] = hex_chars[idx2];
    }
    return out;
}

/// Validated virtual path relative to an Origin's OPFS sandbox root.
pub struct OpfsPath {
    pub alloc: std.mem.Allocator,
    pub components: ManagedVec<[]u8> = undefined,

    pub static fn root(alloc: std.mem.Allocator): OpfsPath {
        return OpfsPath {
            alloc: alloc,
            components: ManagedVec<[]u8>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.components.items.len) : (i += 1) {
            if (_.components.items[i].len > 0) {
                unsafe {
                    _.alloc.free(_.components.items[i]);
                }
            }
        }
        _.components.deinit();
    }

    pub fn clone(): OpfsPath! {
        let out = OpfsPath.root(_.alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.components.items.len) : (i += 1) {
            const dup = unsafe { _.alloc.dupe(u8, _.components.items[i]) } catch return OpfsError.OutOfMemory;
            out.components.push(dup) catch {
                unsafe {
                    _.alloc.free(dup);
                }
                return OpfsError.OutOfMemory;
            };
        }
        return out;
    }

    pub fn isRoot(): bool {
        return _.components.items.len == 0;
    }

    pub fn name(): []const u8 {
        if (_.components.items.len == 0) return "";
        return _.components.items[_.components.items.len - 1];
    }

    pub fn child(child_name: []const u8): OpfsPath! {
        validateName(child_name)?;
        let out = _.clone()?;
        errdefer out.deinit();
        const dup = unsafe { _.alloc.dupe(u8, child_name) } catch return OpfsError.OutOfMemory;
        out.components.push(dup) catch {
            unsafe {
                _.alloc.free(dup);
            }
            return OpfsError.OutOfMemory;
        };
        return out;
    }

    pub fn parent(): (OpfsPath?)! {
        if (_.components.items.len == 0) return null;
        let out = OpfsPath.root(_.alloc);
        errdefer out.deinit();
        let i: usize = 0;
        const limit = _.components.items.len - 1;
        while (i < limit) : (i += 1) {
            const dup = unsafe { _.alloc.dupe(u8, _.components.items[i]) } catch return OpfsError.OutOfMemory;
            out.components.push(dup) catch {
                unsafe {
                    _.alloc.free(dup);
                }
                return OpfsError.OutOfMemory;
            };
        }
        return out;
    }

    pub fn equals(other: *const OpfsPath): bool {
        if (_.components.items.len != other.components.items.len) return false;
        let i: usize = 0;
        while (i < _.components.items.len) : (i += 1) {
            if (!std.mem.eql(u8, _.components.items[i], other.components.items[i])) {
                return false;
            }
        }
        return true;
    }

    pub fn isAncestorOfOrEqual(other: *const OpfsPath): bool {
        if (_.components.items.len > other.components.items.len) return false;
        let i: usize = 0;
        while (i < _.components.items.len) : (i += 1) {
            if (!std.mem.eql(u8, _.components.items[i], other.components.items[i])) {
                return false;
            }
        }
        return true;
    }

    /// Return relative components from `this` to `descendant`, or null if not a descendant/equal.
    pub fn resolveRelative(alloc: std.mem.Allocator, descendant: *const OpfsPath): ([][]u8)?! {
        if (!_.isAncestorOfOrEqual(descendant)) return null;
        const diff = descendant.components.items.len - _.components.items.len;
        let out = unsafe { alloc.alloc([]u8, diff) } catch return OpfsError.OutOfMemory;
        let i: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < i) : (j += 1) {
                unsafe {
                    alloc.free(out[j]);
                }
            }
            unsafe {
                alloc.free(out);
            }
        }
        while (i < diff) : (i += 1) {
            out[i] = unsafe { alloc.dupe(u8, descendant.components.items[_.components.items.len + i]) } catch return OpfsError.OutOfMemory;
        }
        return out;
    }

    /// Canonical virtual display path, e.g. "/" or "/dir/file.txt".
    pub fn display(alloc: std.mem.Allocator): []u8! {
        if (_.components.items.len == 0) {
            let root_out = OwnedBytes.fromSlice(alloc, "/") catch return OpfsError.OutOfMemory;
            return root_out.toOwnedSlice() catch return OpfsError.OutOfMemory;
        }
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.components.items.len) : (i += 1) {
            total += 1 + _.components.items[i].len;
        }
        let out = OwnedBytes.init(alloc);
        out.reserve(total) catch return OpfsError.OutOfMemory;
        let j: usize = 0;
        while (j < _.components.items.len) : (j += 1) {
            out.appendByte('/') catch return OpfsError.OutOfMemory;
            out.appendSlice(_.components.items[j]) catch return OpfsError.OutOfMemory;
        }
        return out.toOwnedSlice() catch return OpfsError.OutOfMemory;
    }

    /// Resolve this virtual path inside `origin_data_root` with defense-in-depth validation.
    pub fn toHostPath(alloc: std.mem.Allocator, origin_data_root: []const u8): []u8! {
        let total: usize = origin_data_root.len;
        let i: usize = 0;
        while (i < _.components.items.len) : (i += 1) {
            validateName(_.components.items[i])?;
            total += 1 + _.components.items[i].len;
        }
        let out = OwnedBytes.init(alloc);
        out.reserve(total) catch return OpfsError.OutOfMemory;
        out.appendSlice(origin_data_root) catch return OpfsError.OutOfMemory;
        let j: usize = 0;
        while (j < _.components.items.len) : (j += 1) {
            out.appendByte('/') catch return OpfsError.OutOfMemory;
            out.appendSlice(_.components.items[j]) catch return OpfsError.OutOfMemory;
        }
        // Final containment check: host path must strictly start with origin_data_root.
        if (!std.mem.startsWith(u8, out.asSlice(), origin_data_root)) {
            return OpfsError.SecurityError;
        }
        return out.toOwnedSlice() catch return OpfsError.OutOfMemory;
    }
}
