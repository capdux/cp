// Built-in WebAssembly binary verifier and section inspector built on `cap:leb128`.
// Used for verifying encoded Core Module and Component Model `.wasm` binaries.

import { decodeU64 } from "cap:leb128";
import { ManagedVec } from "cap:col";
import {
    CORE_WASM_HEADER,
    COMPONENT_WASM_HEADER,
    SEC_CUSTOM,
    SEC_TYPE,
    SEC_IMPORT,
    SEC_FUNCTION,
    SEC_TABLE,
    SEC_MEMORY,
    SEC_GLOBAL,
    SEC_EXPORT,
    SEC_START,
    SEC_ELEMENT,
    SEC_CODE,
    SEC_DATA,
    SEC_DATA_COUNT,
    SEC_TAG,
} from "./encode.cp";

const std = @import("std");

/// Detected binary format kind from the 8-byte WebAssembly header.
pub enum BinaryKind {
    CoreModule,
    Component,
}

/// Metadata for a single parsed section inside a `.wasm` binary.
pub struct WasmSectionInfo {
    pub id: u8,
    pub offset: usize,
    pub payload_offset: usize,
    pub payload_len: usize,
    pub custom_name: ([]const u8)?,
    pub item_count: u32?,
}

/// Summary report produced by inspecting a `.wasm` binary.
pub struct BinaryInspection {
    pub kind: BinaryKind,
    pub total_bytes: usize,
    pub sections: ManagedVec<WasmSectionInfo>,

    pub static fn init(kind: BinaryKind, total_bytes: usize): BinaryInspection {
        return BinaryInspection {
            kind: kind,
            total_bytes: total_bytes,
            sections: ManagedVec<WasmSectionInfo>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.sections.deinit();
    }

    pub fn sectionCount(): usize {
        return _.sections.items.len;
    }

    /// Returns the first section matching `id`, or `null`.
    pub fn findSection(id: u8): WasmSectionInfo? {
        for (s of _.sections.items) {
            if (s.id == id) return s;
        }
        return null;
    }

    /// Returns true if a custom section with `name` exists in this binary.
    pub fn hasCustomSection(name: []const u8): bool {
        for (s of _.sections.items) {
            if (s.id == SEC_CUSTOM) {
                if (cn := s.custom_name) {
                    if (std.mem.eql(u8, cn, name)) return true;
                }
            }
        }
        return false;
    }

    /// Counts how many sections have the given `id`.
    pub fn countSection(id: u8): usize {
        let cnt: usize = 0;
        for (s of _.sections.items) {
            if (s.id == id) cnt += 1;
        }
        return cnt;
    }
}

/// Parses and structurally verifies a Core or Component `.wasm` binary using `cap:leb128`.
pub fn inspectWasmBinary(alloc: std.mem.Allocator, bytes: []const u8): BinaryInspection! {
    if (bytes.len < 8) return error.UnexpectedEof;

    let kind = BinaryKind.CoreModule;
    if (std.mem.eql(u8, bytes[0..8], CORE_WASM_HEADER[0..])) {
        kind = BinaryKind.CoreModule;
    } else if (std.mem.eql(u8, bytes[0..8], COMPONENT_WASM_HEADER[0..])) {
        kind = BinaryKind.Component;
    } else {
        return error.EncodeError;
    }

    let report = BinaryInspection.init(kind, bytes.len);
    errdefer report.deinit(alloc);

    let pos: usize = 8;
    while (pos < bytes.len) {
        const sec_offset = pos;
        const sec_id = bytes[pos];
        pos += 1;

        const len_res = try decodeU64(bytes[pos..]);
        pos += len_res.bytes_read;
        const payload_len: usize = @as(usize, @intCast(len_res.value));
        if (pos + payload_len > bytes.len) {
            return error.UnexpectedEof;
        }
        const payload_offset = pos;
        const payload = bytes[payload_offset .. payload_offset + payload_len];
        pos += payload_len;

        let custom_name: ([]const u8)? = null;
        let item_count: u32? = null;

        if (sec_id == SEC_CUSTOM) {
            if (payload.len > 0) {
                const nlen = try decodeU64(payload);
                const nlen_usize: usize = @as(usize, @intCast(nlen.value));
                if (nlen.bytes_read + nlen_usize <= payload.len) {
                    custom_name = payload[nlen.bytes_read .. nlen.bytes_read + nlen_usize];
                }
            }
        } else if (kind == BinaryKind.CoreModule) {
            if (sec_id != SEC_START && sec_id != SEC_DATA_COUNT && payload.len > 0) {
                const cnt = decodeU64(payload) catch null;
                if (c := cnt) {
                    if (c.value <= 0xFFFF_FFFF) {
                        item_count = @as(u32, @intCast(c.value));
                    }
                }
            }
        }

        if (report.sections.buf.len == 0) report.sections.alloc = alloc;
        try report.sections.push(WasmSectionInfo {
            id: sec_id,
            offset: sec_offset,
            payload_offset: payload_offset,
            payload_len: payload_len,
            custom_name: custom_name,
            item_count: item_count,
        });
    }

    return report;
}

/// Returns the human-readable name for a Core WebAssembly section ID.
pub fn coreSectionIdName(id: u8): []const u8 {
    return switch (id) {
        SEC_CUSTOM => "custom",
        SEC_TYPE => "type",
        SEC_IMPORT => "import",
        SEC_FUNCTION => "function",
        SEC_TABLE => "table",
        SEC_MEMORY => "memory",
        SEC_GLOBAL => "global",
        SEC_EXPORT => "export",
        SEC_START => "start",
        SEC_ELEMENT => "element",
        SEC_CODE => "code",
        SEC_DATA => "data",
        SEC_DATA_COUNT => "data_count",
        SEC_TAG => "tag",
        else => "unknown",
    };
}
