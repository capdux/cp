// Type definitions for CP

import { runErrorSelfTests } from "./error.cp";
import { Uuid, Variant, runUuidCoreSelfTests } from "./uuid.cp";
import { parseStr, runParserSelfTests } from "./parser.cp";
import { Hyphenated, runFmtSelfTests } from "./fmt.cp";
import { decodeUnixTimestampMillis, runTimestampSelfTests } from "./timestamp.cp";
import { Builder, runBuilderSelfTests } from "./builder.cp";
import { runV1V6SelfTests } from "./v1_v6.cp";
import { runV3V5SelfTests } from "./v3_v5.cp";
import { runV4V7V8SelfTests } from "./v4_v7_v8.cp";
import { runExternalSelfTests } from "./external.cp";
import { runMacrosSelfTests } from "./macros.cp";
export fn fromParts(timestamp_ms: u64, rand_bytes: [10]u8): UuidV7;
export fn timestampMs(u: UuidV7): u64;
export fn version(u: UuidV7): u8;
export fn isRfcVariant(u: UuidV7): bool;
export fn formatHyphenated(u: UuidV7, out: []u8): usize;
export fn parse(s: string, out: &mut UuidV7): bool;
export fn isValidUuidV7(s: string): bool;
export fn compare(a: UuidV7, b: UuidV7): i32;
export fn runLegacyCompatSelfTests(): bool;
export fn runAllUuidSelfTests(): bool;
