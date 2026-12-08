import {
    CompiledStringifier,
    BuildOptions,
    FjsJsonValue,
    FjsJsonEntry,
    FjsRoundingMode,
    fastJsonStringify,
} from "../../packages/fast-json-stringify/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;

    // 1. Object with required, default, nullable, string escaping, integer rounding, and nested array
    const schema1 =
        "{" ++
        "  \"type\": \"object\"," ++
        "  \"required\": [\"id\"]," ++
        "  \"properties\": {" ++
        "    \"id\": { \"type\": \"integer\" }," ++
        "    \"name\": { \"type\": \"string\" }," ++
        "    \"role\": { \"type\": \"string\", \"default\": \"member\" }," ++
        "    \"bio\": { \"type\": \"string\", \"nullable\": true }," ++
        "    \"active\": { \"type\": \"boolean\" }," ++
        "    \"tags\": { \"type\": \"array\", \"items\": { \"type\": \"string\" } }" ++
        "  }" ++
        "}";

    const comp1 = try CompiledStringifier.buildFromJson(alloc, schema1, BuildOptions{ .rounding = FjsRoundingMode.round });
    const meta1 = try comp1.validateSchema(alloc);
    try std.testing.expect(meta1.valid);
    try std.testing.expect(comp1.projection_plan.projectable);

    const tags_arr: [2]FjsJsonValue = .{ FjsJsonValue.str("fast"), FjsJsonValue.str("cp") };
    const entries1: [6]FjsJsonEntry = .{
        FjsJsonEntry{ .key = "id", .value = FjsJsonValue.num(41.7) },
        FjsJsonEntry{ .key = "name", .value = FjsJsonValue.str("Ada \"Lovelace\"\n") },
        FjsJsonEntry{ .key = "bio", .value = FjsJsonValue.nullVal() },
        FjsJsonEntry{ .key = "active", .value = FjsJsonValue.boolean(true) },
        FjsJsonEntry{ .key = "tags", .value = FjsJsonValue.arr(&tags_arr) },
        FjsJsonEntry{ .key = "extra_ignored", .value = FjsJsonValue.int(999) },
    };
    const out1 = try comp1.stringify(alloc, FjsJsonValue.obj(&entries1));
    try std.testing.expectEqualStrings(
        "{\"id\":42,\"name\":\"Ada \\\"Lovelace\\\"\\n\",\"role\":\"member\",\"bio\":null,\"active\":true,\"tags\":[\"fast\",\"cp\"]}",
        out1,
    );

    // 2. Missing required field returns error
    const missing_entries: [1]FjsJsonEntry = .{
        FjsJsonEntry{ .key = "name", .value = FjsJsonValue.str("NoId") },
    };
    try std.testing.expectError(error.MissingRequiredProperty, comp1.stringify(alloc, FjsJsonValue.obj(&missing_entries)));

    // 3. Date-time / date / time formatting from epoch ms (2024-01-01T00:00:00.000Z = 1704067200000)
    const schema_dt =
        "{" ++
        "  \"type\": \"object\"," ++
        "  \"properties\": {" ++
        "    \"ts\": { \"type\": \"string\", \"format\": \"date-time\" }," ++
        "    \"day\": { \"type\": \"string\", \"format\": \"date\" }," ++
        "    \"clock\": { \"type\": \"string\", \"format\": \"time\" }" ++
        "  }" ++
        "}";
    const dt_entries: [3]FjsJsonEntry = .{
        FjsJsonEntry{ .key = "ts", .value = FjsJsonValue.dateMs(1704067200000) },
        FjsJsonEntry{ .key = "day", .value = FjsJsonValue.dateMs(1704067200000) },
        FjsJsonEntry{ .key = "clock", .value = FjsJsonValue.dateMs(1704067200000) },
    };
    const out_dt = try fastJsonStringify(alloc, schema_dt, FjsJsonValue.obj(&dt_entries), BuildOptions{});
    try std.testing.expectEqualStrings(
        "{\"ts\":\"2024-01-01T00:00:00.000Z\",\"day\":\"2024-01-01\",\"clock\":\"00:00:00Z\"}",
        out_dt,
    );

    // 4. $ref + anyOf + additionalProperties + standalone codegen + plan compilation
    const schema_ref =
        "{" ++
        "  \"definitions\": { \"num\": { \"type\": \"integer\" } }," ++
        "  \"type\": \"object\"," ++
        "  \"properties\": {" ++
        "    \"count\": { \"$ref\": \"#/definitions/num\" }," ++
        "    \"val\": { \"anyOf\": [{ \"type\": \"string\" }, { \"type\": \"integer\" }] }" ++
        "  }," ++
        "  \"additionalProperties\": true" ++
        "}";
    const comp_ref = try CompiledStringifier.buildFromJson(alloc, schema_ref, BuildOptions{});
    const ref_entries: [3]FjsJsonEntry = .{
        FjsJsonEntry{ .key = "count", .value = FjsJsonValue.int(7) },
        FjsJsonEntry{ .key = "val", .value = FjsJsonValue.int(123) },
        FjsJsonEntry{ .key = "dyn", .value = FjsJsonValue.boolean(false) },
    };
    const out_ref = try comp_ref.stringify(alloc, FjsJsonValue.obj(&ref_entries));
    try std.testing.expectEqualStrings("{\"count\":7,\"val\":123,\"dyn\":false}", out_ref);

    const code = try comp1.toStandaloneCode(alloc);
    try std.testing.expect(std.mem.indexOf(u8, code, "function stringify(input)") != null);
    const plan = try comp_ref.compilePlan(alloc);
    try std.testing.expect(plan.uses_ref);
    try std.testing.expect(plan.uses_validator);
}
