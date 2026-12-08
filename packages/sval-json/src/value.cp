// Pre-encoded JSON string value (`JsonStr`) that embeds raw JSON directly in sval streams.
// Ported 1:1 from crates.io/sval_json@2.22.0 src/value.rs.

import { SvalResult, DynStream } from "../../sval/src/index.cp";
import { JSON_VALUE } from "./tags.cp";

const std = @import("std");

/// A string containing pre-encoded JSON.
///
/// Streaming a `JsonStr` embeds its contents directly into the JSON output
/// rather than quoting and escaping it as a string.
pub struct JsonStr {
    pub raw: []const u8,

    /// Treat a string slice as native JSON.
    pub static fn init(json: []const u8): JsonStr {
        return JsonStr { raw: json };
    }

    /// Get the underlying JSON string slice.
    pub fn asStr(): []const u8 {
        return _.raw;
    }

    /// Get the underlying JSON byte slice.
    pub fn asBytes(): []const u8 {
        return _.raw;
    }

    /// Compare with another `JsonStr`.
    pub fn eql(other: JsonStr): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }

    /// Compare with a raw string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.raw, other);
    }

    /// Stream this `JsonStr` tagged with `JSON_VALUE` into `s`.
    pub fn streamTo(s: *DynStream): SvalResult {
        const r1 = s.taggedBegin(JSON_VALUE, null, null);
        if (!r1.ok) return r1;
        const r2 = s.text(_.raw);
        if (!r2.ok) return r2;
        return s.taggedEnd(JSON_VALUE, null, null);
    }
}

/// Convenience function to stream a raw JSON string slice into `s`.
pub fn streamJsonStr(s: *DynStream, raw_json: []const u8): SvalResult {
    const js = JsonStr.init(raw_json);
    return js.streamTo(s);
}
