// Type definitions for CP

import { strEq } from "cap:ascii";
export class ObjectValue {
    is_null: bool,
    is_object: bool,
    tag: string,
    has_to_string_tag: bool,
    has_length: bool,
    length_is_number: bool,
    length: i64,
    has_callee: bool,
    callee_tag: string,
    fn fromTag(tag: string, has_to_string_tag: bool): ObjectValue;
    fn nullValue(): ObjectValue;
}

export fn isStandardArguments(val: ObjectValue, supports_to_string_tag: bool): bool;
export fn isLegacyArguments(val: ObjectValue, supports_to_string_tag: bool): bool;
export fn isArguments(val: ObjectValue): bool;
