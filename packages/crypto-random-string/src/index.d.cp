// Type definitions for CP

import { fillRandom } from "cap:crypto";
import { Base64, Hex } from "cap:encoding";
import { utf8SeqLen } from "cap:utf8";
export enum RandomStringType {
    hex,
    base64,
    url_safe,
    numeric,
    distinguishable,
    ascii_printable,
    alphanumeric
}

export class Options {
    length: usize,
    type_kind: RandomStringType?,
    type_name: (&[]u8)?,
    characters: (&[]u8)?,
}

export fn fillWithRandomBytes(buf: []u8);
export fn parseTypeName(name: &[]u8): RandomStringType?;
export fn generateForCustomCharacters(alloc: std.mem.Allocator, length: usize, raw_chars: &[]u8): ![]u8;
export fn cryptoRandomString(alloc: std.mem.Allocator, opts: Options): ![]u8;
