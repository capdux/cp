// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
export class ErrnoEntry {
    errno: i32,
    code: &[]u8,
    description: &[]u8,
}

export fn byErrno(code_num: i32): ErrnoEntry?;
export fn byCode(code_name: &[]u8): ErrnoEntry?;
export fn byCodeIgnoreCase(code_name: &[]u8): ErrnoEntry?;
export fn description(code_num: i32): (&[]u8)?;
export fn codeFromErrno(code_num: i32): (&[]u8)?;
export fn errnoFromCode(code_name: &[]u8): i32?;
export fn lookup(query: &[]u8): ErrnoEntry?;
export class CustomError {
    err_type: &[]u8,
    name: &[]u8,
    message: &[]u8,
    cause_message: (&[]u8)?,
    errno: i32?,
    code: (&[]u8)?,
    path: (&[]u8)?,
}

export fn createError(err_type: &[]u8, message: &[]u8, cause_message: (&[]u8)?): CustomError;
export fn createFilesystemError(alloc: std.mem.Allocator, err_num: i32, code_name: (&[]u8)?, path: (&[]u8)?, fallback_msg: &[]u8): !CustomError;
