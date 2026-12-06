// Type definitions for CP

import { parseMs, MS_SECOND, MS_MINUTE, MS_HOUR, MS_DAY, MS_WEEK, MS_YEAR } from "../../ms/src/index.cp";
export union HumanizeInput {
    number: i64,
    text: &[]u8,
}

export fn ms(t: &[]u8): i64?;
export fn humanizeMs(t: &[]u8): i64?;
export fn msNumber(t: i64): i64;
export fn msValue(t: HumanizeInput): i64?;
