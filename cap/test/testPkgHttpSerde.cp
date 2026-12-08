// cap/test/testPkgHttpSerde.cp — Tests for http-serde package
import {
    HeaderMap,
    HeaderName,
    HeaderValue,
    StatusCode,
    Method,
    Uri,
    Authority,
    Version,
    SerdeErrorKind,
    serializeHeaderMap,
    deserializeHeaderMap,
    serializeStatusCode,
    deserializeStatusCode,
    serializeMethod,
    deserializeMethod,
    serializeUri,
    deserializeUri,
    serializeAuthority,
    deserializeAuthority,
    serializeVersion,
    deserializeVersion,
    serializeOptionStatusCode,
    deserializeOptionStatusCode,
    serializeOptionUri,
    deserializeOptionUri,
    serializeOptionHeaderMap,
    deserializeOptionHeaderMap,
} from "http-serde";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    let out: [2048]u8 = undefined;

    // 1. StatusCode roundtrip + bounds check
    const sc = StatusCode.fromU16(201) ?? @panic("status 201");
    const sc_ser = serializeStatusCode(sc, out[0..]);
    assertTrue(sc_ser.ok);
    assertTrue(std.mem.eql(u8, sc_ser.data, "201"));
    const sc_de = deserializeStatusCode("404");
    assertTrue(sc_de.ok && sc_de.value.asU16() == 404);
    const sc_bad = deserializeStatusCode("99");
    assertTrue(!sc_bad.ok && sc_bad.err == SerdeErrorKind.InvalidStatusCode);

    // 2. Method roundtrip
    const m_de = deserializeMethod("\"PATCH\"");
    assertTrue(m_de.ok && std.mem.eql(u8, m_de.value.asStr(), "PATCH"));
    const m_ser = serializeMethod(m_de.value, out[0..]);
    assertTrue(m_ser.ok && std.mem.eql(u8, m_ser.data, "\"PATCH\""));
    assertTrue(!deserializeMethod("\"\"").ok);

    // 3. Uri & Authority roundtrip
    const u_de = deserializeUri("\"https://example.com:8443/api/v1?x=1\"");
    assertTrue(u_de.ok);
    const u_ser = serializeUri(u_de.value, out[0..]);
    assertTrue(u_ser.ok && std.mem.eql(u8, u_ser.data, "\"https://example.com:8443/api/v1?x=1\""));

    const a_de = deserializeAuthority("\"api.example.org:443\"");
    assertTrue(a_de.ok && std.mem.eql(u8, a_de.value.asStr(), "api.example.org:443"));
    const a_ser = serializeAuthority(a_de.value, out[0..]);
    assertTrue(a_ser.ok && std.mem.eql(u8, a_ser.data, "\"api.example.org:443\""));

    // 4. Version roundtrip
    const v_ser = serializeVersion(Version.HTTP_2, out[0..]);
    assertTrue(v_ser.ok && std.mem.eql(u8, v_ser.data, "\"HTTP/2.0\""));
    const v_de = deserializeVersion("\"HTTP/3.0\"");
    assertTrue(v_de.ok && v_de.value.kind == Version.HTTP_3.kind);
    assertTrue(!deserializeVersion("\"HTTP/9.9\"").ok);

    // 5. HeaderMap human-readable (single string + multi-value array)
    let hm = HeaderMap.new();
    * = hm.insertStr("content-type", "application/json");
    * = hm.appendStr("set-cookie", "a=1");
    * = hm.appendStr("set-cookie", "b=2");
    const hm_ser = serializeHeaderMap(hm, out[0..], true);
    assertTrue(hm_ser.ok);
    assertTrue(std.mem.indexOf(u8, hm_ser.data, "\"content-type\":\"application/json\"") != null);
    assertTrue(std.mem.indexOf(u8, hm_ser.data, "\"set-cookie\":[\"a=1\",\"b=2\"]") != null);

    const hm_de = deserializeHeaderMap(hm_ser.data, true);
    assertTrue(hm_de.ok);
    assertTrue(hm_de.value.keysLen() == 2);
    assertTrue(hm_de.value.len() == 3);

    // 6. HeaderMap non-human-readable (byte arrays)
    let out_bin: [2048]u8 = undefined;
    const hm_bin = serializeHeaderMap(hm, out_bin[0..], false);
    assertTrue(hm_bin.ok);
    const hm_bin_de = deserializeHeaderMap(hm_bin.data, false);
    assertTrue(hm_bin_de.ok && hm_bin_de.value.len() == 3);

    // 7. Option<T> wrappers (null and Some)
    const opt_null = serializeOptionStatusCode(null, out[0..]);
    assertTrue(opt_null.ok && std.mem.eql(u8, opt_null.data, "null"));
    const opt_de_null = deserializeOptionStatusCode("null");
    assertTrue(opt_de_null.ok && opt_de_null.value == null);

    const opt_some = serializeOptionStatusCode(sc, out[0..]);
    assertTrue(opt_some.ok && std.mem.eql(u8, opt_some.data, "201"));
    const opt_de_some = deserializeOptionStatusCode("201");
    assertTrue(opt_de_some.ok && (opt_de_some.value ?? @panic("some")).asU16() == 201);

    const opt_uri_null = deserializeOptionUri(" null ");
    assertTrue(opt_uri_null.ok && opt_uri_null.value == null);
    const opt_hm_null = serializeOptionHeaderMap(null, out[0..], true);
    assertTrue(opt_hm_null.ok && std.mem.eql(u8, opt_hm_null.data, "null"));
    const opt_hm_de = deserializeOptionHeaderMap("null", true);
    assertTrue(opt_hm_de.ok && opt_hm_de.value == null);
}
