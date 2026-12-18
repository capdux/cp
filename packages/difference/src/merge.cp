// Merge engine combining original, edited, and common LCS sequences into `Difference` chunks.
// 1:1 port of `difference/src/merge.rs`.

const std = @import("std");
import { CpVec } from "cap:collections";
import { strsplit, joinSlices } from "./lcs.cp";

/// Kind of a `Difference` segment.
pub enum DifferenceKind {
    Same,
    Add,
    Rem,
}

/// Defines the contents of a changeset segment (`difference::Difference`).
pub struct Difference {
    pub kind: DifferenceKind = DifferenceKind.Same;
    pub text: CpVec<u8> = CpVec<u8>.new();

    pub static fn same(s: []const u8): Difference {
        let v: CpVec<u8> = CpVec<u8>.new();
        for (i of 0..s.len) v.push(s[i]);
        return Difference { kind: DifferenceKind.Same, text: v };
    }

    pub static fn add(s: []const u8): Difference {
        let v: CpVec<u8> = CpVec<u8>.new();
        for (i of 0..s.len) v.push(s[i]);
        return Difference { kind: DifferenceKind.Add, text: v };
    }

    pub static fn rem(s: []const u8): Difference {
        let v: CpVec<u8> = CpVec<u8>.new();
        for (i of 0..s.len) v.push(s[i]);
        return Difference { kind: DifferenceKind.Rem, text: v };
    }

    pub fn asSlice(): []const u8 {
        return _.text.asSlice();
    }

    pub fn eql(other: Difference): bool {
        return _.kind == other.kind && std.mem.eql(u8, _.text.asSlice(), other.text.asSlice());
    }

    pub fn eqlParts(kind: DifferenceKind, s: []const u8): bool {
        return _.kind == kind && std.mem.eql(u8, _.text.asSlice(), s);
    }

    pub fn deinit(*_) {
        _.text.deinit();
    }
}

/// Rust `str::split` equivalent for `merge`: when `s == ""`, returns empty vec `[]`;
/// when `split == ""`, returns leading empty + chars + trailing empty (matching Rust `split("")`).
fn mergeSplit(s: []const u8, split: []const u8): CpVec<[]const u8> {
    let out: CpVec<[]const u8> = CpVec<[]const u8>.new();
    if (s.len == 0) return out;
    if (split.len == 0) {
        out.push("");
        let chars = strsplit(s, "");
        defer chars.deinit();
        for (i of 0..chars.len) out.push(chars.get(i).?);
        out.push("");
        return out;
    }
    return strsplit(s, split);
}

fn optEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (va := a) {
        if (vb := b) return std.mem.eql(u8, va, vb);
        return false;
    }
    return b == null;
}

/// Merges the changes from `orig` and `edit`, given their LCS `common` string and `split`.
/// Mirrors `difference::merge::merge`.
pub fn merge(orig: []const u8, edit: []const u8, common: []const u8, split: []const u8): CpVec<Difference> {
    let ret: CpVec<Difference> = CpVec<Difference>.new();

    let l = mergeSplit(orig, split);
    defer l.deinit();
    let r = mergeSplit(edit, split);
    defer r.deinit();
    let c = mergeSplit(common, split);
    defer c.deinit();

    let li: usize = 0;
    let ri: usize = 0;
    let ci: usize = 0;

    while (li < l.len || ri < r.len) {
        let same: CpVec<[]const u8> = CpVec<[]const u8>.new();
        while (li < l.len && optEql(l.get(li), c.get(ci)) && optEql(r.get(ri), c.get(ci))) {
            same.push(l.get(li).?);
            li += 1;
            ri += 1;
            ci += 1;
        }
        if (same.len > 0) {
            let joined = joinSlices(same.asSlice(), split);
            if (split.len != 0 || joined.len != 0) {
                ret.push(Difference { kind: DifferenceKind.Same, text: joined });
            } else {
                joined.deinit();
            }
        }
        same.deinit();

        let rem: CpVec<[]const u8> = CpVec<[]const u8>.new();
        while (li < l.len && !optEql(l.get(li), c.get(ci))) {
            rem.push(l.get(li).?);
            li += 1;
        }
        if (rem.len > 0) {
            ret.push(Difference { kind: DifferenceKind.Rem, text: joinSlices(rem.asSlice(), split) });
        }
        rem.deinit();

        let add: CpVec<[]const u8> = CpVec<[]const u8>.new();
        while (ri < r.len && !optEql(r.get(ri), c.get(ci))) {
            add.push(r.get(ri).?);
            ri += 1;
        }
        if (add.len > 0) {
            ret.push(Difference { kind: DifferenceKind.Add, text: joinSlices(add.asSlice(), split) });
        }
        add.deinit();
    }

    return ret;
}
