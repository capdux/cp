// Type definitions for CP

import { CivilDate, DateError, ZonedDateTime, parseRfc2822Relaxed, parseSignedI64, strptimeRelaxed } from "./civil.cp";
import { DEFAULT, GITOXIDE, ISO8601, ISO8601_STRICT, Time } from "./time.cp";
import { ParseTimeResult, parseRaw } from "./parse_raw.cp";
import { normalizeNamedTimezone, parseGitDateFormat } from "./parse_git.cp";
import { parseRelative } from "./parse_relative.cp";
export fn parse(allocator: std.mem.Allocator, input: &[]u8, now: ZonedDateTime?): ParseTimeResult;
