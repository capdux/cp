// packages/gix-utils/src/str.cp — Unicode precomposition/decomposition utilities (mirrors gix_utils::str)

const std = @import("std");
import { CpVec } from "cap:col";

/// Owned-or-borrowed string result for zero-allocation fast paths.
pub struct CowStr {
    pub text: string = "";
    pub owned: bool = false;
    alloc: std.mem.Allocator = std.heap.page_allocator;

    pub static fn borrowed(s: string): CowStr {
        return CowStr { text: s, owned: false };
    }

    pub static fn fromOwned(alloc: std.mem.Allocator, s: string): CowStr {
        return CowStr { text: s, owned: true, alloc: alloc };
    }

    pub fn deinit(*_) {
        if (_.owned and _.text.len > 0) {
            unsafe { _.alloc.free(_.text); }
            _.text = "";
            _.owned = false;
        }
    }
}

fn isAsciiStr(s: string): bool {
    for (i of 0..s.len) {
        if (s[i] >= 0x80) return false;
    }
    return true;
}

/// Canonical composition table for common Latin/macOS filesystem NFD pairs (base + combining mark).
fn composePair(base: u21, comb: u21): u21? {
    // U+0300 GRAVE, U+0301 ACUTE, U+0302 CIRCUMFLEX, U+0303 TILDE, U+0308 DIAERESIS, U+030A RING, U+0327 CEDILLA
    if (comb == 0x0308) {
        return switch (base) {
            'A' => 0x00C4, 'E' => 0x00CB, 'I' => 0x00CF, 'O' => 0x00D6, 'U' => 0x00DC,
            'a' => 0x00E4, 'e' => 0x00EB, 'i' => 0x00EF, 'o' => 0x00F6, 'u' => 0x00FC, 'y' => 0x00FF,
            else => null,
        };
    }
    if (comb == 0x0301) {
        return switch (base) {
            'A' => 0x00C1, 'E' => 0x00C9, 'I' => 0x00CD, 'O' => 0x00D3, 'U' => 0x00DA, 'Y' => 0x00DD,
            'a' => 0x00E1, 'e' => 0x00E9, 'i' => 0x00ED, 'o' => 0x00F3, 'u' => 0x00FA, 'y' => 0x00FD,
            else => null,
        };
    }
    if (comb == 0x0300) {
        return switch (base) {
            'A' => 0x00C0, 'E' => 0x00C8, 'I' => 0x00CC, 'O' => 0x00D2, 'U' => 0x00D9,
            'a' => 0x00E0, 'e' => 0x00E8, 'i' => 0x00EC, 'o' => 0x00F2, 'u' => 0x00F9,
            else => null,
        };
    }
    if (comb == 0x0302) {
        return switch (base) {
            'A' => 0x00C2, 'E' => 0x00CA, 'I' => 0x00CE, 'O' => 0x00D4, 'U' => 0x00DB,
            'a' => 0x00E2, 'e' => 0x00EA, 'i' => 0x00EE, 'o' => 0x00F4, 'u' => 0x00FB,
            else => null,
        };
    }
    if (comb == 0x0303) {
        return switch (base) {
            'A' => 0x00C3, 'N' => 0x00D1, 'O' => 0x00D5,
            'a' => 0x00E3, 'n' => 0x00F1, 'o' => 0x00F5,
            else => null,
        };
    }
    if (comb == 0x030A) {
        return switch (base) { 'A' => 0x00C5, 'a' => 0x00E5, else => null };
    }
    if (comb == 0x0327) {
        return switch (base) { 'C' => 0x00C7, 'c' => 0x00E7, else => null };
    }
    return null;
}

struct DecompPair { base: u21; comb: u21; }

fn decomposeCodepoint(cp: u21): DecompPair? {
    return switch (cp) {
        0x00C0 => DecompPair { base: 'A', comb: 0x0300 }, 0x00C1 => DecompPair { base: 'A', comb: 0x0301 },
        0x00C2 => DecompPair { base: 'A', comb: 0x0302 }, 0x00C3 => DecompPair { base: 'A', comb: 0x0303 },
        0x00C4 => DecompPair { base: 'A', comb: 0x0308 }, 0x00C5 => DecompPair { base: 'A', comb: 0x030A },
        0x00C7 => DecompPair { base: 'C', comb: 0x0327 }, 0x00C8 => DecompPair { base: 'E', comb: 0x0300 },
        0x00C9 => DecompPair { base: 'E', comb: 0x0301 }, 0x00CA => DecompPair { base: 'E', comb: 0x0302 },
        0x00CB => DecompPair { base: 'E', comb: 0x0308 }, 0x00D1 => DecompPair { base: 'N', comb: 0x0303 },
        0x00D6 => DecompPair { base: 'O', comb: 0x0308 }, 0x00DC => DecompPair { base: 'U', comb: 0x0308 },
        0x00E0 => DecompPair { base: 'a', comb: 0x0300 }, 0x00E1 => DecompPair { base: 'a', comb: 0x0301 },
        0x00E2 => DecompPair { base: 'a', comb: 0x0302 }, 0x00E3 => DecompPair { base: 'a', comb: 0x0303 },
        0x00E4 => DecompPair { base: 'a', comb: 0x0308 }, 0x00E5 => DecompPair { base: 'a', comb: 0x030A },
        0x00E7 => DecompPair { base: 'c', comb: 0x0327 }, 0x00E8 => DecompPair { base: 'e', comb: 0x0300 },
        0x00E9 => DecompPair { base: 'e', comb: 0x0301 }, 0x00EA => DecompPair { base: 'e', comb: 0x0302 },
        0x00EB => DecompPair { base: 'e', comb: 0x0308 }, 0x00F1 => DecompPair { base: 'n', comb: 0x0303 },
        0x00F6 => DecompPair { base: 'o', comb: 0x0308 }, 0x00FC => DecompPair { base: 'u', comb: 0x0308 },
        else => null,
    };
}

fn pushCodepoint(out: *CpVec<u8>, cp: u21) {
    let buf: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, &buf) catch return;
    for (i of 0..n) out.push(buf[i]);
}

/// Assure `s` is precomposed (NFC for BMP), leaving non-BMP strings unchanged per Git's macOS fallback.
pub fn precompose(alloc: std.mem.Allocator, s: string): CowStr {
    if (isAsciiStr(s)) return CowStr.borrowed(s);
    const view = std.unicode.Utf8View.init(s) catch return CowStr.borrowed(s);
    let it = view.iterator();
    let cps: CpVec<u21> = CpVec<u21>.new();
    defer cps.deinit();
    while (cp := it.nextCodepoint()) {
        if (cp > 0xFFFF) return CowStr.borrowed(s);
        cps.push(cp);
    }
    let out_cps: CpVec<u21> = CpVec<u21>.new();
    defer out_cps.deinit();
    let changed = false;
    for (i of 0..cps.len) {
        const cp = cps.get(i).?;
        if (out_cps.len > 0) {
            const prev = out_cps.get(out_cps.len - 1).?;
            if (composed := composePair(prev, cp)) {
                out_cps.set(out_cps.len - 1, composed);
                changed = true;
                continue;
            }
        }
        out_cps.push(cp);
    }
    if (!changed) return CowStr.borrowed(s);
    let out_bytes: CpVec<u8> = CpVec<u8>.new();
    defer out_bytes.deinit();
    for (i of 0..out_cps.len) pushCodepoint(&out_bytes, out_cps.get(i).?);
    const dup = unsafe { alloc.dupe(u8, out_bytes.asSlice()) } catch return CowStr.borrowed(s);
    return CowStr.fromOwned(alloc, dup);
}

/// Assure `s` is canonically decomposed (NFD for common precomposed characters).
pub fn decompose(alloc: std.mem.Allocator, s: string): CowStr {
    if (isAsciiStr(s)) return CowStr.borrowed(s);
    const view = std.unicode.Utf8View.init(s) catch return CowStr.borrowed(s);
    let it = view.iterator();
    let out_bytes: CpVec<u8> = CpVec<u8>.new();
    defer out_bytes.deinit();
    let changed = false;
    while (cp := it.nextCodepoint()) {
        if (pair := decomposeCodepoint(cp)) {
            pushCodepoint(&out_bytes, pair.base);
            pushCodepoint(&out_bytes, pair.comb);
            changed = true;
        } else {
            pushCodepoint(&out_bytes, cp);
        }
    }
    if (!changed) return CowStr.borrowed(s);
    const dup = unsafe { alloc.dupe(u8, out_bytes.asSlice()) } catch return CowStr.borrowed(s);
    return CowStr.fromOwned(alloc, dup);
}

/// Precompose each `/` path component independently so a non-BMP character in one
/// component does not block precomposition of other components.
pub fn precomposePath(alloc: std.mem.Allocator, path: string): CowStr {
    if (isAsciiStr(path)) return CowStr.borrowed(path);
    let out_bytes: CpVec<u8> = CpVec<u8>.new();
    defer out_bytes.deinit();
    let changed = false;
    let start: usize = 0;
    for (i of 0..path.len) {
        if (path[i] == '/' or i + 1 == path.len) {
            const end = i + 1;
            let comp = precompose(alloc, path[start..end]);
            defer comp.deinit();
            if (comp.owned) changed = true;
            for (j of 0..comp.text.len) out_bytes.push(comp.text[j]);
            start = end;
        }
    }
    if (!changed) return CowStr.borrowed(path);
    const dup = unsafe { alloc.dupe(u8, out_bytes.asSlice()) } catch return CowStr.borrowed(path);
    return CowStr.fromOwned(alloc, dup);
}
