// packages/epaint/src/text/face_store.cp — FontFaceKey and FaceStore (epaint::text::face_store)
const std = @import("std");
import { TextOptions } from "../image.cp";
import { FontData } from "./font_data.cp";
import { FontFace } from "./font_face.cp";
import { OwnedList } from "../util.cp";

/// Unique key identifying a single installed `FontFace` in `FaceStore`.
pub struct FontFaceKey {
    value: u64 = 0,

    pub const INVALID: FontFaceKey = FontFaceKey{ value: 0 };

    pub static fn new(id: u64): FontFaceKey {
        return FontFaceKey{ value: id *% 0x9E3779B97F4A7C15 };
    }

    pub fn isValid(): bool {
        return _.value != 0;
    }

    pub fn eq(other: FontFaceKey): bool {
        return _.value == other.value;
    }
}

struct FaceEntry {
    key: FontFaceKey,
    name: []const u8,
    face: FontFace,
}

/// Stores all parsed `FontFace` instances, indexed by `FontFaceKey` and by name.
pub struct FaceStore {
    options: TextOptions = TextOptions.default(),
    next_id: u64 = 1,
    entries: OwnedList<FaceEntry> = OwnedList<FaceEntry>.init(),

    pub static fn new(opts: TextOptions): FaceStore {
        return FaceStore{
            options: opts,
            next_id: 1,
            entries: OwnedList<FaceEntry>.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    /// Apply updated `TextOptions` to all installed faces and future faces.
    pub fn setOptions(*_, opts: TextOptions) {
        _.options = opts;
        for (*entry of _.entries.items) {
            entry.face.setOptions(opts);
        }
    }

    /// Install a `FontFace` by name unless already installed; returns its `FontFaceKey`.
    pub fn install(*_, alloc: std.mem.Allocator, face_name: []const u8, font_data: FontData): FontFaceKey! {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.name, face_name)) {
                return entry.key;
            }
        }
        const key = FontFaceKey.new(_.next_id);
        _.next_id += 1;
        const face = FontFace.new(_.options, face_name, font_data.bytes(), font_data.index, font_data.tweak);
        _.entries.append(alloc, FaceEntry{
            key: key,
            name: face_name,
            face: face,
        })?;
        return key;
    }

    /// Look up a `FontFace` by key (read-only copy).
    pub fn get(key: FontFaceKey): FontFace? {
        for (entry of _.entries.items) {
            if (entry.key.eq(key)) return entry.face;
        }
        return null;
    }

    /// Look up a mutable pointer to a `FontFace` by key.
    pub fn getMut(*_, key: FontFaceKey): (*FontFace)? {
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].key.eq(key)) {
                return &_.entries.items[i].face;
            }
        }
        return null;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}
