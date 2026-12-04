// Type definitions for CP

import { Method, MethodInner, MethodResult } from "./method.cp";
import { Version, HttpVersionKind } from "./version.cp";
import { HeaderName, HeaderNameResult } from "./header_name.cp";
import { eqAscii } from "../../unicase/src/index.cp";
export fn parseMethod(s: string): u8;
export fn methodAsStr(m: u8): string;
export fn isSafeMethod(m: u8): bool;
export fn isIdempotentMethod(m: u8): bool;
export fn parseHttpVersion(s: string): u8;
export fn httpVersionAsStr(v: u8): string;
export fn isValidHeaderName(name: string): bool;
export fn headerNameEq(a: string, b: string): bool;
