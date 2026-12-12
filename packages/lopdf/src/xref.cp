// PDF Cross-Reference Table (`Xref`, `XrefEntry`, `XrefType`)
// Ported from crates.io/lopdf@0.48.0 src/xref.rs
const std = @import("std");
import { PdfErr, ObjectId } from "./object.cp";

pub enum XrefEntryKind {
    Free,
    Normal,
    Compressed,
}

pub struct XrefEntry {
    pub kind: XrefEntryKind = .Free;
    pub offset: u32 = 0;       // Byte offset for Normal
    pub generation: u16 = 0;   // Generation number for Normal/Free
    pub container: u32 = 0;    // Object stream number for Compressed
    pub index: u16 = 0;        // Index within object stream for Compressed

    pub static fn free(): XrefEntry {
        return XrefEntry{ kind: .Free, generation: 65535 };
    }

    pub static fn normal(offset: u32, generation: u16): XrefEntry {
        return XrefEntry{ kind: .Normal, offset: offset, generation: generation };
    }

    pub static fn compressed(container: u32, index: u16): XrefEntry {
        return XrefEntry{ kind: .Compressed, container: container, index: index };
    }

    pub fn isNormal(): bool { return _.kind == .Normal; }
    pub fn isCompressed(): bool { return _.kind == .Compressed; }
    pub fn isFree(): bool { return _.kind == .Free; }
}

pub enum XrefType {
    CrossReferenceStream,
    CrossReferenceTable,
}

pub struct Xref {
    pub alloc: std.mem.Allocator;
    pub entries: std.AutoHashMapUnmanaged(u32, XrefEntry);
    pub size: u32 = 0;
    pub cross_reference_type: XrefType = .CrossReferenceTable;

    pub static fn init(alloc: std.mem.Allocator, size: u32, xref_type: XrefType): Xref {
        return Xref{
            alloc: alloc,
            entries: std.AutoHashMapUnmanaged(u32, XrefEntry).empty,
            size: size,
            cross_reference_type: xref_type,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.alloc);
    }

    pub fn insert(*_, id: u32, entry: XrefEntry): !void {
        _.entries.put(_.alloc, id, entry)?;
        if (id >= _.size) {
            _.size = id + 1;
        }
    }

    pub fn get(id: u32): XrefEntry? {
        return _.entries.get(id);
    }

    pub fn len(): usize {
        return _.entries.count();
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    pub fn maxId(): u32 {
        let m: u32 = 0;
        let it = _.entries.keyIterator();
        while (k := it.next()) {
            if (k.* > m) { m = k.*; }
        }
        return m;
    }

    pub fn merge(*_, other: *const Xref): !void {
        let it = other.entries.iterator();
        while (e := it.next()) {
            if (!_.entries.contains(e.key_ptr.*)) {
                _.insert(e.key_ptr.*, e.value_ptr.*)?;
            }
        }
    }
}
