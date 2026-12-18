// Source: crates.io/difference@2.0.0 (https://github.com/johannhof/difference.rs, MIT) | Upstream LOC: 400 -> CP LOC: 392 (98.0%)
//
// Functions to find and display the difference between two texts (strings).
// 1:1 port of `crates.io/difference@2.0.0`.

const std = @import("std");
import { CpVec } from "cap:collections";
import { LcsResult, strsplit, joinSlices, lcs } from "./lcs.cp";
import { DifferenceKind, Difference, merge } from "./merge.cp";

export { LcsResult, strsplit, joinSlices, lcs } from "./lcs.cp";
export { DifferenceKind, Difference, merge } from "./merge.cp";

fn appendBytes(out: *CpVec<u8>, s: []const u8) {
    for (i of 0..s.len) out.push(s[i]);
}

/// The information about a full changeset (`difference::Changeset`).
pub struct Changeset {
    /// Ordered vector of `Difference` segments.
    pub diffs: CpVec<Difference> = CpVec<Difference>.new();
    /// The split delimiter used (`""` for char, `" "` for word, `"\n"` for line).
    pub split: CpVec<u8> = CpVec<u8>.new();
    /// The edit distance of the changeset.
    pub distance: i32 = 0;

    /// Calculates the edit distance and changeset for `orig` and `edit` split by `split`.
    pub static fn new(orig: []const u8, edit: []const u8, split: []const u8): Changeset {
        let lcs_res = lcs(orig, edit, split);
        defer lcs_res.deinit();
        let diffs = merge(orig, edit, lcs_res.asSlice(), split);
        let split_owned: CpVec<u8> = CpVec<u8>.new();
        for (i of 0..split.len) split_owned.push(split[i]);
        return Changeset {
            diffs: diffs,
            split: split_owned,
            distance: lcs_res.distance,
        };
    }

    /// Formats the changeset with ANSI color codes into `out` (green for Add, red for Rem).
    /// Mirrors `impl fmt::Display for Changeset` in `difference/src/display.rs`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        const sp = _.split.asSlice();
        for (i of 0.._.diffs.len) {
            const d = _.diffs.get(i).?;
            switch (d.kind) {
                DifferenceKind.Same => {
                    appendBytes(out, d.asSlice());
                    appendBytes(out, sp);
                },
                DifferenceKind.Add => {
                    appendBytes(out, "\x1b[92m");
                    appendBytes(out, d.asSlice());
                    appendBytes(out, "\x1b[0m");
                    appendBytes(out, sp);
                },
                DifferenceKind.Rem => {
                    appendBytes(out, "\x1b[91m");
                    appendBytes(out, d.asSlice());
                    appendBytes(out, "\x1b[0m");
                    appendBytes(out, sp);
                },
            }
        }
    }

    /// Returns a newly allocated ANSI-formatted display string.
    pub fn toDisplayString(): CpVec<u8> {
        let out: CpVec<u8> = CpVec<u8>.new();
        _.formatDisplay(&out);
        return out;
    }

    /// Returns the number of difference chunks.
    pub fn len(): usize {
        return _.diffs.len;
    }

    pub fn deinit(*_) {
        for (i of 0.._.diffs.len) {
            let d = _.diffs.get(i).?;
            d.deinit();
        }
        _.diffs.deinit();
        _.split.deinit();
    }
}

/// Convenience wrapper matching `difference::diff`.
pub fn diff(orig: []const u8, edit: []const u8, split: []const u8): Changeset {
    return Changeset.new(orig, edit, split);
}

/// Returns `true` if the edit distance between `orig` and `edit` equals `expected`.
/// Functional counterpart to the `assert_diff!` macro.
pub fn checkDiffDistance(orig: []const u8, edit: []const u8, split: []const u8, expected: i32): bool {
    let ch = Changeset.new(orig, edit, split);
    defer ch.deinit();
    return ch.distance == expected;
}

/// Maps CLI split mode (`"char"`, `"word"`, `"line"`) to its delimiter string (`src/main.rs`).
pub fn splitFromMode(mode: []const u8): []const u8 {
    if (std.mem.eql(u8, mode, "char")) return "";
    if (std.mem.eql(u8, mode, "word")) return " ";
    if (std.mem.eql(u8, mode, "line")) return "\n";
    return " ";
}
