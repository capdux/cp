import { AjvDraft04, AjvOptions, META_SCHEMA_ID, LEGACY_SCHEMA_ID, checkMaximum, checkMinimum } from "ajv-draft-04";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;
    let ajv = try AjvDraft04.init(allocator, AjvOptions { allErrors: true });
    defer ajv.deinit();

    const dm = ajv.defaultMeta() orelse return error.MissingDefaultMeta;
    if (!std.mem.eql(u8, dm, META_SCHEMA_ID)) return error.BadDefaultMeta;
    if (ajv.getSchema(LEGACY_SCHEMA_ID) == null) return error.MissingLegacyRef;

    // Draft-04 boolean exclusiveMaximum / exclusiveMinimum
    if (checkMaximum(10.0, 10.0, true).ok) return error.ExpectedExclMaxFail;
    if (!checkMaximum(10.0, 10.0, false).ok) return error.ExpectedInclMaxPass;
    if (checkMinimum(5.0, 5.0, true).ok) return error.ExpectedExclMinFail;
    if (!checkMinimum(5.0, 5.0, false).ok) return error.ExpectedInclMinPass;

    const schema = "{\"id\":\"user\",\"type\":\"object\",\"required\":[\"age\",\"name\"],\"properties\":{\"age\":{\"type\":\"number\",\"minimum\":0,\"exclusiveMinimum\":true,\"maximum\":120,\"exclusiveMaximum\":false},\"name\":{\"type\":\"string\",\"minLength\":2}}}";
    if (!(try ajv.validate(schema, "{\"age\":25,\"name\":\"Ada\"}"))) return error.ExpectedValid;
    if (try ajv.validate(schema, "{\"age\":0,\"name\":\"A\"}")) return error.ExpectedInvalid;
    if (ajv.errors.items.len < 2) return error.ExpectedAllErrors;
}
