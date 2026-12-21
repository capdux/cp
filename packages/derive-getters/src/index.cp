// Source: crates.io/derive-getters@0.5.0 (https://git.sr.ht/~kvsari/derive-getters, MIT) | Upstream LOC: 883 -> CP LOC: 730 (82.7%)
// `#[derive(Getters)]` and `#[derive(Dissolve)]` boilerplate codegen for Rust structs.

const std = @import("std");
export * from "./faultmsg.cp";
export * from "./extract.cp";
export * from "./getters.cp";
export * from "./dissolve.cp";

import { DeriveInput, emitGetters } from "./getters.cp";
import { emitDissolve } from "./dissolve.cp";

/// Derive `Getters` using default reference return semantics (with `#[getter(skip|copy|rename = "...")]`).
pub fn getters(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    return emitGetters(allocator, input, false);
}

/// Derive `Getters` with `auto_copy_getters` enabled (primitives/tuples/arrays returned by value).
pub fn gettersAutoCopy(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    return emitGetters(allocator, input, true);
}

/// Derive `Dissolve` consuming the struct into a tuple of its fields in declaration order.
pub fn dissolve(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    return emitDissolve(allocator, input);
}

/// Convenience helper: derive both `Getters` and `Dissolve` concatenated with a blank line.
pub fn deriveBoth(allocator: std.mem.Allocator, input: DeriveInput, auto_copy: bool): ![]u8 {
    const g = try emitGetters(allocator, input, auto_copy);
    defer { unsafe { allocator.free(g); } }
    const d = try emitDissolve(allocator, input);
    defer { unsafe { allocator.free(d); } }
    return std.fmt.allocPrint(allocator, "{s}\n\n{s}", .{ g, d });
}

/// Count how many getter methods will be generated for `input` (excluding `#[getter(skip)]` fields).
pub fn countGeneratedGetters(input: DeriveInput): usize {
    if (input.data_kind != .NamedStruct) return 0;
    let count: usize = 0;
    let i: usize = 0;
    while (i < input.fields.len) {
        let skipped = false;
        let j: usize = 0;
        while (j < input.fields[i].attrs.len) {
            const raw = std.mem.trim(u8, input.fields[i].attrs[j], " \t\r\n");
            if (std.mem.eql(u8, raw, "getter(skip)")) {
                skipped = true;
                break;
            }
            j += 1;
        }
        if (!skipped) count += 1;
        i += 1;
    }
    return count;
}
