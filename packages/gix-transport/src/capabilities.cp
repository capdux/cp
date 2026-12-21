// Server capability parsing and protocol V0/V1/V2 handshake detection.
// Ported from `crates.io/gix-transport@0.63.0` (`src/client/capabilities.rs`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { PacketLineRef, TextRef, StreamingPeekableIter } from "gix-packetline";
import { Protocol, ErrorClass, TransportError } from "./types.cp";

/// Iterator over space-separated values of a single `Capability`.
pub struct CapabilityValueIter {
    remaining: []const u8;
    done: bool;

    /// Construct a value iterator over a space-separated byte slice.
    pub static fn init(val: []const u8): CapabilityValueIter {
        return CapabilityValueIter { remaining: val, done: false };
    }

    /// Return the next space-separated token, or `null` when exhausted.
    pub fn next(*_): ([]const u8)? {
        if (_.done) return null;
        if (pos := std.mem.indexOfScalar(u8, _.remaining, ' ')) {
            const item = _.remaining[0..pos];
            _.remaining = _.remaining[pos + 1 ..];
            return item;
        }
        _.done = true;
        return _.remaining;
    }
}

/// The name (and optional value) of a single server capability.
pub struct Capability {
    pub raw: []const u8 = "";

    /// Construct a `Capability` from a raw byte slice.
    pub static fn init(raw: []const u8): Capability {
        return Capability { raw: raw };
    }

    /// Return the name of the capability (the portion before `'='`, or the entire slice).
    pub fn name(): []const u8 {
        if (eq := std.mem.indexOfScalar(u8, _.raw, '=')) {
            return _.raw[0..eq];
        }
        return _.raw;
    }

    /// Return the value associated with the capability (everything after the first `'='`), or `null`.
    pub fn value(): ([]const u8)? {
        if (eq := std.mem.indexOfScalar(u8, _.raw, '=')) {
            return _.raw[eq + 1 ..];
        }
        return null;
    }

    /// Return an iterator over space-separated values of this capability, or `null` if it has no value.
    pub fn values(): CapabilityValueIter? {
        if (val := _.value()) {
            return CapabilityValueIter.init(val);
        }
        return null;
    }

    /// Return `true` if its space-separated `value()` contains `want`, `false` if not, or `null` if there is no value.
    pub fn supports(want: []const u8): bool? {
        let iter = _.values() ?? return null;
        while (item := iter.next()) {
            if (std.mem.eql(u8, item, want)) return true;
        }
        return false;
    }

    /// Return the raw underlying slice.
    pub fn asBytes(): []const u8 {
        return _.raw;
    }

    /// Check equality with another `Capability`.
    pub fn eql(other: Capability): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }
}

/// Iterator over all capabilities stored in a `Capabilities` instance.
pub struct CapabilityIter {
    remaining: []const u8;
    value_sep: u8;
    done: bool;

    /// Construct a `CapabilityIter` over `data` separated by `value_sep`.
    pub static fn init(data: []const u8, value_sep: u8): CapabilityIter {
        return CapabilityIter {
            remaining: data,
            value_sep: value_sep,
            done: false,
        };
    }

    /// Return the next `Capability`, or `null` when exhausted.
    pub fn next(*_): Capability? {
        if (_.done) return null;
        if (pos := std.mem.indexOfScalar(u8, _.remaining, _.value_sep)) {
            const part = _.remaining[0..pos];
            _.remaining = _.remaining[pos + 1 ..];
            return Capability.init(part);
        }
        _.done = true;
        return Capability.init(_.remaining);
    }
}

/// Result of parsing V1 capabilities embedded after a NUL byte in a ref line.
pub struct CapabilitiesFromBytesResult {
    pub ok: bool = false;
    pub capabilities: Capabilities = Capabilities {};
    pub delimiter_pos: usize = 0;
    pub err: TransportError = TransportError {};

    /// Construct a successful result.
    pub static fn success(caps: Capabilities, delimiter_pos: usize): CapabilitiesFromBytesResult {
        return CapabilitiesFromBytesResult {
            ok: true,
            capabilities: caps,
            delimiter_pos: delimiter_pos,
            err: TransportError.ok(),
        };
    }

    /// Construct a failure result.
    pub static fn fail(err: TransportError): CapabilitiesFromBytesResult {
        return CapabilitiesFromBytesResult {
            ok: false,
            capabilities: Capabilities {},
            delimiter_pos: 0,
            err: err,
        };
    }
}

/// Result of parsing V2 capabilities from newline-separated lines.
pub struct CapabilitiesParseResult {
    pub ok: bool = false;
    pub capabilities: Capabilities = Capabilities {};
    pub err: TransportError = TransportError {};

    /// Construct a successful result.
    pub static fn success(caps: Capabilities): CapabilitiesParseResult {
        return CapabilitiesParseResult {
            ok: true,
            capabilities: caps,
            err: TransportError.ok(),
        };
    }

    /// Construct a failure result.
    pub static fn fail(err: TransportError): CapabilitiesParseResult {
        return CapabilitiesParseResult {
            ok: false,
            capabilities: Capabilities {},
            err: err,
        };
    }
}

/// Result of extracting a protocol version from a handshake text line.
pub struct ExtractProtocolResult {
    pub ok: bool = false;
    pub protocol: Protocol = Protocol.V1;
    pub err: TransportError = TransportError {};
}

/// Trim leading and trailing ASCII whitespace (`' '`, `'\t'`, `'\r'`, `'\n'`).
fn trimAsciiWhitespace(input: []const u8): []const u8 {
    return std.mem.trim(u8, input, " \t\r\n");
}

/// A structure representing multiple capabilities or features advertised by a Git server.
pub struct Capabilities {
    pub data: []u8 = &.{};
    pub value_sep: u8 = '\n';
    pub owned: bool = false;

    /// Construct minimal default capabilities required for Protocol V0 fallback.
    pub static fn defaultMinimal(alloc: std.mem.Allocator): Capabilities {
        const res = Capabilities.fromLines(alloc, "version 2\nmulti_ack_detailed\nside-band-64k\n");
        if (res.ok) return res.capabilities;
        return Capabilities {};
    }

    /// Parse V1 capabilities encoded behind a NUL (`0x00`) byte in a ref advertisement line.
    /// Returns the parsed `Capabilities` and the index of the NUL byte delimiter.
    pub static fn fromBytes(alloc: std.mem.Allocator, bytes: []const u8): CapabilitiesFromBytesResult {
        const delim_opt = std.mem.indexOfScalar(u8, bytes, 0);
        if (delim_opt == null) {
            if (std.mem.eql(u8, bytes, "version 1") || std.mem.eql(u8, bytes, "version 1\n")) {
                return CapabilitiesFromBytesResult.fail(TransportError.capabilities(
                    "Capabilities were missing entirely as there was no 0 byte",
                    ErrorClass.Unsupported,
                ));
            }
            return CapabilitiesFromBytesResult.fail(TransportError.capabilities(
                "Capabilities were missing entirely as there was no 0 byte",
                ErrorClass.Corruption,
            ));
        }
        const delimiter_pos = delim_opt.?;

        if (delimiter_pos + 1 == bytes.len) {
            return CapabilitiesFromBytesResult.fail(TransportError.capabilities(
                "there was not a single capability behind the delimiter",
                ErrorClass.Corruption,
            ));
        }

        const cap_slice = bytes[delimiter_pos + 1 ..];
        const copy = unsafe { alloc.dupe(u8, cap_slice) } catch {
            return CapabilitiesFromBytesResult.fail(TransportError.io(.OutOfMemory, "failed to allocate capabilities"));
        };
        return CapabilitiesFromBytesResult.success(Capabilities {
            data: copy,
            value_sep: ' ',
            owned: true,
        }, delimiter_pos);
    }

    /// Parse V2 capabilities from newline-separated lines starting with `"version 2"`.
    pub static fn fromLines(alloc: std.mem.Allocator, lines_buf: []const u8): CapabilitiesParseResult {
        const trimmed = trimAsciiWhitespace(lines_buf);
        if (trimmed.len == 0) {
            return CapabilitiesParseResult.fail(TransportError.capabilities(
                "a version line was expected, but none was retrieved",
                ErrorClass.Corruption,
            ));
        }

        let first_end: usize = trimmed.len;
        let rest_start: usize = trimmed.len;
        if (nl := std.mem.indexOfScalar(u8, trimmed, '\n')) {
            first_end = nl;
            rest_start = nl + 1;
            if (first_end > 0 && trimmed[first_end - 1] == '\r') {
                first_end -= 1;
            }
        }
        const version_line = trimmed[0..first_end];

        const space_opt = std.mem.indexOfScalar(u8, version_line, ' ');
        if (space_opt == null) {
            return CapabilitiesParseResult.fail(TransportError.capabilities(
                "expected 'version X'",
                ErrorClass.Corruption,
            ));
        }
        const space_pos = space_opt.?;
        const name = version_line[0..space_pos];
        const value = version_line[space_pos..];

        if (!std.mem.eql(u8, name, "version")) {
            return CapabilitiesParseResult.fail(TransportError.capabilities(
                "expected 'version X'",
                ErrorClass.Corruption,
            ));
        }
        if (!std.mem.eql(u8, value, " 2")) {
            return CapabilitiesParseResult.fail(TransportError.capabilities(
                "Got unsupported version, expected 2",
                ErrorClass.Unsupported,
            ));
        }

        const rest = trimmed[rest_start..];
        const copy = unsafe { alloc.dupe(u8, rest) } catch {
            return CapabilitiesParseResult.fail(TransportError.io(.OutOfMemory, "failed to allocate capabilities"));
        };
        return CapabilitiesParseResult.success(Capabilities {
            data: copy,
            value_sep: '\n',
            owned: true,
        });
    }

    /// Extract the protocol version indicated by the first handshake text line.
    pub static fn extractProtocol(alloc: std.mem.Allocator, capabilities_or_version: TextRef): ExtractProtocolResult {
        const line = capabilities_or_version.asSlice();
        if (std.mem.startsWith(u8, line, "version ")) {
            if (line.len != "version X".len) {
                return ExtractProtocolResult {
                    ok: false,
                    protocol: Protocol.V1,
                    err: TransportError.unsupportedProtocolVersionOwned(alloc, line),
                };
            }
            if (std.mem.endsWith(u8, line, "1")) {
                return ExtractProtocolResult { ok: true, protocol: Protocol.V1, err: TransportError.ok() };
            }
            if (std.mem.endsWith(u8, line, "2")) {
                return ExtractProtocolResult { ok: true, protocol: Protocol.V2, err: TransportError.ok() };
            }
            return ExtractProtocolResult {
                ok: false,
                protocol: Protocol.V1,
                err: TransportError.unsupportedProtocolVersionOwned(alloc, line),
            };
        }
        return ExtractProtocolResult { ok: true, protocol: Protocol.V1, err: TransportError.ok() };
    }

    /// Return `true` if `feature` is present in this list of capabilities.
    pub fn contains(feature: []const u8): bool {
        return _.capability(feature) != null;
    }

    /// Return the capability matching `name`, or `null` if absent.
    pub fn capability(name: []const u8): Capability? {
        let it = _.iter();
        while (cap := it.next()) {
            if (std.mem.eql(u8, cap.name(), name)) return cap;
        }
        return null;
    }

    /// Return an iterator over all capabilities.
    pub fn iter(): CapabilityIter {
        return CapabilityIter.init(_.data, _.value_sep);
    }

    /// Count the number of capabilities.
    pub fn count(): usize {
        if (_.data.len == 0) return 0;
        let n: usize = 0;
        let it = _.iter();
        while (cap := it.next()) {
            if (cap.raw.len > 0) n += 1;
        }
        return n;
    }

    /// Clone this `Capabilities` using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): Capabilities? {
        const copy = unsafe { alloc.dupe(u8, _.data) } catch return null;
        return Capabilities {
            data: copy,
            value_sep: _.value_sep,
            owned: true,
        };
    }

    /// Free owned capability bytes.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.data.len > 0) {
            unsafe { alloc.free(_.data); }
        }
        _.data = &.{};
        _.owned = false;
    }
}

/// Handshake outcome produced by `detectHandshake` from a packet-line stream.
pub struct DetectedHandshake {
    pub ok: bool = false;
    pub capabilities: Capabilities = Capabilities {};
    pub protocol: Protocol = Protocol.V2;
    /// `true` when protocol V0 or V1 is negotiated and remote refs remain to be read from the stream.
    pub has_refs: bool = false;
    pub err: TransportError = TransportError {};

    /// Free owned resources.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.capabilities.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// Detect the server's protocol version (V0, V1, or V2) and parse capabilities from a
/// `StreamingPeekableIter(R)` reader.
///
/// Mirrors `client::capabilities::blocking_recv::Handshake::from_lines_with_version_detection`
/// and `async_recv::Handshake::from_lines_with_version_detection`.
pub fn detectHandshakeFromIter(
    comptime R: type,
    alloc: std.mem.Allocator,
    rd: *StreamingPeekableIter(R),
): DetectedHandshake {
    // Enable ERR line detection for the handshake and all subsequent requests.
    rd.failOnErrLines(true);

    const peek_res = rd.peekLine() catch |e| {
        return DetectedHandshake {
            ok: false,
            err: TransportError.lineDecode(@errorName(e)),
        };
    };

    if (peeked := peek_res) {
        const text_opt = peeked.asText();
        if (text_opt == null) {
            return DetectedHandshake {
                ok: false,
                err: TransportError.expectedLine("text"),
            };
        }
        const text = text_opt.?;

        const proto_res = Capabilities.extractProtocol(alloc, text);
        if (!proto_res.ok) {
            return DetectedHandshake {
                ok: false,
                err: proto_res.err,
            };
        }

        switch (proto_res.protocol) {
            .V0 => {
                return DetectedHandshake {
                    ok: true,
                    capabilities: Capabilities.defaultMinimal(alloc),
                    protocol: Protocol.V0,
                    has_refs: true,
                    err: TransportError.ok(),
                };
            },
            .V1 => {
                const raw_line = text.asSlice();
                const cap_res = Capabilities.fromBytes(alloc, raw_line);
                if (!cap_res.ok) {
                    return DetectedHandshake {
                        ok: false,
                        err: cap_res.err,
                    };
                }
                rd.peekBufferReplaceAndTruncate(cap_res.delimiter_pos, '\n') catch {};
                return DetectedHandshake {
                    ok: true,
                    capabilities: cap_res.capabilities,
                    protocol: Protocol.V1,
                    has_refs: true,
                    err: TransportError.ok(),
                };
            },
            .V2 => {
                let buf = OwnedBytes.init(alloc);

                while (true) {
                    const line_opt = rd.readLine() catch |e| {
                        return DetectedHandshake {
                            ok: false,
                            err: TransportError.lineDecode(@errorName(e)),
                        };
                    };
                    const line = line_opt ?? break;
                    if (slice := line.asSlice()) {
                        buf.appendSlice(slice) catch {
                            return DetectedHandshake {
                                ok: false,
                                err: TransportError.io(.OutOfMemory, "failed to buffer V2 capabilities"),
                            };
                        };
                        if (buf.items.len == 0 || buf.items[buf.items.len - 1] != '\n') {
                            buf.appendByte('\n') catch {
                                return DetectedHandshake {
                                    ok: false,
                                    err: TransportError.io(.OutOfMemory, "failed to buffer V2 capabilities"),
                                };
                            };
                        }
                    } else {
                        break;
                    }
                }

                const cap_res = Capabilities.fromLines(alloc, buf.items);
                if (!cap_res.ok) {
                    return DetectedHandshake {
                        ok: false,
                        err: cap_res.err,
                    };
                }
                return DetectedHandshake {
                    ok: true,
                    capabilities: cap_res.capabilities,
                    protocol: Protocol.V2,
                    has_refs: false,
                    err: TransportError.ok(),
                };
            },
        }
    }

    // Immediate flush/EOF with no lines -> Protocol V0 fallback.
    return DetectedHandshake {
        ok: true,
        capabilities: Capabilities.defaultMinimal(alloc),
        protocol: Protocol.V0,
        has_refs: true,
        err: TransportError.ok(),
    };
}
