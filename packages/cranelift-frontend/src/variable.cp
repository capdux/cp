// A basic `Variable` implementation.
//
// Frontends can use any indexing scheme they see fit and
// generate the appropriate `Variable` instances.
//
// Note: `Variable` is used by Cranelift to index into densely allocated
// arrays containing information about your mutable variables.
// Thus, make sure that Variable's indexes are allocated contiguously and
// starting at `0`.

const std = @import("std");
import { EntityType } from "cranelift-entity";

/// An opaque reference to a user variable in a Cranelift frontend.
pub const Variable = EntityType("var", 100);

/// Create a `Variable` from a 0-based `usize` index.
pub fn variableNew(idx: usize): Variable {
    return Variable.new(idx);
}

/// Create a `Variable` from a `u32` index.
pub fn variableFromU32(idx: u32): Variable {
    return Variable.fromU32(idx);
}

/// Return the 0-based `usize` index of a `Variable`.
pub fn variableIndex(v: Variable): usize {
    return v.index();
}

/// Return the underlying `u32` representation of a `Variable`.
pub fn variableAsU32(v: Variable): u32 {
    return v.asU32();
}

/// Return `true` if two `Variable` handles refer to the same variable.
pub fn variableEql(a: Variable, b: Variable): bool {
    return a.eql(b);
}

/// Format a `Variable` as `"var<N>"` into `buf` and return the written slice.
pub fn formatVariable(v: Variable, buf: []u8): ![]const u8 {
    return std.fmt.bufPrint(buf, "var{d}", .{v.index()});
}
