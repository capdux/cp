// Type definitions for CP

export class VoidElements {
    area: bool,
    base: bool,
    br: bool,
    col: bool,
    embed: bool,
    hr: bool,
    img: bool,
    input: bool,
    link: bool,
    meta: bool,
    param: bool,
    source: bool,
    track: bool,
    wbr: bool,
    fn init(): VoidElements;
    fn has(tag: &[]u8): bool;
    fn count(): u64;
}

export fn isVoidElement(tag: &[]u8): bool;
export fn isVoidElementIgnoreCase(tag: &[]u8): bool;
export fn allVoidElements(): &[]&[]u8;
export fn lookup(tag: &[]u8): bool?;
