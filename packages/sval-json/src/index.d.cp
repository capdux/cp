// Type definitions for CP

import { SvalValue, Token, stream } from "../../sval/src/index.cp";
import { JsonErrorKind, JsonError, JsonWriteResult } from "./error.cp";
import { JSON_VALUE, JSON_TEXT, JSON_NUMBER } from "./tags.cp";
import { JsonStr, streamJsonStr } from "./value.cp";
import { TextHandlerKind, NumberTextHandler, escapeStrToList, JsonFormatter } from "./formatter.cp";
export class OwnedJsonResult {
    ok: bool,
    data: ([]u8)?,
    err: JsonError,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn asStr(): &[]u8;
}

export fn streamToString(allocator: std.mem.Allocator, value: SvalValue): OwnedJsonResult;
export fn streamToVec(allocator: std.mem.Allocator, value: SvalValue): OwnedJsonResult;
export fn streamToBuf(allocator: std.mem.Allocator, value: SvalValue, out_buf: []u8): JsonWriteResult;
export fn streamTokensToString(allocator: std.mem.Allocator, tokens: &[]Token): OwnedJsonResult;
