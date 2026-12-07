// Type definitions for CP

import { EMOJIS_A } from "./data_a.cp";
import { EMOJIS_B } from "./data_b.cp";
export fn len(): usize;
export fn get(index: usize): string?;
export fn indexOf(emoji: string): usize?;
export fn isEmoji(s: string): bool;
export fn countMatchingPrefix(prefix: string): usize;
