// Type definitions for CP

export fn copy(src: &[]u8, dst: []u8);
export fn zero(dst: []u8);
export fn set(dst: []u8, value: u8);
export fn copyChecked(src: &[]u8, dst: []u8): bool;
