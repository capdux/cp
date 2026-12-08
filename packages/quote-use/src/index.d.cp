// Type definitions for CP

export enum PreludeMode {
    StdAndCore,
    CoreOnly,
    None
}

export class UseImport {
    local_name: &[]u8,
    full_path: &[]u8,
    fn init(local_name: &[]u8, full_path: &[]u8): UseImport;
}

export fn parseUseDirective(line: &[]u8): UseImport?;
export fn expandQuoteUse(allocator: std.mem.Allocator, input: &[]u8, initial_prelude: PreludeMode): ![]u8;
export fn qualifyIdentifiers(allocator: std.mem.Allocator, body: &[]u8, user_imports: &[]UseImport, prelude: PreludeMode): ![]u8;
export fn lookupImport(ident: &[]u8, user_imports: &[]UseImport, prelude: PreludeMode): (&[]u8)?;
export fn trailingSegment(p: &[]u8): &[]u8;
export fn isIdentStart(ch: u8): bool;
export fn isIdentCont(ch: u8): bool;
