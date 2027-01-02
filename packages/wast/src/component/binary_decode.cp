// Component Model binary section decoder built on `cap:leb128` for round-trip verification.
// Decodes Component Model binary section counts, embedded core modules, and export/import names.

import { decodeU64 } from "cap:leb128";
import {
    COMP_SEC_CUSTOM,
    COMP_SEC_CORE_MODULE,
    COMP_SEC_CORE_INSTANCE,
    COMP_SEC_CORE_TYPE,
    COMP_SEC_COMPONENT,
    COMP_SEC_INSTANCE,
    COMP_SEC_ALIAS,
    COMP_SEC_TYPE,
    COMP_SEC_CANON,
    COMP_SEC_START,
    COMP_SEC_IMPORT,
    COMP_SEC_EXPORT,
} from "../encode.cp";
import { inspectWasmBinary, BinaryKind } from "../wasm_inspect.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Decoded overview of a Component Model `.wasm` binary.
pub struct DecodedComponentSummary {
    pub core_module_sections: usize,
    pub core_instance_sections: usize,
    pub core_type_sections: usize,
    pub component_sections: usize,
    pub instance_sections: usize,
    pub alias_sections: usize,
    pub type_sections: usize,
    pub canon_sections: usize,
    pub start_sections: usize,
    pub import_sections: usize,
    pub export_sections: usize,
    pub custom_sections: usize,
    pub export_names: ManagedVec<[]const u8>,
    pub import_names: ManagedVec<[]const u8>,

    pub static fn init(): DecodedComponentSummary {
        return DecodedComponentSummary {
            core_module_sections: 0,
            core_instance_sections: 0,
            core_type_sections: 0,
            component_sections: 0,
            instance_sections: 0,
            alias_sections: 0,
            type_sections: 0,
            canon_sections: 0,
            start_sections: 0,
            import_sections: 0,
            export_sections: 0,
            custom_sections: 0,
            export_names: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            import_names: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.export_names.deinit();
        _.import_names.deinit();
    }

    pub fn hasExport(name: []const u8): bool {
        for (n of _.export_names.items) {
            if (std.mem.eql(u8, n, name)) return true;
        }
        return false;
    }

    pub fn hasImport(name: []const u8): bool {
        for (n of _.import_names.items) {
            if (std.mem.eql(u8, n, name)) return true;
        }
        return false;
    }
}

/// Decodes a Component Model `.wasm` binary into a `DecodedComponentSummary` using `cap:leb128`.
pub fn decodeComponentBinarySummary(alloc: std.mem.Allocator, wasm: []const u8): DecodedComponentSummary! {
    let insp = try inspectWasmBinary(alloc, wasm);
    defer insp.deinit(alloc);
    if (insp.kind != BinaryKind.Component) return error.EncodeError;

    let out = DecodedComponentSummary.init();
    errdefer out.deinit(alloc);

    for (sec of insp.sections.items) {
        const payload = wasm[sec.payload_offset .. sec.payload_offset + sec.payload_len];
        switch (sec.id) {
            COMP_SEC_CORE_MODULE => out.core_module_sections += 1,
            COMP_SEC_CORE_INSTANCE => out.core_instance_sections += 1,
            COMP_SEC_CORE_TYPE => out.core_type_sections += 1,
            COMP_SEC_COMPONENT => out.component_sections += 1,
            COMP_SEC_INSTANCE => out.instance_sections += 1,
            COMP_SEC_ALIAS => out.alias_sections += 1,
            COMP_SEC_TYPE => out.type_sections += 1,
            COMP_SEC_CANON => out.canon_sections += 1,
            COMP_SEC_START => out.start_sections += 1,
            COMP_SEC_CUSTOM => out.custom_sections += 1,
            COMP_SEC_IMPORT => {
                out.import_sections += 1;
                try extractFirstComponentName(alloc, payload, &out.import_names);
            },
            COMP_SEC_EXPORT => {
                out.export_sections += 1;
                try extractFirstComponentName(alloc, payload, &out.export_names);
            },
            else => {},
        }
    }

    return out;
}

fn extractFirstComponentName(
    alloc: std.mem.Allocator,
    payload: []const u8,
    out: *ManagedVec<[]const u8>,
): void! {
    if (payload.len < 3) return;
    let pos: usize = 0;
    const cnt = try decodeU64(payload[pos..]);
    pos += cnt.bytes_read;
    if (cnt.value == 0 || pos >= payload.len) return;
    // Component extern name starts with discriminant byte 0x00 or 0x01 followed by length-prefixed UTF-8
    pos += 1;
    if (pos >= payload.len) return;
    const nlen = try decodeU64(payload[pos..]);
    pos += nlen.bytes_read;
    const n: usize = @as(usize, @intCast(nlen.value));
    if (pos + n <= payload.len) {
        if (out.buf.len == 0) out.alloc = alloc;
        try out.push(payload[pos .. pos + n]);
    }
}

/// Returns the human-readable name for a Component Model section ID.
pub fn componentSectionIdName(id: u8): []const u8 {
    return switch (id) {
        COMP_SEC_CUSTOM => "custom",
        COMP_SEC_CORE_MODULE => "core:module",
        COMP_SEC_CORE_INSTANCE => "core:instance",
        COMP_SEC_CORE_TYPE => "core:type",
        COMP_SEC_COMPONENT => "component",
        COMP_SEC_INSTANCE => "instance",
        COMP_SEC_ALIAS => "alias",
        COMP_SEC_TYPE => "type",
        COMP_SEC_CANON => "canon",
        COMP_SEC_START => "start",
        COMP_SEC_IMPORT => "import",
        COMP_SEC_EXPORT => "export",
        else => "unknown",
    };
}
