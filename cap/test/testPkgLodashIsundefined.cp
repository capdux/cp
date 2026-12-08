import { isUndefined, isUndefinedOpt, isDefined, JsValue } from "lodash.isundefined";

fn main(): !void {
    if (!isUndefined(.undefined_val)) return error.ExpectedUndefined;
    if (isUndefined(.null_val)) return error.NullIsNotUndefined;
    if (isUndefined(JsValue { .boolean = false })) return error.BoolIsNotUndefined;
    if (isUndefined(JsValue { .number = 0.0 })) return error.NumIsNotUndefined;
    if (isUndefined(JsValue { .string = "" })) return error.StrIsNotUndefined;
    if (!isDefined(.null_val)) return error.ExpectedDefined;
    if (!isUndefinedOpt(i32, null)) return error.ExpectedOptUndefined;
    if (isUndefinedOpt(i32, 42)) return error.ExpectedOptDefined;
}
