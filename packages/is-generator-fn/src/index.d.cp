// Type definitions for CP

import { strEq, startsWith, trimStart } from "cap:ascii";
export class FnValue {
    is_fn: bool,
    ctor_name: string,
    tag: string,
    source: string,
}

export fn isGeneratorSource(source: string): bool;
export fn isGeneratorFunction(val: FnValue): bool;
