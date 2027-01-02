// Core WebAssembly binary section decoder built on `cap:leb128` for round-trip verification.
// Decodes exported names, imported items, function signatures, and custom name sections.

import { decodeU64, decodeI64 } from "cap:leb128";
import {
    SEC_TYPE,
    SEC_IMPORT,
    SEC_FUNCTION,
    SEC_EXPORT,
    SEC_MEMORY,
    SEC_GLOBAL,
    SEC_CODE,
    SEC_DATA,
    SEC_CUSTOM,
} from "../encode.cp";
import { inspectWasmBinary, BinaryKind } from "../wasm_inspect.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Decoded export entry from a Core WebAssembly binary's Export Section.
pub struct DecodedExport {
    pub name: []const u8,
    pub kind: u8,
    pub index: u32,
}

/// Decoded import entry from a Core WebAssembly binary's Import Section.
pub struct DecodedImport {
    pub module: []const u8,
    pub field: []const u8,
    pub kind: u8,
}

/// Decoded function signature arity from a Core WebAssembly binary's Type Section.
pub struct DecodedFuncSig {
    pub param_count: u32,
    pub result_count: u32,
}

/// Decoded Core WebAssembly binary overview for verifying `watToWasm` output.
pub struct DecodedCoreSummary {
    pub types: ManagedVec<DecodedFuncSig>,
    pub imports: ManagedVec<DecodedImport>,
    pub exports: ManagedVec<DecodedExport>,
    pub defined_funcs: u32,
    pub code_bodies: u32,
    pub memories: u32,
    pub globals: u32,
    pub data_segments: u32,
    pub custom_section_count: u32,

    pub static fn init(): DecodedCoreSummary {
        return DecodedCoreSummary {
            types: ManagedVec<DecodedFuncSig>.init(std.heap.page_allocator),
            imports: ManagedVec<DecodedImport>.init(std.heap.page_allocator),
            exports: ManagedVec<DecodedExport>.init(std.heap.page_allocator),
            defined_funcs: 0,
            code_bodies: 0,
            memories: 0,
            globals: 0,
            data_segments: 0,
            custom_section_count: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.types.deinit();
        _.imports.deinit();
        _.exports.deinit();
    }

    pub fn findExport(name: []const u8): DecodedExport? {
        for (e of _.exports.items) {
            if (std.mem.eql(u8, e.name, name)) return e;
        }
        return null;
    }

    pub fn findImport(module: []const u8, field: []const u8): DecodedImport? {
        for (imp of _.imports.items) {
            if (std.mem.eql(u8, imp.module, module) && std.mem.eql(u8, imp.field, field)) {
                return imp;
            }
        }
        return null;
    }
}

/// Decodes a Core WebAssembly binary into a `DecodedCoreSummary` using `cap:leb128`.
pub fn decodeCoreBinarySummary(alloc: std.mem.Allocator, wasm: []const u8): DecodedCoreSummary! {
    let insp = try inspectWasmBinary(alloc, wasm);
    defer insp.deinit(alloc);
    if (insp.kind != BinaryKind.CoreModule) return error.EncodeError;

    let out = DecodedCoreSummary.init();
    errdefer out.deinit(alloc);

    for (sec of insp.sections.items) {
        const payload = wasm[sec.payload_offset .. sec.payload_offset + sec.payload_len];
        switch (sec.id) {
            SEC_TYPE => try decodeTypeSectionPayload(alloc, payload, &out.types),
            SEC_IMPORT => try decodeImportSectionPayload(alloc, payload, &out.imports),
            SEC_FUNCTION => {
                if (cnt := sec.item_count) out.defined_funcs = cnt;
            },
            SEC_MEMORY => {
                if (cnt := sec.item_count) out.memories = cnt;
            },
            SEC_GLOBAL => {
                if (cnt := sec.item_count) out.globals = cnt;
            },
            SEC_EXPORT => try decodeExportSectionPayload(alloc, payload, &out.exports),
            SEC_CODE => {
                if (cnt := sec.item_count) out.code_bodies = cnt;
            },
            SEC_DATA => {
                if (cnt := sec.item_count) out.data_segments = cnt;
            },
            SEC_CUSTOM => out.custom_section_count += 1,
            else => {},
        }
    }

    return out;
}

fn readU32At(data: []const u8, pos: *usize): u32! {
    const res = try decodeU64(data[pos.*..]);
    pos.* += res.bytes_read;
    if (res.value > 0xFFFF_FFFF) return error.Overflow;
    return @as(u32, @intCast(res.value));
}

fn readNameAt(data: []const u8, pos: *usize): []const u8! {
    const n = @as(usize, try readU32At(data, pos));
    if (pos.* + n > data.len) return error.UnexpectedEof;
    const s = data[pos.* .. pos.* + n];
    pos.* += n;
    return s;
}

fn skipValTypeAt(data: []const u8, pos: *usize): void! {
    if (pos.* >= data.len) return error.UnexpectedEof;
    const tag = data[pos.*];
    pos.* += 1;
    if (tag == 0x63 || tag == 0x64) {
        const ht = try decodeI64(data[pos.*..]);
        pos.* += ht.bytes_read;
    }
}

fn decodeTypeSectionPayload(
    alloc: std.mem.Allocator,
    payload: []const u8,
    out: *ManagedVec<DecodedFuncSig>,
): void! {
    if (out.buf.len == 0) out.alloc = alloc;
    let pos: usize = 0;
    const count = try readU32At(payload, &pos);
    let i: u32 = 0;
    while (i < count) {
        if (pos >= payload.len) return error.UnexpectedEof;
        const form = payload[pos];
        pos += 1;
        if (form == 0x60) {
            const pcnt = try readU32At(payload, &pos);
            let pi: u32 = 0;
            while (pi < pcnt) {
                try skipValTypeAt(payload, &pos);
                pi += 1;
            }
            const rcnt = try readU32At(payload, &pos);
            let ri: u32 = 0;
            while (ri < rcnt) {
                try skipValTypeAt(payload, &pos);
                ri += 1;
            }
            try out.push(DecodedFuncSig { param_count: pcnt, result_count: rcnt });
        } else {
            // Non-func GC/rec type: stop linear func sig scan gracefully
            break;
        }
        i += 1;
    }
}

fn decodeExportSectionPayload(
    alloc: std.mem.Allocator,
    payload: []const u8,
    out: *ManagedVec<DecodedExport>,
): void! {
    if (out.buf.len == 0) out.alloc = alloc;
    let pos: usize = 0;
    const count = try readU32At(payload, &pos);
    let i: u32 = 0;
    while (i < count) {
        const name = try readNameAt(payload, &pos);
        if (pos >= payload.len) return error.UnexpectedEof;
        const kind = payload[pos];
        pos += 1;
        const idx = try readU32At(payload, &pos);
        try out.push(DecodedExport { name: name, kind: kind, index: idx });
        i += 1;
    }
}

fn decodeImportSectionPayload(
    alloc: std.mem.Allocator,
    payload: []const u8,
    out: *ManagedVec<DecodedImport>,
): void! {
    if (out.buf.len == 0) out.alloc = alloc;
    let pos: usize = 0;
    const count = try readU32At(payload, &pos);
    let i: u32 = 0;
    while (i < count) {
        const mod_name = try readNameAt(payload, &pos);
        const field_name = try readNameAt(payload, &pos);
        if (pos >= payload.len) return error.UnexpectedEof;
        const kind = payload[pos];
        pos += 1;
        try out.push(DecodedImport { module: mod_name, field: field_name, kind: kind });

        // Skip import descriptor
        switch (kind) {
            0x00 => { * = try readU32At(payload, &pos); },
            0x01 => {
                try skipValTypeAt(payload, &pos);
                try skipLimitsAt(payload, &pos);
            },
            0x02 => try skipLimitsAt(payload, &pos),
            0x03 => {
                try skipValTypeAt(payload, &pos);
                if (pos >= payload.len) return error.UnexpectedEof;
                pos += 1;
            },
            0x04 => {
                if (pos >= payload.len) return error.UnexpectedEof;
                pos += 1;
                * = try readU32At(payload, &pos);
            },
            else => return error.EncodeError,
        }
        i += 1;
    }
}

fn skipLimitsAt(data: []const u8, pos: *usize): void! {
    if (pos.* >= data.len) return error.UnexpectedEof;
    const flags = data[pos.*];
    pos.* += 1;
    const min_res = try decodeU64(data[pos.*..]);
    pos.* += min_res.bytes_read;
    if ((flags & 0x01) != 0) {
        const max_res = try decodeU64(data[pos.*..]);
        pos.* += max_res.bytes_read;
    }
    if ((flags & 0x08) != 0) {
        const ps_res = try decodeU64(data[pos.*..]);
        pos.* += ps_res.bytes_read;
    }
}
