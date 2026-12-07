// Type definitions for CP

import { trim, eqIgnoreCase } from "cap:ascii";
export union BoolInput {
    Str: &[]u8,
    Num: f64,
    Bool: bool,
    Other: void,
}

export fn booleanStr(value: &[]u8): bool;
export fn isBooleanableStr(value: &[]u8): bool;
export fn boolean(value: BoolInput): bool;
export fn isBooleanable(value: BoolInput): bool;
