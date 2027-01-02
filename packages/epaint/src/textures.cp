// packages/epaint/src/textures.cp — TextureManager, TextureMeta, TexturesDelta (epaint::textures)
const std = @import("std");
import { TextureId } from "./mesh.cp";
import { ImageData, ImageDelta, TextureOptions, TextureFilter, TextureWrapMode } from "./image.cp";
import { OwnedList } from "./util.cp";

export { TextureOptions, TextureFilter, TextureWrapMode };

/// Meta-data about an allocated texture.
pub struct TextureMeta {
    /// Human-readable name useful for debugging (owned slice).
    name: []u8,
    /// `[width, height]` in texels.
    resolution: [2]usize = [0, 0],
    /// Bytes per pixel (4 for RGBA).
    bytes_per_pixel: usize = 4,
    /// Reference count; freed when reaching zero.
    retain_count: usize = 1,
    /// Filtering/wrapping options.
    options: TextureOptions = TextureOptions.LINEAR,

    /// Free owned name memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
    }

    /// Size in bytes: `width * height * bytes_per_pixel`.
    pub fn bytesUsed(): usize {
        return _.resolution[0] * _.resolution[1] * _.bytes_per_pixel;
    }
}

/// Entry mapping a `TextureId` to a list of pending `ImageDelta` updates.
pub struct TextureDeltaEntry {
    id: TextureId,
    deltas: OwnedList<ImageDelta> = OwnedList<ImageDelta>.init(),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*d of _.deltas.items) {
            d.deinit(alloc);
        }
        _.deltas.deinit(alloc);
    }
}

/// What textures have been allocated, updated, or freed during the last period.
pub struct TexturesDelta {
    /// New or changed textures (apply before painting).
    set: OwnedList<TextureDeltaEntry> = OwnedList<TextureDeltaEntry>.init(),
    /// Textures to free after painting.
    free_ids: OwnedList<TextureId> = OwnedList<TextureId>.init(),

    pub static fn default(): TexturesDelta {
        return TexturesDelta{
            set: OwnedList<TextureDeltaEntry>.init(),
            free_ids: OwnedList<TextureId>.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*entry of _.set.items) {
            entry.deinit(alloc);
        }
        _.set.deinit(alloc);
        _.free_ids.deinit(alloc);
    }

    pub fn isEmpty(): bool {
        return _.set.items.len == 0 && _.free_ids.items.len == 0;
    }

    /// Clear all pending set and free entries.
    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (*entry of _.set.items) {
            entry.deinit(alloc);
        }
        _.set.clearRetainingCapacity();
        _.free_ids.clearRetainingCapacity();
    }

    /// Insert an `ImageDelta` for `id`. If `delta.isWhole()`, previous deltas for `id` are discarded.
    pub fn push(*_, alloc: std.mem.Allocator, id: TextureId, delta: ImageDelta): ! {
        for (*entry of _.set.items) {
            if (entry.id.eq(id)) {
                if (delta.isWhole()) {
                    for (*old of entry.deltas.items) {
                        old.deinit(alloc);
                    }
                    entry.deltas.clearRetainingCapacity();
                }
                entry.deltas.append(alloc, delta)?;
                return;
            }
        }
        let entry = TextureDeltaEntry{ id: id, deltas: OwnedList<ImageDelta>.init() };
        errdefer entry.deinit(alloc);
        entry.deltas.append(alloc, delta)?;
        _.set.append(alloc, entry)?;
    }

    /// Record a `TextureId` to be freed.
    pub fn free(*_, alloc: std.mem.Allocator, id: TextureId): ! {
        for (existing of _.free_ids.items) {
            if (existing.eq(id)) return;
        }
        _.free_ids.append(alloc, id)?;
    }

    /// Remove any pending `set` entry for `id`.
    pub fn removeSet(*_, alloc: std.mem.Allocator, id: TextureId) {
        let i: usize = 0;
        while (i < _.set.items.len) {
            if (_.set.items[i].id.eq(id)) {
                _.set.items[i].deinit(alloc);
                * = _.set.swapRemove(i);
                return;
            }
            i += 1;
        }
    }

    /// Append a newer `TexturesDelta` into this one (consuming `newer`).
    pub fn append(*_, alloc: std.mem.Allocator, newer: *TexturesDelta): ! {
        for (id of newer.free_ids.items) {
            _.removeSet(alloc, id);
        }
        for (*entry of newer.set.items) {
            for (d of entry.deltas.items) {
                _.push(alloc, entry.id, d)?;
            }
            entry.deltas.deinit(alloc);
        }
        newer.set.clearRetainingCapacity();
        for (id of newer.free_ids.items) {
            _.free(alloc, id)?;
        }
        newer.free_ids.clearRetainingCapacity();
    }
}

/// Internal record associating a `TextureId` with its `TextureMeta`.
pub struct TextureRecord {
    id: TextureId,
    meta: TextureMeta,
}

/// Low-level manager for allocating, retaining, updating, and freeing textures.
///
/// Communicates with the painting backend using `takeDelta()`.
pub struct TextureManager {
    next_id: u64 = 0,
    records: OwnedList<TextureRecord> = OwnedList<TextureRecord>.init(),
    delta: TexturesDelta = TexturesDelta.default(),

    pub static fn default(): TextureManager {
        return TextureManager{
            next_id: 0,
            records: OwnedList<TextureRecord>.init(),
            delta: TexturesDelta.default(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*rec of _.records.items) {
            rec.meta.deinit(alloc);
        }
        _.records.deinit(alloc);
        _.delta.deinit(alloc);
    }

    /// Allocate a new managed texture with retain-count 1.
    /// The first allocated texture is `TextureId.Managed(0) == TextureId.default()`.
    pub fn allocTexture(*_, alloc: std.mem.Allocator, name: []const u8, image: ImageData, options: TextureOptions): TextureId! {
        const id = TextureId.managed(_.next_id);
        _.next_id += 1;

        const name_copy = unsafe { alloc.dupe(u8, name) }?;
        errdefer { unsafe { alloc.free(name_copy); } }

        const rec = TextureRecord{
            id: id,
            meta: TextureMeta{
                name: name_copy,
                resolution: image.resolution(),
                bytes_per_pixel: image.bytesPerPixel(),
                retain_count: 1,
                options: options,
            },
        };
        _.records.append(alloc, rec)?;
        _.delta.push(alloc, id, ImageDelta.full(image, options))?;
        return id;
    }

    /// Assign a new image or partial region update to an existing texture.
    pub fn set(*_, alloc: std.mem.Allocator, id: TextureId, delta_in: ImageDelta): ! {
        for (*rec of _.records.items) {
            if (rec.id.eq(id)) {
                if (delta_in.pos == null) {
                    rec.meta.resolution = delta_in.image.resolution();
                    rec.meta.bytes_per_pixel = delta_in.image.bytesPerPixel();
                }
                _.delta.push(alloc, id, delta_in)?;
                return;
            }
        }
        return err.TextureNotFound;
    }

    /// Decrement retain-count of a texture; free it when retain-count reaches 0.
    pub fn free(*_, alloc: std.mem.Allocator, id: TextureId): ! {
        let i: usize = 0;
        while (i < _.records.items.len) : (i += 1) {
            if (_.records.items[i].id.eq(id)) {
                if (_.records.items[i].meta.retain_count > 1) {
                    _.records.items[i].meta.retain_count -= 1;
                } else {
                    _.records.items[i].meta.deinit(alloc);
                    * = _.records.swapRemove(i);
                    _.delta.free(alloc, id)?;
                }
                return;
            }
        }
        return err.TextureNotFound;
    }

    /// Increase retain-count of an existing texture.
    pub fn retain(*_, id: TextureId): ! {
        for (*rec of _.records.items) {
            if (rec.id.eq(id)) {
                rec.meta.retain_count += 1;
                return;
            }
        }
        return err.TextureNotFound;
    }

    /// Take and reset pending `TexturesDelta` since the last call.
    pub fn takeDelta(*_): TexturesDelta {
        const out = _.delta;
        _.delta = TexturesDelta.default();
        return out;
    }

    /// Get metadata about a specific allocated texture.
    pub fn meta(id: TextureId): TextureMeta? {
        for (i of 0.._.records.items.len) {
            if (_.records.items[i].id.eq(id)) {
                return _.records.items[i].meta;
            }
        }
        return null;
    }

    /// Total number of currently allocated textures.
    pub fn numAllocated(): usize {
        return _.records.items.len;
    }

    /// Slice of all currently allocated texture records.
    pub fn allocated(): []const TextureRecord {
        return _.records.items;
    }
}
