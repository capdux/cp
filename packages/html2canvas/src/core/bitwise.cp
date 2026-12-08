// Bitwise flag helpers (port of core/bitwise.ts)

pub fn contains(bit: u32, value: u32): bool {
    return (bit & value) != 0;
}

pub fn hasFlag(flags: u32, flag: u32): bool {
    return (flags & flag) == flag;
}

pub fn setFlag(flags: u32, flag: u32): u32 {
    return flags | flag;
}

pub fn clearFlag(flags: u32, flag: u32): u32 {
    return flags & (~flag);
}
