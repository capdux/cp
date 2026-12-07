// Source: npm/is-generator-fn@3.0.0 (https://github.com/sindresorhus/is-generator-fn, MIT) | Upstream LOC: 10 -> CP LOC: 11 (110.0%)
import { strEq, startsWith, trimStart } from "cap:ascii";

pub struct FnValue { is_fn: bool, ctor_name: string, tag: string, source: string }
pub fn isGeneratorSource(source: string): bool {
    const s = trimStart(source);
    return startsWith(s, "function*") || startsWith(s, "function *") || startsWith(s, "async function*") || startsWith(s, "async function *");
}
pub fn isGeneratorFunction(val: FnValue): bool {
    return val.is_fn && (strEq(val.ctor_name, "GeneratorFunction") || strEq(val.tag, "[object GeneratorFunction]") || isGeneratorSource(val.source));
}
