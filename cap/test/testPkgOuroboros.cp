const std = @import("std");
import * as ouro from "../../packages/ouroboros/src/index.cp";

fn buildRef(head: *const i32): *const i32 {
    return head;
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Runtime SelfCell with AliasableBox pinned address
    let cell = try ouro.SelfCell(i32, *const i32).init(allocator, 42, buildRef);
    if (cell.borrowHead().* != 42) return error.WrongHead;
    if (cell.borrowDependent().*.* != 42) return error.WrongDepRef;
    const recovered = cell.intoHead();
    if (recovered != 42) return error.WrongRecovered;

    // 2. Borrow-graph validator & codegen
    const empty_edges_backing: [1]ouro.BorrowEdge = .{ouro.BorrowEdge.shared("x")};
    const empty_edges: []const ouro.BorrowEdge = empty_edges_backing[0..0];
    const b_int: [1]ouro.BorrowEdge = .{ouro.BorrowEdge.shared("int_data")};
    const b_flt: [1]ouro.BorrowEdge = .{ouro.BorrowEdge.mutable("float_data")};
    const fields: [4]ouro.SelfRefField = .{
        .{ .name = "int_data", .ty = "i32", .visibility = "pub", .role = .Head, .borrows = empty_edges, .covariant = true },
        .{ .name = "float_data", .ty = "f32", .visibility = "pub", .role = .Head, .borrows = empty_edges, .covariant = true },
        .{ .name = "int_reference", .ty = "&'this i32", .visibility = "pub", .role = .SelfReferencing, .borrows = &b_int, .covariant = true },
        .{ .name = "float_reference", .ty = "&'this mut f32", .visibility = "pub", .role = .SelfReferencing, .borrows = &b_flt, .covariant = false },
    };
    const api = try ouro.generateSelfReferencingApi(allocator, .{
        .name = "MyStruct",
        .visibility = "pub",
        .pub_extras = true,
        .no_doc = false,
        .fields = &fields,
    });
    defer allocator.free(api);

    if (std.mem.indexOf(u8, api, "pub struct MyStructBuilder") == null) return error.MissingBuilder;
    if (std.mem.indexOf(u8, api, "int_reference_builder:") == null) return error.MissingRefBuilder;
    if (std.mem.indexOf(u8, api, "pub fn borrow_int_data(&self) -> &i32") == null) return error.MissingBorrowInt;
    if (std.mem.indexOf(u8, api, "borrow_float_data") != null) return error.MutablyBorrowedShouldNotExposeBorrow;
    if (std.mem.indexOf(u8, api, "pub fn with_float_reference_mut") == null) return error.MissingTailMut;

    // 3. Double mutable borrow rejected
    const b_x: [1]ouro.BorrowEdge = .{ouro.BorrowEdge.mutable("x")};
    const bad_fields: [3]ouro.SelfRefField = .{
        .{ .name = "x", .ty = "i32", .visibility = "", .role = .Head, .borrows = empty_edges, .covariant = true },
        .{ .name = "r1", .ty = "&'this mut i32", .visibility = "", .role = .SelfReferencing, .borrows = &b_x, .covariant = false },
        .{ .name = "r2", .ty = "&'this mut i32", .visibility = "", .role = .SelfReferencing, .borrows = &b_x, .covariant = false },
    };
    try std.testing.expectError(ouro.OuroborosError.DuplicateMutableBorrow, ouro.validateBorrowGraph(allocator, .{
        .name = "Bad",
        .visibility = "",
        .pub_extras = false,
        .no_doc = false,
        .fields = &bad_fields,
    }));

    std.debug.print("testPkgOuroboros: PASS\n", .{});
}
