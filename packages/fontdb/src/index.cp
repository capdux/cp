// Source: crates.io/fontdb@0.24.0 (https://github.com/RazrFalcon/fontdb, MIT) | Upstream LOC: 2857 -> CP LOC: 2334 (81.7%)
//
// `fontdb` is a simple, in-memory font database with CSS-like queries and an
// embedded zero-dependency OpenType / TrueType / TTC metadata parser.
//
// Ported 1:1 from `crates.io/fontdb` v0.24.0 (`src/lib.rs`, `src/ttf_parser/*`).

const std = @import("std");
import { ManagedVec } from "cap:col";

import { readFile } from "cap:sys";
import { Language } from "./language.cp";
import {
    NAME_ID_FAMILY,
    NAME_ID_POST_SCRIPT_NAME,
    NAME_ID_SUBFAMILY,
    NAME_ID_TYPOGRAPHIC_FAMILY,
    NAME_ID_WWS_FAMILY,
    NameRecord,
    NameTable,
    PlatformId,
    decodeMacRoman,
    decodeUtf16Be,
} from "./name.cp";
import {
    HeadTable,
    Os2Style,
    Os2Table,
    Os2Weight,
    Os2Width,
    PostTable,
} from "./os2.cp";
import {
    FaceParsingError,
    MAGIC_APPLE_TRUE,
    MAGIC_OPEN_TYPE,
    MAGIC_TRUE_TYPE,
    MAGIC_TTC,
    RawFace,
    Stream,
    TAG_HEAD,
    TAG_NAME,
    TAG_OS2,
    TAG_POST,
    TableRecord,
    Tag,
    fontsInCollection,
} from "./parser.cp";
import {
    FaceInfo,
    Family,
    FamilyEntry,
    ID,
    LoadError,
    Query,
    SharedFileSource,
    Source,
    Stretch,
    Style,
    Weight,
    findBestMatch,
} from "./query.cp";

pub {
    FaceInfo,
    FaceParsingError,
    Family,
    FamilyEntry,
    HeadTable,
    ID,
    Language,
    LoadError,
    MAGIC_APPLE_TRUE,
    MAGIC_OPEN_TYPE,
    MAGIC_TRUE_TYPE,
    MAGIC_TTC,
    NAME_ID_FAMILY,
    NAME_ID_POST_SCRIPT_NAME,
    NAME_ID_SUBFAMILY,
    NAME_ID_TYPOGRAPHIC_FAMILY,
    NAME_ID_WWS_FAMILY,
    NameRecord,
    NameTable,
    Os2Style,
    Os2Table,
    Os2Weight,
    Os2Width,
    PlatformId,
    PostTable,
    Query,
    RawFace,
    SharedFileSource,
    Source,
    Stream,
    Stretch,
    Style,
    TAG_HEAD,
    TAG_NAME,
    TAG_OS2,
    TAG_POST,
    TableRecord,
    Tag,
    Weight,
    decodeMacRoman,
    decodeUtf16Be,
    findBestMatch,
    fontsInCollection,
};

// ============================================================================
// Face Metadata Extraction (mirrors `parse_face_info` & `collect_families`)
// ============================================================================

/// Extract all localized family names from a `NameTable` using OpenType priority:
/// Typographic Family (16) -> Family (1) -> WWS Family (21).
pub fn collectFamilies(
    alloc: std.mem.Allocator,
    name_table: NameTable,
): std.ArrayList(FamilyEntry) ! LoadError {
    let families: std.ArrayList(FamilyEntry) = .empty;
    errdefer {
        for (i of 0..families.items.len) {
            unsafe { alloc.free(families.items[i].name); }
        }
        families.deinit(alloc);
    }

    const preferred_ids: [3]u16 = [
        NAME_ID_TYPOGRAPHIC_FAMILY,
        NAME_ID_FAMILY,
        NAME_ID_WWS_FAMILY,
    ];

    for (p_idx of 0..3) {
        const target_id = preferred_ids[p_idx];
        for (i of 0..name_table.len()) {
            const rec = name_table.get(i) orelse continue;
            if (rec.name_id != target_id) {
                continue;
            }
            if (decoded := rec.toUtf8(alloc)) {
                if (decoded.len == 0) {
                    unsafe { alloc.free(decoded); }
                    continue;
                }
                const lang = rec.language();
                // Avoid duplicate (name, language) pairs
                let dup_found = false;
                for (k of 0..families.items.len) {
                    if (families.items[k].language == lang &&
                        std.mem.eql(u8, families.items[k].name, decoded))
                    {
                        dup_found = true;
                        break;
                    }
                }
                if (dup_found) {
                    unsafe { alloc.free(decoded); }
                    continue;
                }
                families.append(alloc, FamilyEntry {
                    name: decoded,
                    language: lang,
                }) catch {
                    unsafe { alloc.free(decoded); }
                    return LoadError.OutOfMemory;
                };
            }
        }
        if (families.items.len > 0) {
            break;
        }
    }

    return families;
}

/// Parse a single font face at `index` from raw TTF/OTF/TTC bytes into a `FaceInfo`.
pub fn parseFaceInfo(
    alloc: std.mem.Allocator,
    source: Source,
    data: []const u8,
    index: u32,
): FaceInfo ! LoadError {
    const raw_face = RawFace.parse(data, index) catch return LoadError.InvalidFontData;

    const name_bytes = raw_face.table(TAG_NAME) orelse return LoadError.InvalidFontData;
    const name_table = NameTable.parse(name_bytes) orelse return LoadError.InvalidFontData;

    let families = try collectFamilies(alloc, name_table);
    errdefer {
        for (i of 0..families.items.len) {
            unsafe { alloc.free(families.items[i].name); }
        }
        families.deinit(alloc);
    }

    if (families.items.len == 0) {
        return LoadError.UnnamedFont;
    }

    const ps_name = name_table.findFirstUtf8(alloc, NAME_ID_POST_SCRIPT_NAME) orelse
        (unsafe { alloc.dupe(u8, "") } catch return LoadError.OutOfMemory);
    errdefer { unsafe { alloc.free(ps_name); } }

    // Extract weight, stretch, and style from OS/2 (with head table fallback)
    let weight = Weight.NORMAL;
    let stretch = Stretch.Normal;
    let style = Style.Normal;

    if (os2_bytes := raw_face.table(TAG_OS2)) {
        if (os2 := Os2Table.parse(os2_bytes)) {
            weight = Weight.init(os2.weightNumber());
            stretch = Stretch.fromOs2Width(os2.width());
            style = switch (os2.style()) {
                .Normal => .Normal,
                .Italic => .Italic,
                .Oblique => .Oblique,
            };
        }
    } else if (head_bytes := raw_face.table(TAG_HEAD)) {
        if (head := HeadTable.parse(head_bytes)) {
            if (head.isBold()) {
                weight = Weight.BOLD;
            }
            if (head.isItalic()) {
                style = .Italic;
            }
        }
    }

    // Extract monospace flag from `post` table
    let monospaced = false;
    if (post_bytes := raw_face.table(TAG_POST)) {
        if (post := PostTable.parse(post_bytes)) {
            monospaced = post.isMonospaced();
        }
    }

    return FaceInfo {
        id: ID.dummy(),
        source: source,
        index: index,
        families: families,
        post_script_name: ps_name,
        style: style,
        weight: weight,
        stretch: stretch,
        monospaced: monospaced,
    };
}

/// Check if a filename has a recognized TrueType/OpenType extension (`.ttf`, `.otf`, `.ttc`, `.otc`).
pub fn isFontFileName(name: []const u8): bool {
    if (name.len < 4) {
        return false;
    }
    const ext = name[name.len - 4 ..];
    return std.ascii.eqlIgnoreCase(ext, ".ttf") ||
        std.ascii.eqlIgnoreCase(ext, ".otf") ||
        std.ascii.eqlIgnoreCase(ext, ".ttc") ||
        std.ascii.eqlIgnoreCase(ext, ".otc");
}

// ============================================================================
// Database (mirrors `fontdb::Database`)
// ============================================================================

/// An in-memory font database supporting loading from memory, files, directories,
/// and system font paths, plus CSS Fonts Module Level 4 querying.
pub struct Database {
    alloc: std.mem.Allocator,
    faces_list: std.ArrayList(FaceInfo),
    next_id: u64,
    family_serif: []u8,
    family_sans_serif: []u8,
    family_cursive: []u8,
    family_fantasy: []u8,
    family_monospace: []u8,

    /// Create a new, empty font `Database` with default generic family mappings.
    pub static fn init(alloc: std.mem.Allocator): Database ! LoadError {
        const s_serif = unsafe { alloc.dupe(u8, "Times New Roman") } catch return LoadError.OutOfMemory;
        errdefer { unsafe { alloc.free(s_serif); } }
        const s_sans = unsafe { alloc.dupe(u8, "Arial") } catch return LoadError.OutOfMemory;
        errdefer { unsafe { alloc.free(s_sans); } }
        const s_cursive = unsafe { alloc.dupe(u8, "Comic Sans MS") } catch return LoadError.OutOfMemory;
        errdefer { unsafe { alloc.free(s_cursive); } }
        const s_fantasy = unsafe { alloc.dupe(u8, "Impact") } catch return LoadError.OutOfMemory;
        errdefer { unsafe { alloc.free(s_fantasy); } }
        const s_mono = unsafe { alloc.dupe(u8, "Courier New") } catch return LoadError.OutOfMemory;
        errdefer { unsafe { alloc.free(s_mono); } }

        return Database {
            alloc: alloc,
            faces_list: .empty,
            next_id: 1,
            family_serif: s_serif,
            family_sans_serif: s_sans,
            family_cursive: s_cursive,
            family_fantasy: s_fantasy,
            family_monospace: s_mono,
        };
    }

    /// Release all memory owned by the database and its loaded faces.
    pub fn deinit(*_) {
        for (i of 0.._.faces_list.items.len) {
            _.faces_list.items[i].deinit(_.alloc);
        }
        _.faces_list.deinit(_.alloc);
        unsafe { _.alloc.free(_.family_serif); }
        unsafe { _.alloc.free(_.family_sans_serif); }
        unsafe { _.alloc.free(_.family_cursive); }
        unsafe { _.alloc.free(_.family_fantasy); }
        unsafe { _.alloc.free(_.family_monospace); }
    }

    /// Returns true if no font faces are currently loaded.
    pub fn isEmpty(): bool {
        return _.faces_list.items.len == 0;
    }

    /// Returns the number of loaded font faces.
    pub fn len(): usize {
        return _.faces_list.items.len;
    }

    /// Returns a read-only slice of all loaded `FaceInfo` records.
    pub fn faces(): []const FaceInfo {
        return _.faces_list.items;
    }

    /// Look up a `FaceInfo` by its `ID`.
    pub fn face(*_, id: ID): (*const FaceInfo)? {
        for (i of 0.._.faces_list.items.len) {
            if (_.faces_list.items[i].id.eql(id)) {
                return &_.faces_list.items[i];
            }
        }
        return null;
    }

    /// Return the `Source` of a loaded face by its `ID`.
    pub fn faceSource(*_, id: ID): Source? {
        const f = _.face(id) orelse return null;
        return f.source;
    }

    /// Remove all loaded font faces from the database while preserving generic family mappings.
    pub fn clear(*_) {
        for (i of 0.._.faces_list.items.len) {
            _.faces_list.items[i].deinit(_.alloc);
        }
        _.faces_list.clearRetainingCapacity();
    }

    /// Resolve a `Family` enum to its concrete family name string.
    pub fn familyName(family: Family): []const u8 {
        return switch (family) {
            .name => |n| n,
            .serif => _.family_serif,
            .sans_serif => _.family_sans_serif,
            .cursive => _.family_cursive,
            .fantasy => _.family_fantasy,
            .monospace => _.family_monospace,
        };
    }

    /// Set the concrete family name used for `Family.serif`.
    pub fn setSerifFamily(*_, name: []const u8): void ! LoadError {
        const dup = unsafe { _.alloc.dupe(u8, name) } catch return LoadError.OutOfMemory;
        unsafe { _.alloc.free(_.family_serif); }
        _.family_serif = dup;
    }

    /// Set the concrete family name used for `Family.sans_serif`.
    pub fn setSansSerifFamily(*_, name: []const u8): void ! LoadError {
        const dup = unsafe { _.alloc.dupe(u8, name) } catch return LoadError.OutOfMemory;
        unsafe { _.alloc.free(_.family_sans_serif); }
        _.family_sans_serif = dup;
    }

    /// Set the concrete family name used for `Family.cursive`.
    pub fn setCursiveFamily(*_, name: []const u8): void ! LoadError {
        const dup = unsafe { _.alloc.dupe(u8, name) } catch return LoadError.OutOfMemory;
        unsafe { _.alloc.free(_.family_cursive); }
        _.family_cursive = dup;
    }

    /// Set the concrete family name used for `Family.fantasy`.
    pub fn setFantasyFamily(*_, name: []const u8): void ! LoadError {
        const dup = unsafe { _.alloc.dupe(u8, name) } catch return LoadError.OutOfMemory;
        unsafe { _.alloc.free(_.family_fantasy); }
        _.family_fantasy = dup;
    }

    /// Set the concrete family name used for `Family.monospace`.
    pub fn setMonospaceFamily(*_, name: []const u8): void ! LoadError {
        const dup = unsafe { _.alloc.dupe(u8, name) } catch return LoadError.OutOfMemory;
        unsafe { _.alloc.free(_.family_monospace); }
        _.family_monospace = dup;
    }

    /// Insert a pre-constructed `FaceInfo`, assigning it a fresh unique `ID`.
    /// Takes ownership of `info`.
    pub fn pushFaceInfo(*_, info: FaceInfo): ID ! LoadError {
        const id = ID.init(_.next_id);
        _.next_id += 1;
        let owned = FaceInfo {
            id: id,
            source: info.source,
            index: info.index,
            families: info.families,
            post_script_name: info.post_script_name,
            style: info.style,
            weight: info.weight,
            stretch: info.stretch,
            monospaced: info.monospaced,
        };
        _.faces_list.append(_.alloc, owned) catch {
            owned.deinit(_.alloc);
            return LoadError.OutOfMemory;
        };
        return id;
    }

    /// Remove a face by `ID`. Returns true if the face existed and was removed.
    pub fn removeFace(*_, id: ID): bool {
        for (i of 0.._.faces_list.items.len) {
            if (_.faces_list.items[i].id.eql(id)) {
                let removed = _.faces_list.orderedRemove(i);
                removed.deinit(_.alloc);
                return true;
            }
        }
        return false;
    }

    /// Load all font faces from raw TTF/OTF/TTC bytes into the database.
    /// Returns the number of faces successfully loaded.
    pub fn loadFontData(*_, data: []const u8): usize ! LoadError {
        const num_faces = fontsInCollection(data) orelse 1;
        let loaded: usize = 0;

        for (face_idx of 0..num_faces) {
            const copy = unsafe { _.alloc.dupe(u8, data) } catch return LoadError.OutOfMemory;
            const src = Source { .binary = copy };
            const info = parseFaceInfo(_.alloc, src, copy, @intCast(face_idx)) catch {
                unsafe { _.alloc.free(copy); }
                continue;
            };
            * = try _.pushFaceInfo(info);
            loaded += 1;
        }
        return loaded;
    }

    /// Load all font faces from a font file path on disk.
    /// Returns the number of faces successfully loaded.
    pub fn loadFontFile(*_, path: []const u8): usize ! LoadError {
        const bytes = readFile(_.alloc, path) catch return LoadError.IoError;
        defer { unsafe { _.alloc.free(bytes); } }

        const num_faces = fontsInCollection(bytes) orelse 1;
        let loaded: usize = 0;

        for (face_idx of 0..num_faces) {
            const path_dup = unsafe { _.alloc.dupe(u8, path) } catch return LoadError.OutOfMemory;
            const src = Source { .file = path_dup };
            const info = parseFaceInfo(_.alloc, src, bytes, @intCast(face_idx)) catch {
                unsafe { _.alloc.free(path_dup); }
                continue;
            };
            * = try _.pushFaceInfo(info);
            loaded += 1;
        }
        return loaded;
    }

    /// Recursively scan a directory for `.ttf`/`.otf`/`.ttc`/`.otc` files and load them.
    /// Returns the total number of faces loaded.
    pub fn loadFontsDir(*_, dir_path: []const u8): usize {
        const io = std.Io.Threaded.global_single_threaded.io();
        let dir = std.Io.Dir.openDir(.cwd(), io, dir_path, .{ .iterate = true }) catch return 0;
        defer dir.close(io);

        let total: usize = 0;
        let it = dir.iterate();
        while (entry := it.next(io) catch null) {
            if (entry.name.len == 0 || entry.name[0] == '.') {
                continue;
            }
            const child_path = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ dir_path, entry.name }) catch continue;
            defer { unsafe { _.alloc.free(child_path); } }

            if (entry.kind == .directory) {
                total += _.loadFontsDir(child_path);
            } else if (entry.kind == .file && isFontFileName(entry.name)) {
                total += _.loadFontFile(child_path) catch 0;
            }
        }
        return total;
    }

    /// Scan standard OS system font directories (Linux/Unix/macOS) and load all discovered fonts.
    /// Returns the total number of faces loaded.
    pub fn loadSystemFonts(*_): usize {
        const dirs: [5][]const u8 = [
            "/usr/share/fonts",
            "/usr/local/share/fonts",
            "/Library/Fonts",
            "/System/Library/Fonts",
            "/run/current-system/sw/share/X11/fonts",
        ];
        let total: usize = 0;
        for (i of 0..dirs.len) {
            total += _.loadFontsDir(dirs[i]);
        }
        return total;
    }

    /// Query the database for the single best-matching font face `ID` according to
    /// CSS Fonts Module Level 4 matching rules (mirrors `Database::query`).
    pub fn query(q: Query): ID? {
        for (f_idx of 0..q.families.len) {
            const target_name = _.familyName(q.families[f_idx]);
            let candidates = ManagedVec<*const FaceInfo>.init(_.alloc);

            for (i of 0.._.faces_list.items.len) {
                const face_ptr: *const FaceInfo = &_.faces_list.items[i];
                if (face_ptr.matchesFamilyName(target_name)) {
                    candidates.push(face_ptr) catch break;
                }
            }

            if (candidates.items.len > 0) {
                if (best_idx := findBestMatch(_.alloc, candidates.items, q)) {
                    return candidates.items[best_idx].id;
                }
            }
        }
        return null;
    }

    /// Return all face IDs matching any family in `q.families` (in family priority order).
    pub fn queryAll(alloc: std.mem.Allocator, q: Query): std.ArrayList(ID) ! LoadError {
        let result: std.ArrayList(ID) = .empty;
        errdefer result.deinit(alloc);

        for (f_idx of 0..q.families.len) {
            const target_name = _.familyName(q.families[f_idx]);
            for (i of 0.._.faces_list.items.len) {
                const face_ptr: *const FaceInfo = &_.faces_list.items[i];
                if (face_ptr.matchesFamilyName(target_name)) {
                    let exists = false;
                    for (k of 0..result.items.len) {
                        if (result.items[k].eql(face_ptr.id)) {
                            exists = true;
                            break;
                        }
                    }
                    if (!exists) {
                        result.append(alloc, face_ptr.id) catch return LoadError.OutOfMemory;
                    }
                }
            }
        }
        return result;
    }

    /// Return the raw binary font bytes for a face if stored in memory (`binary` or `shared_file`).
    pub fn faceData(*_, id: ID): ([]const u8)? {
        const f = _.face(id) orelse return null;
        return switch (f.source) {
            .binary => |b| b,
            .shared_file => |sf| sf.data,
            .file => null,
        };
    }

    /// Load and return owned font bytes for any face (from memory or by reading its file path).
    pub fn copyFaceData(*_, alloc: std.mem.Allocator, id: ID): ([]u8) ! LoadError {
        const f = _.face(id) orelse return LoadError.InvalidFontData;
        return switch (f.source) {
            .binary => |b| unsafe { alloc.dupe(u8, b) } catch LoadError.OutOfMemory,
            .shared_file => |sf| unsafe { alloc.dupe(u8, sf.data) } catch LoadError.OutOfMemory,
            .file => |p| readFile(alloc, p) catch LoadError.IoError,
        };
    }

    /// Upgrade a `Source.file` face into `Source.shared_file` by caching its bytes in memory.
    pub fn makeSharedFaceData(*_, id: ID): void ! LoadError {
        let found = false;
        for (i of 0.._.faces_list.items.len) {
            if (_.faces_list.items[i].id.eql(id)) {
                found = true;
                switch (_.faces_list.items[i].source) {
                    .file => |path| {
                        const data = readFile(_.alloc, path) catch return LoadError.IoError;
                        _.faces_list.items[i].source = Source {
                            .shared_file = SharedFileSource {
                                path: path,
                                data: data,
                            },
                        };
                    },
                    else => {},
                }
                break;
            }
        }
        if (!found) {
            return LoadError.InvalidFontData;
        }
    }
}
