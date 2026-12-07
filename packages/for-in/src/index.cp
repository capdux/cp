// Source: npm/for-in@1.0.2 (https://github.com/jonschlinkert/for-in, MIT) | Upstream LOC: 16 -> CP LOC: 17 (106.2%)
import { JsonValue } from "cap:json";

pub const CtxPtr = (*anyopaque)?;
pub const ForInCallback = *const fn (JsonValue, []const u8, JsonValue, CtxPtr) bool;

pub fn forIn(obj: JsonValue, cb: ForInCallback, ctx: CtxPtr): usize {
    const fields = obj.asObject() ?? return 0;
    let visited: usize = 0;
    for (field of fields) {
        visited += 1;
        if (!cb(field.value, field.key, obj, ctx)) {
            break;
        }
    }
    return visited;
}
