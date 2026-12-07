// Type definitions for CP

import { startsWith, strEq } from "cap:ascii";
export enum EntryType {
    file,
    directory
}

export class FindUpOptions {
    cwd: (&[]u8)?,
    entry_type: EntryType,
    stop_at: (&[]u8)?,
}

export fn toPath(url_or_path: &[]u8): &[]u8;
export fn pathRoot(directory: &[]u8): &[]u8;
export fn matchesEntry(file_path: &[]u8, entry_type: EntryType): bool;
export fn findUpSync(alloc: std.mem.Allocator, name: &[]u8, opts: FindUpOptions): !([]u8)?;
export fn findUp(alloc: std.mem.Allocator, name: &[]u8, opts: FindUpOptions): !([]u8)?;
