// packages/gix-config-value/src/boolean.cp — Git-config boolean value parser
// Recognizes 'yes'/'on'/'true' (true), 'no'/'off'/'false'/'' (false),
// and any valid git-config Integer (zero = false, nonzero = true).

import { eqIgnoreCase } from "cap:ascii";
import { ErrorKind, ConfigValueError } from "./error.cp";
import { Integer } from "./integer.cp";

pub const BOOL_ERR_MSG: []const u8 =
    "Booleans need to be 'no', 'off', 'false', '' or 'yes', 'on', 'true' or any number";

pub struct BooleanResult {
    pub value: Boolean = Boolean {},
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

pub fn parseTrue(val: []const u8): bool {
    return eqIgnoreCase(val, "yes") || eqIgnoreCase(val, "on") || eqIgnoreCase(val, "true");
}

pub fn parseFalse(val: []const u8): bool {
    return eqIgnoreCase(val, "no") ||
        eqIgnoreCase(val, "off") ||
        eqIgnoreCase(val, "false") ||
        val.len == 0;
}

pub struct Boolean {
    pub value: bool = false;

    pub static fn defaultVal(): Boolean {
        return Boolean { value: false };
    }

    pub static fn fromBool(val: bool): Boolean {
        return Boolean { value: val };
    }

    pub static fn tryFromBytes(input: []const u8): BooleanResult {
        if (parseTrue(input)) {
            return BooleanResult { value: Boolean { value: true } };
        }
        if (parseFalse(input)) {
            return BooleanResult { value: Boolean { value: false } };
        }
        const int_res = Integer.fromBytesI64(input);
        if (int_res.isOk()) {
            return BooleanResult { value: Boolean { value: int_res.value != 0 } };
        }
        return BooleanResult { err: ConfigValueError.validation(BOOL_ERR_MSG, input) };
    }

    pub static fn tryFromStr(s: []const u8): BooleanResult {
        return Boolean.tryFromBytes(s);
    }

    pub fn isTrue(): bool {
        return _.value;
    }

    pub fn toBool(): bool {
        return _.value;
    }

    pub fn asStr(): []const u8 {
        return if (_.value) "true" else "false";
    }

    pub fn eql(other: Boolean): bool {
        return _.value == other.value;
    }

    pub fn cmp(other: Boolean): i8 {
        if (_.value == other.value) {
            return 0;
        }
        return if (_.value) 1 else -1;
    }
}
