const std = @import("std");
import * as bae from "../../packages/sea-bae/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const fields: [4]bae.FieldSpec = .{
        bae.FieldSpec.named("mandatory_type", "syn::Type"),
        bae.FieldSpec.named("mandatory_ident", "syn::Ident"),
        bae.FieldSpec.named("optional_given", "Option<syn::Type>"),
        bae.FieldSpec.named("switch", "Option<()>"),
    };
    const spec = bae.StructSpec{ .ident = "MyAttr", .fields = &fields };

    const code = try bae.deriveFromAttributes(allocator, spec);
    defer allocator.free(code);
    if (std.mem.indexOf(u8, code, "attr.path().is_ident(\"my_attr\")") == null) return error.MissingAttrName;
    if (std.mem.indexOf(u8, code, "switch = std::option::Option::Some(());") == null) return error.MissingSwitch;
    if (std.mem.indexOf(u8, code, "impl syn::parse::Parse for MyAttr") == null) return error.MissingParseImpl;

    const parsed = try bae.parseAttributeBody(
        allocator,
        spec,
        "switch, mandatory_ident = foo, mandatory_type = SomeType, optional_given = OtherType",
    );
    defer allocator.free(parsed);
    if (parsed.len != 4) return error.WrongArgCount;
    if (parsed[0].value != null) return error.ExpectedSwitchNull;
    if (!std.mem.eql(u8, parsed[1].value.?, "foo")) return error.WrongIdentVal;

    try std.testing.expectError(bae.SeaBaeError.MissingMandatoryArgument, bae.parseAttributeBody(allocator, spec, "switch, mandatory_ident = foo"));
    try std.testing.expectError(bae.SeaBaeError.UnknownArgument, bae.parseAttributeBody(allocator, spec, "bogus = 1"));

    std.debug.print("testPkgSeaBae: PASS\n", .{});
}
