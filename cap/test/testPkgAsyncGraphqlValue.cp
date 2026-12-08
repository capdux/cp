// Comprehensive tests for packages/async-graphql-value (crates.io/async-graphql-value@7.2.1)
const std = @import("std");
import {
    Name,
    Number,
    ConstValue,
    ConstValueKind,
    Value,
    ValueKind,
    constValueToJson,
    constValueFromJson,
    valueToJson,
    valueFromJson,
    ValueSerializer,
    ValueDeserializer,
    Variables,
    Extensions,
} from "../../packages/async-graphql-value/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testNameAndNumber(alloc: std.mem.Allocator): !void {
    try assertTrue(Name.isValid("UserInput"));
    try assertTrue(Name.isValid("_id_1"));
    try assertTrue(!Name.isValid("123bad"));
    try assertTrue(!Name.isValid(""));

    let n1 = try Name.init(alloc, "hello");
    defer n1.deinit(alloc);
    try assertTrue(n1.eqlStr("hello"));

    const num_i = Number.fromI64(-42);
    try assertTrue(num_i.isI64() && num_i.asI64().? == -42);
    const num_u = Number.fromU64(100);
    try assertTrue(num_u.isU64() && num_u.asU64().? == 100);
    const num_f = Number.fromF64(3.5).?;
    try assertTrue(num_f.isF64() && num_f.asF64() == 3.5);
    try assertTrue(Number.fromF64(std.math.nan(f64)) == null);

    const parsed = try Number.parse("-99");
    try assertTrue(parsed.asI64().? == -99);
}

fn testConstValueEqualityAndDisplay(alloc: std.mem.Allocator): !void {
    // Upstream quirk: Enum and String compare equal if text matches
    let e_val = try ConstValue.fromEnum(alloc, "ACTIVE");
    defer e_val.deinit(alloc);
    let s_val = try ConstValue.fromStr(alloc, "ACTIVE");
    defer s_val.deinit(alloc);
    try assertTrue(e_val.eql(&s_val));

    // Build nested ConstValue object
    let obj = ConstValue.emptyObject();
    defer obj.deinit(alloc);
    try obj.objectInsert(alloc, "id", ConstValue.fromI64(7));
    try obj.objectInsert(alloc, "status", try ConstValue.fromEnum(alloc, "OPEN"));
    try obj.objectInsert(alloc, "name", try ConstValue.fromStr(alloc, "line1\nline2"));

    let list = ConstValue.emptyList();
    try list.listPush(alloc, ConstValue.fromBool(true));
    try list.listPush(alloc, ConstValue.nullValue());
    try obj.objectInsert(alloc, "flags", list);

    const gql = try obj.toString(alloc);
    defer alloc.free(gql);
    try assertEqStr(gql, "{id: 7, status: OPEN, name: \"line1\\nline2\", flags: [true, null]}");

    // JSON round-trip
    const json_str = try constValueToJson(alloc, &obj);
    defer alloc.free(json_str);
    try assertEqStr(json_str, "{\"id\":7,\"status\":\"OPEN\",\"name\":\"line1\\nline2\",\"flags\":[true,null]}");

    let parsed = try constValueFromJson(alloc, json_str);
    defer parsed.deinit(alloc);
    try assertTrue(parsed.eql(&obj));
}

fn testValueVariablesAndSerdeBridge(alloc: std.mem.Allocator): !void {
    // Value with variable resolution
    let v_obj = Value.emptyObject();
    defer v_obj.deinit(alloc);
    try v_obj.objectInsert(alloc, "userId", try Value.fromVariable(alloc, "uid"));
    try v_obj.objectInsert(alloc, "limit", Value.fromI64(20));

    const v_str = try v_obj.toString(alloc);
    defer alloc.free(v_str);
    try assertEqStr(v_str, "{userId: $uid, limit: 20}");

    // intoConst fails when variables exist
    try assertTrue((try v_obj.intoConst(alloc)) == null);

    // Resolve using Variables
    let vars = Variables.fromJson(alloc, "{\"uid\": 42, \"extra\": \"ok\"}");
    defer vars.deinit(alloc);
    try assertTrue(vars.len() == 2);
    try assertTrue(vars.containsKey("uid"));
    const vars_str = try vars.toString(alloc);
    defer alloc.free(vars_str);
    // BTreeMap sorted order: extra before uid
    try assertEqStr(vars_str, "{extra: \"ok\", uid: 42}");

    let vars_cv = try vars.toConstValue(alloc);
    defer vars_cv.deinit(alloc);
    let resolved = try v_obj.resolveWithObject(alloc, &vars_cv);
    defer resolved.deinit(alloc);

    const de = ValueDeserializer.init(&resolved);
    const f_uid = try de.getField("userId");
    try assertTrue((try f_uid.asI64()) == 42);
    const f_lim = try de.getField("limit");
    try assertTrue((try f_lim.asI32()) == 20);

    // Serializer + Extensions
    const ser = ValueSerializer.init(alloc);
    let ext = Extensions.init();
    defer ext.deinit(alloc);
    try ext.insert(alloc, "code", try ser.serializeStr("BAD_USER_INPUT"));
    const ext_json = try ext.toJson(alloc);
    defer alloc.free(ext_json);
    try assertEqStr(ext_json, "{\"code\":\"BAD_USER_INPUT\"}");

    // Value JSON with allow_variables=true
    const v_json = try valueToJson(alloc, &v_obj, true);
    defer alloc.free(v_json);
    try assertEqStr(v_json, "{\"userId\":{\"$var\":\"uid\"},\"limit\":20}");

    let v_from_json = try valueFromJson(alloc, "[1, \"hi\", true]");
    defer v_from_json.deinit(alloc);
    try assertTrue(v_from_json.kind == ValueKind.List && v_from_json.list_val.items.len == 3);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testNameAndNumber(alloc);
    try testConstValueEqualityAndDisplay(alloc);
    try testValueVariablesAndSerdeBridge(alloc);
    std.debug.print("PASS: testPkgAsyncGraphqlValue\n", .{});
}
