const std = @import("std");
import * as sm from "../../packages/structmeta/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Parse attribute with positional, flag, key=value, and key(args)
    let args = try sm.parseAttribute(allocator, "#[my_attr(\"hello\", 42, dump, name = \"world\", bounds(Send, Sync))]");
    defer args.deinit(allocator);

    if (args.positionalCount() != 2) return error.BadPosCount;
    const p0 = try sm.getRequiredPositionalString(args, 0);
    if (!std.mem.eql(u8, p0, "hello")) return error.BadPos0;
    const p1 = try sm.getRequiredPositionalInt(args, 1);
    if (p1 != 42) return error.BadPos1;

    if (!args.getFlag("dump").value()) return error.MissingFlag;
    if (args.getFlag("other").value()) return error.UnexpectedFlag;

    const nv_name = (try args.getStringValue("name")) orelse return error.MissingName;
    if (!std.mem.eql(u8, nv_name.value, "world")) return error.BadNameVal;

    let bounds = try sm.parseNameArgsList(allocator, args, "bounds");
    defer bounds.deinit(allocator);
    if (bounds.items.len != 2 or !std.mem.eql(u8, bounds.items[0], "Send")) return error.BadBounds;

    // 2. Schema validation
    const schema_fields: [5]sm.FieldSchema = .{
        sm.FieldSchema.requiredPositional("greeting"),
        sm.FieldSchema.requiredPositional("count"),
        sm.FieldSchema.optionalFlag("dump"),
        sm.FieldSchema.requiredNameValue("name"),
        sm.FieldSchema.optionalNameArgs("bounds"),
    };
    const schema = sm.StructMetaSchema.init("MyAttr", &schema_fields);
    try schema.validate(args);

    // 3. ToTokens delimiter grouping
    const tfields: [3]sm.TokenField = .{
        sm.TokenField.plain("fn"),
        sm.TokenField.plain("foo"),
        sm.TokenField.wrapped("a: i32", sm.Delimiter.Parenthesis),
    };
    const tok_str = try sm.renderToTokens(allocator, &tfields);
    defer allocator.free(tok_str);
    if (!std.mem.eql(u8, tok_str, "fn foo (a: i32)")) return error.BadTokens;

    // 4. Roundtrip formatting
    const full = try sm.formatFullAttribute(allocator, "my_attr", args);
    defer allocator.free(full);
    if (!std.mem.startsWith(u8, full, "#[my_attr(")) return error.BadFormatFull;
}
