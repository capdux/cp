const std = @import("std");
import * as dg from "../../packages/derive-getters/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. parseAction tests (mirroring upstream unit tests)
    const a_skip = try dg.parseAction("skip");
    if (!a_skip.eql(dg.Action.skip())) return error.SkipMismatch;
    try std.testing.expectError(dg.DeriveGettersError.TokensFollowSkip, dg.parseAction("skip = blah"));

    const a_ren = try dg.parseAction("rename = \"hello\"");
    if (!a_ren.eql(dg.Action.rename("hello"))) return error.RenameMismatch;
    try std.testing.expectError(dg.DeriveGettersError.InvalidAttribute, dg.parseAction("rename + \"chooga\""));
    try std.testing.expectError(dg.DeriveGettersError.TokensFollowNewName, dg.parseAction("rename = \"chooga\" | bongle"));

    // 2. typeImplementsCopy tests
    if (!dg.typeImplementsCopy("u64")) return error.ExpectedCopyU64;
    if (!dg.typeImplementsCopy("(i32, bool, [u8; 4])")) return error.ExpectedCopyTuple;
    if (dg.typeImplementsCopy("String")) return error.ExpectedNonCopyString;
    if (dg.typeImplementsCopy("&str")) return error.ExpectedNonCopyRef;

    // 3. Getters codegen with skip, rename, copy, reference lifetime, and doc replication
    const empty_attrs_backing: [1][]const u8 = .{""};
    const empty_attrs: []const []const u8 = empty_attrs_backing[0..0];
    const skip_attrs: [1][]const u8 = .{"getter(skip)"};
    const ren_attrs: [2][]const u8 = .{ "getter(rename = \"number\")", "doc = \" My special number.\"" };
    const copy_attrs: [1][]const u8 = .{"getter(copy)"};
    const fields: [5]dg.FieldInput = .{
        .{ .name = "name", .ty = "String", .attrs = empty_attrs },
        .{ .name = "secret", .ty = "u64", .attrs = &skip_attrs },
        .{ .name = "num", .ty = "u64", .attrs = &ren_attrs },
        .{ .name = "flag", .ty = "bool", .attrs = &copy_attrs },
        .{ .name = "label", .ty = "&'a str", .attrs = empty_attrs },
    };
    const input = dg.DeriveInput{
        .ident = "User",
        .impl_generics = "<'a>",
        .ty_generics = "<'a>",
        .where_clause = "",
        .attrs = empty_attrs,
        .data_kind = .NamedStruct,
        .fields = &fields,
    };
    if (dg.countGeneratedGetters(input) != 4) return error.WrongGetterCount;

    const g_out = try dg.getters(allocator, input);
    defer allocator.free(g_out);
    if (std.mem.indexOf(u8, g_out, "pub fn name(&self) -> &String") == null) return error.MissingNameGetter;
    if (std.mem.indexOf(u8, g_out, "secret") != null) return error.SkippedFieldPresent;
    if (std.mem.indexOf(u8, g_out, "pub fn number(&self) -> &u64") == null) return error.MissingRenamedGetter;
    if (std.mem.indexOf(u8, g_out, "#[doc = \" My special number.\"]") == null) return error.MissingReplicatedDoc;
    if (std.mem.indexOf(u8, g_out, "pub fn flag(&self) -> bool") == null) return error.MissingCopyGetter;
    if (std.mem.indexOf(u8, g_out, "pub fn label(&'a self) -> &'a str") == null) return error.MissingLifetimeGetter;

    // 4. Dissolve codegen with custom rename + tuple struct
    const dissolve_attrs: [1][]const u8 = .{"dissolve(rename = \"shatter\")"};
    const t_fields: [3]dg.FieldInput = .{
        .{ .name = null, .ty = "String", .attrs = empty_attrs },
        .{ .name = null, .ty = "f64", .attrs = empty_attrs },
        .{ .name = null, .ty = "usize", .attrs = empty_attrs },
    };
    const d_out = try dg.dissolve(allocator, .{
        .ident = "Stuff",
        .impl_generics = "",
        .ty_generics = "",
        .where_clause = "",
        .attrs = &dissolve_attrs,
        .data_kind = .UnnamedStruct,
        .fields = &t_fields,
    });
    defer allocator.free(d_out);
    if (std.mem.indexOf(u8, d_out, "pub fn shatter(self) -> (String, f64, usize)") == null) return error.MissingShatterSig;
    if (std.mem.indexOf(u8, d_out, "( self.0, self.1, self.2 )") == null) return error.MissingTupleBody;

    // 5. Enum rejected
    try std.testing.expectError(dg.DeriveGettersError.NotNamedStructEnum, dg.getters(allocator, .{
        .ident = "Bad",
        .impl_generics = "",
        .ty_generics = "",
        .where_clause = "",
        .attrs = empty_attrs,
        .data_kind = .Enum,
        .fields = fields[0..0],
    }));

    std.debug.print("testPkgDeriveGetters: PASS\n", .{});
}
