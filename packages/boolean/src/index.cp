// Source: npm/boolean@3.2.0 (https://github.com/thenativeweb/boolean, MIT) | Upstream LOC: 41 -> CP LOC: 42 (102.4%)
import { trim, eqIgnoreCase } from "cap:ascii";

pub union(enum) BoolInput {
    Str: []const u8;
    Num: f64;
    Bool: bool;
    Other: void;
}

pub fn booleanStr(value: []const u8): bool {
    const t = trim(value);
    return eqIgnoreCase(t, "true") || eqIgnoreCase(t, "t") ||
        eqIgnoreCase(t, "yes") || eqIgnoreCase(t, "y") ||
        eqIgnoreCase(t, "on") || eqIgnoreCase(t, "1");
}

pub fn isBooleanableStr(value: []const u8): bool {
    if (booleanStr(value)) return true;
    const t = trim(value);
    return eqIgnoreCase(t, "false") || eqIgnoreCase(t, "f") ||
        eqIgnoreCase(t, "no") || eqIgnoreCase(t, "n") ||
        eqIgnoreCase(t, "off") || eqIgnoreCase(t, "0");
}

pub fn boolean(value: BoolInput): bool {
    return switch (value) {
        .Str => |s| booleanStr(s),
        .Num => |n| n == 1.0,
        .Bool => |b| b,
        .Other => false,
    };
}

pub fn isBooleanable(value: BoolInput): bool {
    return switch (value) {
        .Str => |s| isBooleanableStr(s),
        .Num => |n| n == 0.0 || n == 1.0,
        .Bool => true,
        .Other => false,
    };
}
