// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
import { indexOfBytes } from "cap:bin";
import { JwtParts, b64_decode_into } from "./serialization.cp";
export fn splitToken(token: string): JwtParts;
export fn decodeBase64Url(input: string, out: []u8): i64;
export fn decodeHeader(token: string, out: []u8): i64;
export fn decodePayload(token: string, out: []u8): i64;
export fn isExpired(exp_unix: i64, now_unix: i64, leeway_secs: i64): bool;
export fn isNotYetValid(nbf_unix: i64, now_unix: i64, leeway_secs: i64): bool;
export fn isAlgNone(header_json: string): bool;
