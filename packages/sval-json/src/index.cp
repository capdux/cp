// Source: crates.io/sval_json@2.22.0 (https://github.com/sval-rs/sval, Apache-2.0 OR MIT) | Upstream LOC: 1066 -> CP LOC: 950 (89.1%)
//
// JSON serialization support for `sval` (`sval_json` v2.22.0).
// Streams any `sval::SvalValue` or `sval::Token` sequence into serde-compatible JSON.

import {
    SvalValue,
    Token,
    stream,
} from "../../sval/src/index.cp";
import { JsonErrorKind, JsonError, JsonWriteResult } from "./error.cp";
import { JSON_VALUE, JSON_TEXT, JSON_NUMBER } from "./tags.cp";
import { JsonStr, streamJsonStr } from "./value.cp";
import {
    TextHandlerKind,
    NumberTextHandler,
    escapeStrToList,
    JsonFormatter,
} from "./formatter.cp";

const std = @import("std");

export {
    JsonErrorKind,
    JsonError,
    JsonWriteResult,
    JSON_VALUE,
    JSON_TEXT,
    JSON_NUMBER,
    JsonStr,
    streamJsonStr,
    TextHandlerKind,
    NumberTextHandler,
    escapeStrToList,
    JsonFormatter,
};

/// Owned JSON string result returned by `streamToString` / `streamToVec`.
pub struct OwnedJsonResult {
    pub ok: bool,
    pub data: ([]u8)?,
    pub err: JsonError,
    pub allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        if (_.data != null) {
            unsafe { _.allocator.free(_.data.?); }
            _.data = null;
        }
    }

    pub fn asStr(): []const u8 {
        if (_.data != null) {
            return _.data.?;
        }
        return "";
    }
}

/// Stream a `SvalValue` as a newly allocated JSON UTF-8 string (`sval_json::stream_to_string`).
pub fn streamToString(allocator: std.mem.Allocator, value: SvalValue): OwnedJsonResult {
    let fmt = JsonFormatter.init(allocator);
    let ds = fmt.asStream();
    const res = stream(&ds, value);
    if (!res.ok) {
        const e = fmt.err ?? JsonError.generic();
        fmt.deinit();
        return OwnedJsonResult {
            ok: false,
            data: null,
            err: e,
            allocator: allocator,
        };
    }
    const owned = fmt.toOwnedSlice() catch {
        fmt.deinit();
        return OwnedJsonResult {
            ok: false,
            data: null,
            err: JsonError.bufferOverflow(),
            allocator: allocator,
        };
    };
    return OwnedJsonResult {
        ok: true,
        data: owned,
        err: JsonError.none(),
        allocator: allocator,
    };
}

/// Alias for `streamToString` mirroring `sval_json::stream_to_vec`.
pub fn streamToVec(allocator: std.mem.Allocator, value: SvalValue): OwnedJsonResult {
    return streamToString(allocator, value);
}

/// Stream a `SvalValue` as JSON into a caller-provided fixed byte buffer.
pub fn streamToBuf(allocator: std.mem.Allocator, value: SvalValue, out_buf: []u8): JsonWriteResult {
    let fmt = JsonFormatter.init(allocator);
    defer fmt.deinit();
    let ds = fmt.asStream();
    const res = stream(&ds, value);
    if (!res.ok) {
        return JsonWriteResult.fail(fmt.err ?? JsonError.generic());
    }
    const bytes = fmt.asStr();
    if (bytes.len > out_buf.len) {
        return JsonWriteResult.fail(JsonError.bufferOverflow());
    }
    let i: usize = 0;
    while (i < bytes.len) {
        out_buf[i] = bytes[i];
        i += 1;
    }
    return JsonWriteResult.success(out_buf[0..bytes.len]);
}

/// Stream a recorded slice of `sval::Token`s as a newly allocated JSON string.
pub fn streamTokensToString(allocator: std.mem.Allocator, tokens: []const Token): OwnedJsonResult {
    let fmt = JsonFormatter.init(allocator);
    let ds = fmt.asStream();
    const res = ds.replayTokens(tokens);
    if (!res.ok) {
        const e = fmt.err ?? JsonError.generic();
        fmt.deinit();
        return OwnedJsonResult {
            ok: false,
            data: null,
            err: e,
            allocator: allocator,
        };
    }
    const owned = fmt.toOwnedSlice() catch {
        fmt.deinit();
        return OwnedJsonResult {
            ok: false,
            data: null,
            err: JsonError.bufferOverflow(),
            allocator: allocator,
        };
    };
    return OwnedJsonResult {
        ok: true,
        data: owned,
        err: JsonError.none(),
        allocator: allocator,
    };
}
