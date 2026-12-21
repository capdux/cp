// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// JWT Header, Enc, Zip, and Extras definitions with RFC 7515 Section 4.1.11 `crit` / `b64` validation.

import { JsonParser, JsonValue, JsonTag, JsonSerializer } from "cap:json";
import { JwtError, ErrorKind, JwtResult, new_error, strEql } from "./errors.cp";
import { Algorithm } from "./algorithms.cp";
import { Jwk } from "./jwk.cp";
import { b64_decode, b64_encode, b64_standard_decode } from "./serialization.cp";

const ZIP_SERIAL_DEFLATE: string = "DEF";
const ENC_A128CBC_HS256: string = "A128CBC-HS256";
const ENC_A192CBC_HS384: string = "A192CBC-HS384";
const ENC_A256CBC_HS512: string = "A256CBC-HS512";
const ENC_A128GCM: string = "A128GCM";
const ENC_A192GCM: string = "A192GCM";
const ENC_A256GCM: string = "A256GCM";

/// Encryption algorithm for encrypted payloads.
///
/// Defined in [RFC7516#4.1.2](https://datatracker.ietf.org/doc/html/rfc7516#section-4.1.2).
/// Values defined in [RFC7518#5.1](https://datatracker.ietf.org/doc/html/rfc7518#section-5.1).
@[Clone, Debug, PartialEq, Eq, Hash]
pub enum Enc {
    /// AES_128_CBC_HMAC_SHA_256 authenticated encryption.
    A128CBC_HS256,
    /// AES_192_CBC_HMAC_SHA_384 authenticated encryption.
    A192CBC_HS384,
    /// AES_256_CBC_HMAC_SHA_512 authenticated encryption.
    A256CBC_HS512,
    /// AES GCM using 128-bit key.
    A128GCM,
    /// AES GCM using 192-bit key.
    A192GCM,
    /// AES GCM using 256-bit key.
    A256GCM,
    /// Non-standard / custom encryption algorithm identifier.
    Other(string),

    /// Parses an RFC 7518 `"enc"` string into `Enc`.
    pub static fn from_str(s: string): Enc {
        if (strEql(s, ENC_A128CBC_HS256)) { return .A128CBC_HS256; }
        if (strEql(s, ENC_A192CBC_HS384)) { return .A192CBC_HS384; }
        if (strEql(s, ENC_A256CBC_HS512)) { return .A256CBC_HS512; }
        if (strEql(s, ENC_A128GCM)) { return .A128GCM; }
        if (strEql(s, ENC_A192GCM)) { return .A192GCM; }
        if (strEql(s, ENC_A256GCM)) { return .A256GCM; }
        return .Other(s);
    }

    /// Serializes `Enc` to its RFC 7518 string identifier.
    pub fn as_str(): string {
        return match (_) {
            .A128CBC_HS256 => ENC_A128CBC_HS256,
            .A192CBC_HS384 => ENC_A192CBC_HS384,
            .A256CBC_HS512 => ENC_A256CBC_HS512,
            .A128GCM => ENC_A128GCM,
            .A192GCM => ENC_A192GCM,
            .A256GCM => ENC_A256GCM,
            .Other(v) => v,
        };
    }
}

/// Compression applied to plaintext.
///
/// Defined in [RFC7516#4.1.3](https://datatracker.ietf.org/doc/html/rfc7516#section-4.1.3).
@[Clone, Debug, PartialEq, Eq, Hash]
pub enum Zip {
    /// DEFLATE compression (`"DEF"`).
    Deflate,
    /// Non-standard / custom compression identifier.
    Other(string),

    /// Parses a `"zip"` header value into `Zip`.
    pub static fn from_str(s: string): Zip {
        if (strEql(s, ZIP_SERIAL_DEFLATE)) { return .Deflate; }
        return .Other(s);
    }

    /// Serializes `Zip` to its string identifier.
    pub fn as_str(): string {
        return match (_) {
            .Deflate => ZIP_SERIAL_DEFLATE,
            .Other(v) => v,
        };
    }
}

/// Value stored in a non-standard JWT header field (`Extras`).
@[Clone, Debug, PartialEq]
pub enum ExtraValue {
    /// JSON `null`.
    Null,
    /// JSON boolean.
    Bool(bool),
    /// JSON integer.
    Int(i64),
    /// JSON float.
    Float(f64),
    /// JSON string.
    Str(string),
    /// Raw JSON representation for nested objects/arrays.
    RawJson(string),
}

/// Single key/value entry inside `Extras`.
@[Clone, Debug]
pub struct ExtraEntry {
    /// Header parameter name.
    pub key: string,
    /// Header parameter value.
    pub value: ExtraValue,
}

/// Any additional non-standard headers not defined in [RFC7515#4.1](https://datatracker.ietf.org/doc/html/rfc7515#section-4.1).
///
/// Mirrors `jsonwebtoken::header::Extras`.
@[Clone, Debug]
pub struct Extras {
    /// Stored extra header key-value entries.
    pub entries: std.ArrayList(ExtraEntry),

    /// Creates an empty `Extras` map.
    pub static fn default(): Extras {
        return Extras { entries: .{} };
    }

    /// Inserts or replaces a key-value entry in `Extras`.
    pub fn insert(*_, alloc: std.mem.Allocator, key: string, val: ExtraValue): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (strEql(_.entries.items[i].key, key)) {
                _.entries.items[i].value = val;
                return true;
            }
            i += 1;
        }
        _.entries.append(alloc, ExtraEntry { key: key, value: val }) catch return false;
        return true;
    }

    /// Convenience helper to insert a string extra header.
    pub fn insert_str(*_, alloc: std.mem.Allocator, key: string, val: string): bool {
        return _.insert(alloc, key, .Str(val));
    }

    /// Convenience helper to insert a boolean extra header.
    pub fn insert_bool(*_, alloc: std.mem.Allocator, key: string, val: bool): bool {
        return _.insert(alloc, key, .Bool(val));
    }

    /// Convenience helper to insert an integer extra header.
    pub fn insert_int(*_, alloc: std.mem.Allocator, key: string, val: i64): bool {
        return _.insert(alloc, key, .Int(val));
    }

    /// Looks up the raw `ExtraValue` associated with `key`, if present.
    pub fn get(key: string): ExtraValue? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (strEql(_.entries.items[i].key, key)) {
                return _.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Looks up a boolean extra header value.
    /// Returns `Ok(null)` if absent, `Ok(bool)` if boolean, or `Err(InvalidToken)` if wrong type.
    pub fn get_bool(key: string): JwtResult<bool?> {
        if (val := _.get(key)) {
            return match (val) {
                .Bool(b) => JwtResult<bool?>.ok(b),
                else => JwtResult<bool?>.fail_kind(.InvalidToken),
            };
        }
        return JwtResult<bool?>.ok(null);
    }

    /// Looks up a string extra header value.
    pub fn get_str(key: string): JwtResult<string?> {
        if (val := _.get(key)) {
            return match (val) {
                .Str(s) => JwtResult<string?>.ok(s),
                else => JwtResult<string?>.fail_kind(.InvalidToken),
            };
        }
        return JwtResult<string?>.ok(null);
    }

    /// Looks up an integer extra header value.
    pub fn get_int(key: string): JwtResult<i64?> {
        if (val := _.get(key)) {
            return match (val) {
                .Int(n) => JwtResult<i64?>.ok(n),
                else => JwtResult<i64?>.fail_kind(.InvalidToken),
            };
        }
        return JwtResult<i64?>.ok(null);
    }

    /// Returns the number of extra header entries.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns true if no extra headers are present.
    pub fn is_empty(): bool {
        return _.entries.items.len == 0;
    }

    /// Releases allocated storage for extra header entries.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }
}

fn appendJsonBytes(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, s: []const u8): bool {
    buf.appendSlice(alloc, s) catch return false;
    return true;
}

fn appendJsonEscapedString(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, s: string): bool {
    if (!appendJsonBytes(buf, alloc, "\"")) { return false; }
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == 34) {
            if (!appendJsonBytes(buf, alloc, "\\\"")) { return false; }
        } else if (c == 92) {
            if (!appendJsonBytes(buf, alloc, "\\\\")) { return false; }
        } else if (c == 10) {
            if (!appendJsonBytes(buf, alloc, "\\n")) { return false; }
        } else if (c == 13) {
            if (!appendJsonBytes(buf, alloc, "\\r")) { return false; }
        } else if (c == 9) {
            if (!appendJsonBytes(buf, alloc, "\\t")) { return false; }
        } else {
            buf.append(alloc, c) catch return false;
        }
        i += 1;
    }
    return appendJsonBytes(buf, alloc, "\"");
}

fn appendJsonFieldStr(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, first: *bool, key: string, val: string): bool {
    if (!first.*) {
        if (!appendJsonBytes(buf, alloc, ",")) { return false; }
    }
    first.* = false;
    if (!appendJsonEscapedString(buf, alloc, key)) { return false; }
    if (!appendJsonBytes(buf, alloc, ":")) { return false; }
    return appendJsonEscapedString(buf, alloc, val);
}

fn appendJsonFieldStrList(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, first: *bool, key: string, items: []const string): bool {
    if (!first.*) {
        if (!appendJsonBytes(buf, alloc, ",")) { return false; }
    }
    first.* = false;
    if (!appendJsonEscapedString(buf, alloc, key)) { return false; }
    if (!appendJsonBytes(buf, alloc, ":[")) { return false; }
    let i: usize = 0;
    while (i < items.len) {
        if (i > 0) {
            if (!appendJsonBytes(buf, alloc, ",")) { return false; }
        }
        if (!appendJsonEscapedString(buf, alloc, items[i])) { return false; }
        i += 1;
    }
    return appendJsonBytes(buf, alloc, "]");
}

/// A basic JWT header: `alg` defaults to `HS256` and `typ` is automatically
/// set to `"JWT"`. All other fields are optional.
///
/// Mirrors `jsonwebtoken::Header` (RFC 7515 Section 4.1).
@[Clone, Debug]
pub struct Header {
    /// The type of JWS: defaults to `"JWT"` (RFC 7515 Section 4.1.9).
    pub typ: string?,
    /// The algorithm used (RFC 7515 Section 4.1.1).
    pub alg: Algorithm,
    /// Content type (RFC 7519 Section 5.2).
    pub cty: string?,
    /// JSON Key URL (RFC 7515 Section 4.1.2).
    pub jku: string?,
    /// JSON Web Key (RFC 7515 Section 4.1.3).
    pub jwk: Jwk?,
    /// Key ID (RFC 7515 Section 4.1.4).
    pub kid: string?,
    /// X.509 URL (RFC 7515 Section 4.1.5).
    pub x5u: string?,
    /// X.509 certificate chain: base64-encoded ASN.1 DER certificates (RFC 7515 Section 4.1.6).
    pub x5c: ([]const string)?,
    /// X.509 SHA-1 certificate thumbprint (RFC 7515 Section 4.1.7).
    pub x5t: string?,
    /// X.509 SHA-256 certificate thumbprint, serialized as `"x5t#S256"` (RFC 7515 Section 4.1.8).
    pub x5t_s256: string?,
    /// Critical header fields that must be understood by the receiver (RFC 7515 Section 4.1.11).
    pub crit: ([]const string)?,
    /// Encryption algorithm for JWE payloads (`"enc"`).
    pub enc: Enc?,
    /// Compression applied to plaintext (`"zip"`).
    pub zip: Zip?,
    /// ACME: The URL to which this JWS object is directed (RFC 8555 Section 6.4).
    pub url: string?,
    /// ACME: Random data for preventing replay attacks (RFC 8555 Section 6.5.2).
    pub nonce: string?,
    /// Additional non-standard header fields flattened at root level.
    pub extras: Extras,

    /// Returns a JWT header with the algorithm given and `typ = "JWT"`.
    pub static fn new(algorithm: Algorithm): Header {
        return Header {
            typ: "JWT",
            alg: algorithm,
            cty: null,
            jku: null,
            jwk: null,
            kid: null,
            x5u: null,
            x5c: null,
            x5t: null,
            x5t_s256: null,
            crit: null,
            enc: null,
            zip: null,
            url: null,
            nonce: null,
            extras: Extras.default(),
        };
    }

    /// Returns a JWT header using the default Algorithm (`HS256`).
    pub static fn default(): Header {
        return Header.new(Algorithm.default());
    }

    /// Converts a Base64URL-encoded header segment into `Header` with full RFC 7515
    /// `b64` and `crit` validation.
    ///
    /// Mirrors `jsonwebtoken::Header::from_encoded`.
    pub static fn from_encoded(alloc: std.mem.Allocator, encoded_part: []const u8): JwtResult<Header> {
        const header_res = Header.from_encoded_unchecked(alloc, encoded_part);
        if (header_res.is_err()) {
            return header_res;
        }
        const header = header_res.unwrap();

        // If `b64` doesn't parse as bool, reject.
        const b64_res = header.extras.get_bool("b64");
        if (b64_res.is_err()) {
            return JwtResult<Header>.fail_kind(.InvalidToken);
        }
        const b64 = b64_res.unwrap();
        // If `b64` is present and false, reject (detached unencoded payloads are unsupported).
        if (b64_val := b64) {
            if (!b64_val) {
                return JwtResult<Header>.fail_kind(.InvalidToken);
            }
        }

        if (crit_list := header.crit) {
            // `crit` must not be empty (RFC 7515 Section 4.1.11).
            if (crit_list.len == 0) {
                return JwtResult<Header>.fail_kind(.InvalidToken);
            }
            // Reject `crit` with duplicated or multiple entries; only `["b64"]` is supported.
            if (crit_list.len != 1) {
                return JwtResult<Header>.fail_kind(.InvalidToken);
            }
            if (!strEql(crit_list[0], "b64") || b64 == null) {
                return JwtResult<Header>.fail_kind(.InvalidToken);
            }
        }

        return JwtResult<Header>.ok(header);
    }

    /// Converts a Base64URL-encoded header segment into `Header` without `crit`/`b64` validation.
    ///
    /// Mirrors `jsonwebtoken::Header::from_encoded_unchecked`.
    pub static fn from_encoded_unchecked(alloc: std.mem.Allocator, encoded_part: []const u8): JwtResult<Header> {
        const decoded_res = b64_decode(alloc, encoded_part);
        if (decoded_res.is_err()) {
            return JwtResult<Header>.fail(decoded_res.unwrap_err());
        }
        const decoded = decoded_res.unwrap();
        return Header.from_json(alloc, decoded);
    }

    /// Parses a `Header` from a decoded UTF-8 JSON byte slice.
    pub static fn from_json(alloc: std.mem.Allocator, json_bytes: []const u8): JwtResult<Header> {
        const val = JsonParser.parse(alloc, json_bytes) catch {
            return JwtResult<Header>.fail(JwtError.from_json("invalid JWT header JSON"));
        };
        if (val.tag != .object) {
            return JwtResult<Header>.fail(JwtError.from_json("JWT header must be a JSON object"));
        }

        let header = Header {
            typ: null,
            alg: Algorithm.HS256,
            cty: null,
            jku: null,
            jwk: null,
            kid: null,
            x5u: null,
            x5c: null,
            x5t: null,
            x5t_s256: null,
            crit: null,
            enc: null,
            zip: null,
            url: null,
            nonce: null,
            extras: Extras.default(),
        };
        let has_alg = false;

        let i: usize = 0;
        while (i < val.object_val.len) {
            const field = val.object_val[i];
            if (strEql(field.key, "typ")) {
                if (field.value.tag == .string) {
                    header.typ = field.value.string_val;
                } else if (field.value.tag != .null) {
                    return JwtResult<Header>.fail(JwtError.from_json("header 'typ' must be string"));
                }
            } else if (strEql(field.key, "alg")) {
                if (field.value.tag != .string) {
                    return JwtResult<Header>.fail(JwtError.from_json("header 'alg' must be string"));
                }
                const alg_res = Algorithm.from_str(field.value.string_val);
                if (alg_res.is_err()) {
                    return JwtResult<Header>.fail(JwtError.from_json("unknown or unsupported 'alg'"));
                }
                header.alg = alg_res.unwrap();
                has_alg = true;
            } else if (strEql(field.key, "cty") && field.value.tag == .string) {
                header.cty = field.value.string_val;
            } else if (strEql(field.key, "jku") && field.value.tag == .string) {
                header.jku = field.value.string_val;
            } else if (strEql(field.key, "jwk") && field.value.tag == .object) {
                const jwk_res = Jwk.from_json_value(alloc, field.value);
                if (jwk_res.is_err()) {
                    return JwtResult<Header>.fail(jwk_res.unwrap_err());
                }
                header.jwk = jwk_res.unwrap();
            } else if (strEql(field.key, "kid") && field.value.tag == .string) {
                header.kid = field.value.string_val;
            } else if (strEql(field.key, "x5u") && field.value.tag == .string) {
                header.x5u = field.value.string_val;
            } else if (strEql(field.key, "x5t") && field.value.tag == .string) {
                header.x5t = field.value.string_val;
            } else if (strEql(field.key, "x5t#S256") && field.value.tag == .string) {
                header.x5t_s256 = field.value.string_val;
            } else if (strEql(field.key, "enc") && field.value.tag == .string) {
                header.enc = Enc.from_str(field.value.string_val);
            } else if (strEql(field.key, "zip") && field.value.tag == .string) {
                header.zip = Zip.from_str(field.value.string_val);
            } else if (strEql(field.key, "url") && field.value.tag == .string) {
                header.url = field.value.string_val;
            } else if (strEql(field.key, "nonce") && field.value.tag == .string) {
                header.nonce = field.value.string_val;
            } else if (strEql(field.key, "x5c") && field.value.tag == .array) {
                const arr = field.value.array_val;
                let certs = unsafe { alloc.alloc(string, arr.len) } catch {
                    return JwtResult<Header>.fail(JwtError.from_json("out of memory parsing x5c"));
                };
                let k: usize = 0;
                while (k < arr.len) {
                    if (arr[k].tag != .string) {
                        return JwtResult<Header>.fail(JwtError.from_json("x5c element must be string"));
                    }
                    certs[k] = arr[k].string_val;
                    k += 1;
                }
                header.x5c = certs;
            } else if (strEql(field.key, "crit") && field.value.tag == .array) {
                const arr = field.value.array_val;
                let crits = unsafe { alloc.alloc(string, arr.len) } catch {
                    return JwtResult<Header>.fail(JwtError.from_json("out of memory parsing crit"));
                };
                let k: usize = 0;
                while (k < arr.len) {
                    if (arr[k].tag != .string) {
                        return JwtResult<Header>.fail(JwtError.from_json("crit element must be string"));
                    }
                    crits[k] = arr[k].string_val;
                    k += 1;
                }
                header.crit = crits;
            } else {
                const extra_val: ExtraValue = match (field.value.tag) {
                    .null => .Null,
                    .bool => .Bool(field.value.bool_val),
                    .int => .Int(field.value.int_val),
                    .float => .Float(field.value.float_val),
                    .string => .Str(field.value.string_val),
                    else => .RawJson(""),
                };
                * = header.extras.insert(alloc, field.key, extra_val);
            }
            i += 1;
        }

        if (!has_alg) {
            return JwtResult<Header>.fail(JwtError.from_json("missing required 'alg' in JWT header"));
        }

        return JwtResult<Header>.ok(header);
    }

    /// Serializes this `Header` into compact UTF-8 JSON bytes.
    pub fn to_json(alloc: std.mem.Allocator): JwtResult<[]u8> {
        let buf: std.ArrayList(u8) = .{};
        if (!appendJsonBytes(&buf, alloc, "{")) {
            return JwtResult<[]u8>.fail(JwtError.from_json("out of memory serializing header"));
        }
        let first = true;
        if (v := _.typ) {
            * = appendJsonFieldStr(&buf, alloc, &first, "typ", v);
        }
        * = appendJsonFieldStr(&buf, alloc, &first, "alg", _.alg.as_str());
        if (v := _.cty) { * = appendJsonFieldStr(&buf, alloc, &first, "cty", v); }
        if (v := _.jku) { * = appendJsonFieldStr(&buf, alloc, &first, "jku", v); }
        if (v := _.kid) { * = appendJsonFieldStr(&buf, alloc, &first, "kid", v); }
        if (v := _.x5u) { * = appendJsonFieldStr(&buf, alloc, &first, "x5u", v); }
        if (v := _.x5c) { * = appendJsonFieldStrList(&buf, alloc, &first, "x5c", v); }
        if (v := _.x5t) { * = appendJsonFieldStr(&buf, alloc, &first, "x5t", v); }
        if (v := _.x5t_s256) { * = appendJsonFieldStr(&buf, alloc, &first, "x5t#S256", v); }
        if (v := _.crit) { * = appendJsonFieldStrList(&buf, alloc, &first, "crit", v); }
        if (v := _.enc) { * = appendJsonFieldStr(&buf, alloc, &first, "enc", v.as_str()); }
        if (v := _.zip) { * = appendJsonFieldStr(&buf, alloc, &first, "zip", v.as_str()); }
        if (v := _.url) { * = appendJsonFieldStr(&buf, alloc, &first, "url", v); }
        if (v := _.nonce) { * = appendJsonFieldStr(&buf, alloc, &first, "nonce", v); }

        let i: usize = 0;
        while (i < _.extras.entries.items.len) {
            const entry = _.extras.entries.items[i];
            if (!first) { * = appendJsonBytes(&buf, alloc, ","); }
            first = false;
            * = appendJsonEscapedString(&buf, alloc, entry.key);
            * = appendJsonBytes(&buf, alloc, ":");
            match (entry.value) {
                .Null => { * = appendJsonBytes(&buf, alloc, "null"); },
                .Bool(b) => { * = appendJsonBytes(&buf, alloc, if (b) { "true" } else { "false" }); },
                .Str(s) => { * = appendJsonEscapedString(&buf, alloc, s); },
                .Int(n) => {
                    const num_s = std.fmt.allocPrint(alloc, "{}", .{n}) catch "";
                    defer if (num_s.len > 0) unsafe { alloc.free(num_s); }
                    * = appendJsonBytes(&buf, alloc, num_s);
                },
                .Float(f) => {
                    const num_s = std.fmt.allocPrint(alloc, "{d}", .{f}) catch "";
                    defer if (num_s.len > 0) unsafe { alloc.free(num_s); }
                    * = appendJsonBytes(&buf, alloc, num_s);
                },
                .RawJson(raw) => { * = appendJsonBytes(&buf, alloc, if (raw.len > 0) { raw } else { "null" }); },
            }
            i += 1;
        }

        if (!appendJsonBytes(&buf, alloc, "}")) {
            buf.deinit(alloc);
            return JwtResult<[]u8>.fail(JwtError.from_json("out of memory serializing header"));
        }
        const slice = buf.toOwnedSlice(alloc) catch {
            buf.deinit(alloc);
            return JwtResult<[]u8>.fail(JwtError.from_json("out of memory finalizing header"));
        };
        return JwtResult<[]u8>.ok(slice);
    }

    /// Serializes this `Header` to JSON and encodes it as Base64URL without padding.
    pub fn to_encoded(alloc: std.mem.Allocator): JwtResult<[]u8> {
        const json_res = _.to_json(alloc);
        if (json_res.is_err()) {
            return json_res;
        }
        const json_bytes = json_res.unwrap();
        defer { unsafe { alloc.free(json_bytes); } }
        return b64_encode(alloc, json_bytes);
    }

    /// Decodes the X.509 certificate chain (`x5c`) into ASN.1 DER byte buffers.
    ///
    /// Mirrors `jsonwebtoken::Header::x5c_der`.
    pub fn x5c_der(alloc: std.mem.Allocator): JwtResult<([][]u8)?> {
        if (certs := _.x5c) {
            let out = unsafe { alloc.alloc([]u8, certs.len) } catch {
                return JwtResult<([][]u8)?>.fail(JwtError.from_base64("out of memory decoding x5c"));
            };
            let i: usize = 0;
            while (i < certs.len) {
                const der_res = b64_standard_decode(alloc, certs[i]);
                if (der_res.is_err()) {
                    let j: usize = 0;
                    while (j < i) {
                        unsafe { alloc.free(out[j]); }
                        j += 1;
                    }
                    unsafe { alloc.free(out); }
                    return JwtResult<([][]u8)?>.fail(der_res.unwrap_err());
                }
                out[i] = der_res.unwrap();
                i += 1;
            }
            return JwtResult<([][]u8)?>.ok(out);
        }
        return JwtResult<([][]u8)?>.ok(null);
    }
}
