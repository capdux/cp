// Source: npm/is-arguments@1.2.0 (https://github.com/inspect-js/is-arguments, MIT) | Upstream LOC: 44 -> CP LOC: 44 (100.0%)
import { strEq } from "cap:ascii";

pub struct ObjectValue {
    is_null: bool,
    is_object: bool,
    tag: string,
    has_to_string_tag: bool,
    has_length: bool,
    length_is_number: bool,
    length: i64,
    has_callee: bool,
    callee_tag: string,

    pub static fn fromTag(tag: string, has_to_string_tag: bool): ObjectValue {
        return ObjectValue{
            is_null: false, is_object: true, tag: tag, has_to_string_tag: has_to_string_tag,
            has_length: false, length_is_number: false, length: 0, has_callee: false, callee_tag: "",
        };
    }

    pub static fn nullValue(): ObjectValue {
        return ObjectValue{
            is_null: true, is_object: false, tag: "[object Null]", has_to_string_tag: false,
            has_length: false, length_is_number: false, length: 0, has_callee: false, callee_tag: "",
        };
    }
}

pub fn isStandardArguments(val: ObjectValue, supports_to_string_tag: bool): bool {
    if (supports_to_string_tag && !val.is_null && val.is_object && val.has_to_string_tag) {
        return false;
    }
    return strEq(val.tag, "[object Arguments]");
}

pub fn isLegacyArguments(val: ObjectValue, supports_to_string_tag: bool): bool {
    if (isStandardArguments(val, supports_to_string_tag)) return true;
    return !val.is_null && val.is_object && val.has_length && val.length_is_number
        && val.length >= 0 && !strEq(val.tag, "[object Array]")
        && val.has_callee && strEq(val.callee_tag, "[object Function]");
}

pub fn isArguments(val: ObjectValue): bool { return isStandardArguments(val, true); }
