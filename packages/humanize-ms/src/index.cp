// Source: npm/humanize-ms@2.0.0 (https://github.com/node-modules/humanize-ms, MIT) | Upstream LOC: 16 -> CP LOC: 16 (100.0%)
import { parseMs } from "../../ms/src/index.cp";

pub union(enum) HumanizeInput {
    number: i64,
    text: []const u8,
}

pub fn ms(t: []const u8) -> i64? {
    const parsed = parseMs(t);
    return if (parsed.ok) parsed.ms else null;
}

pub fn msValue(t: HumanizeInput) -> i64? {
    return switch (t) { .number => |n| n, .text => |s| ms(s) };
}
