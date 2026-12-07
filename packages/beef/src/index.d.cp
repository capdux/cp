// Type definitions for CP

import { Wide } from "./wide.cp";
import { Lean } from "./lean.cp";
import { GenericCow } from "./generic.cp";
export fn Cow(comptime T: type): type;
export fn LeanCow(comptime T: type): type;
export fn wideCowSize(): usize;
export fn leanCowSize(): usize;
export fn supportsLean(): bool;
