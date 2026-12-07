// Type definitions for CP

import { strEq } from "cap:ascii";
export enum ArgKind {
    string_val,
    number_val,
    boolean_val,
    array_val,
    object_val,
    function_val,
    error_val,
    null_val
}

export enum ErrorCode {
    EMISSINGARG,
    EUNKNOWNTYPE,
    EINVALIDTYPE,
    EWRONGARGCOUNT,
    ETOOMANYERRORTYPES
}

export class ValidationError {
    code: ErrorCode,
    arg_index: usize,
    message: [192]u8,
    msg_len: usize,
    fn msgSlice(): &[]u8;
}

export fn typeLabel(code: u8): (&[]u8)?;
export fn matchesType(code: u8, kind: ArgKind): bool;
export fn makeErr(code: ErrorCode, arg_index: usize, text: &[]u8): ValidationError;
export fn addUnique(list: &mut [64][32]u8, lens: &mut [64]usize, count: &mut usize, schema: &[]u8);
export fn validate(raw_schemas: &[]u8, args: &[]ArgKind): ValidationError?;
