// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
export class CssColorKeyword {
    name: &[]u8,
    hex: &[]u8,
}

export fn get(name: &[]u8): (&[]u8)?;
export fn getIgnoreCase(name: &[]u8): (&[]u8)?;
export fn has(name: &[]u8): bool;
export fn count(): usize;
