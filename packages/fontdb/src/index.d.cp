// Type definitions for CP

import { readFile } from "cap:sys";
import { Language } from "./language.cp";
import { NAME_ID_FAMILY, NAME_ID_POST_SCRIPT_NAME, NAME_ID_SUBFAMILY, NAME_ID_TYPOGRAPHIC_FAMILY, NAME_ID_WWS_FAMILY, NameRecord, NameTable, PlatformId, decodeMacRoman, decodeUtf16Be } from "./name.cp";
import { HeadTable, Os2Style, Os2Table, Os2Weight, Os2Width, PostTable } from "./os2.cp";
import { FaceParsingError, MAGIC_APPLE_TRUE, MAGIC_OPEN_TYPE, MAGIC_TRUE_TYPE, MAGIC_TTC, RawFace, Stream, TAG_HEAD, TAG_NAME, TAG_OS2, TAG_POST, TableRecord, Tag, fontsInCollection } from "./parser.cp";
import { FaceInfo, Family, FamilyEntry, ID, LoadError, Query, SharedFileSource, Source, Stretch, Style, Weight, findBestMatch } from "./query.cp";
export fn collectFamilies(alloc: std.mem.Allocator, name_table: NameTable): std.ArrayList(FamilyEntry) ! LoadError;
export fn parseFaceInfo(alloc: std.mem.Allocator, source: Source, data: &[]u8, index: u32): FaceInfo ! LoadError;
export fn isFontFileName(name: &[]u8): bool;
export class Database {
    alloc: std.mem.Allocator,
    faces_list: std.ArrayList(FaceInfo),
    next_id: u64,
    family_serif: []u8,
    family_sans_serif: []u8,
    family_cursive: []u8,
    family_fantasy: []u8,
    family_monospace: []u8,
    fn init(alloc: std.mem.Allocator): Database ! LoadError;
    fn deinit(_: auto);
    fn isEmpty(): bool;
    fn len(): usize;
    fn faces(): &[]FaceInfo;
    fn face(_: auto, id: ID): (&FaceInfo)?;
    fn faceSource(_: auto, id: ID): Source?;
    fn clear(_: auto);
    fn familyName(family: Family): &[]u8;
    fn setSerifFamily(_: auto, name: &[]u8): void ! LoadError;
    fn setSansSerifFamily(_: auto, name: &[]u8): void ! LoadError;
    fn setCursiveFamily(_: auto, name: &[]u8): void ! LoadError;
    fn setFantasyFamily(_: auto, name: &[]u8): void ! LoadError;
    fn setMonospaceFamily(_: auto, name: &[]u8): void ! LoadError;
    fn pushFaceInfo(_: auto, info: FaceInfo): ID ! LoadError;
    fn removeFace(_: auto, id: ID): bool;
    fn loadFontData(_: auto, data: &[]u8): usize ! LoadError;
    fn loadFontFile(_: auto, path: &[]u8): usize ! LoadError;
    fn loadFontsDir(_: auto, dir_path: &[]u8): usize;
    fn loadSystemFonts(_: auto): usize;
    fn query(q: Query): ID?;
    fn queryAll(alloc: std.mem.Allocator, q: Query): std.ArrayList(ID) ! LoadError;
    fn faceData(_: auto, id: ID): (&[]u8)?;
    fn copyFaceData(_: auto, alloc: std.mem.Allocator, id: ID): []u8 ! LoadError;
    fn makeSharedFaceData(_: auto, id: ID): void ! LoadError;
}

