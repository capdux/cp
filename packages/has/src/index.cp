// Source: npm/has@1.0.4 (https://github.com/tarruda/has, MIT) | Upstream LOC: 8 -> CP LOC: 9 (112.5%)
const std = @import("std");
import { JsonValue } from "cap:json";

pub fn has(obj: JsonValue, key: []const u8): bool {
    const fields = obj.asObject() ?? return false;
    for (field of fields) { if (std.mem.eql(u8, field.key, key)) return true; }
    return false;
}
