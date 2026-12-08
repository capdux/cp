import {
    DirectiveLocation,
    TypeKind,
    parseIntrospectionJson
} from "graphql-introspection-query";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const dl = DirectiveLocation.fromStr("FIELD_DEFINITION");
    if (!std.mem.eql(u8, dl.asStr(), "FIELD_DEFINITION")) return error.BadDirectiveLoc;
    const dlOther = DirectiveLocation.fromStr("CUSTOM_LOC");
    if (!std.mem.eql(u8, dlOther.asStr(), "CUSTOM_LOC")) return error.BadCustomLoc;

    const tk = TypeKind.fromStr("NON_NULL");
    if (!std.mem.eql(u8, tk.asStr(), "NON_NULL")) return error.BadTypeKind;

    const sampleJson = "{\"data\":{\"__schema\":{\"queryType\":{\"name\":\"Query\"},\"types\":[{\"kind\":\"OBJECT\",\"name\":\"Query\",\"fields\":[{\"name\":\"hello\",\"type\":{\"kind\":\"NON_NULL\",\"ofType\":{\"kind\":\"SCALAR\",\"name\":\"String\"}}}]}]}}}";
    const resp = try parseIntrospectionJson(allocator, sampleJson);
    const sc = resp.intoSchema().schema orelse return error.MissingSchema;
    const qt = sc.queryType orelse return error.MissingQueryType;
    if (!std.mem.eql(u8, qt.name orelse "", "Query")) return error.BadQueryName;
    if (sc.types.len != 1) return error.ExpectedOneType;
    if (sc.types[0].fields.len != 1) return error.ExpectedOneField;
    const tr = sc.types[0].fields[0].typeRef orelse return error.MissingTypeRef;
    const tk2 = tr.kind orelse return error.MissingKind;
    if (tk2.tag != .non_null) return error.ExpectedNonNull;
    const inner = tr.ofType orelse return error.MissingOfType;
    if (!std.mem.eql(u8, inner.name orelse "", "String")) return error.ExpectedString;
}
