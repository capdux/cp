// High-level WebAssembly binary summary, section statistics, file loader (`printFile`),
// and callback sink (`PrintSink`, matching `wasmprinter::PrintIoWrite` / `PrintFmtWrite`).

import { BinaryReader, WasmBinaryKind } from "./reader.cp";
import { PrintBuffer } from "./print.cp";
import {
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
    ModuleNames,
} from "./types.cp";
import { Config, CoreModulePrinter } from "./module_printer.cp";
import { ComponentPrinter } from "./component.cp";

const std = @import("std");
const c = std.c;

/// Human-readable name for a Core WebAssembly section ID.
pub fn coreSectionName(id: u8): []const u8 {
    switch (id) {
        SEC_CUSTOM => return "custom",
        SEC_TYPE => return "type",
        SEC_IMPORT => return "import",
        SEC_FUNCTION => return "function",
        SEC_TABLE => return "table",
        SEC_MEMORY => return "memory",
        SEC_GLOBAL => return "global",
        SEC_EXPORT => return "export",
        SEC_START => return "start",
        SEC_ELEMENT => return "element",
        SEC_CODE => return "code",
        SEC_DATA => return "data",
        SEC_DATA_COUNT => return "data_count",
        SEC_TAG => return "tag",
        else => return "unknown",
    }
}

/// Summary of a single section inside a WebAssembly binary.
pub struct SectionSummary {
    pub id: u8,
    pub offset: usize,
    pub size: usize,
    pub custom_name: ([]const u8)?,
}

/// High-level structural summary of a WebAssembly Core Module or Component binary.
pub struct WasmSummary {
    pub allocator: std.mem.Allocator,
    pub kind: WasmBinaryKind,
    pub version: u16,
    pub layer: u16,
    pub total_bytes: usize,
    pub sections: std.ArrayListUnmanaged(SectionSummary),
    pub type_count: u32,
    pub import_count: u32,
    pub function_count: u32,
    pub table_count: u32,
    pub memory_count: u32,
    pub global_count: u32,
    pub export_count: u32,
    pub data_count: u32,
    pub custom_section_count: u32,
    pub has_start: bool,
    pub has_name_section: bool,

    pub static fn init(allocator: std.mem.Allocator, kind: WasmBinaryKind, version: u16, layer: u16, total_bytes: usize): WasmSummary {
        return WasmSummary {
            allocator: allocator,
            kind: kind,
            version: version,
            layer: layer,
            total_bytes: total_bytes,
            sections: std.ArrayListUnmanaged(SectionSummary).empty,
            type_count: 0,
            import_count: 0,
            function_count: 0,
            table_count: 0,
            memory_count: 0,
            global_count: 0,
            export_count: 0,
            data_count: 0,
            custom_section_count: 0,
            has_start: false,
            has_name_section: false,
        };
    }

    pub fn deinit(*_) {
        _.sections.deinit(_.allocator);
    }

    pub fn sectionCount(): usize {
        return _.sections.items.len;
    }
}

/// Scan a WebAssembly binary and return a structured `WasmSummary` of its sections and counts.
pub fn summarizeWasm(allocator: std.mem.Allocator, wasm: []const u8): !WasmSummary {
    let r = BinaryReader.init(wasm);
    const hdr = try r.readHeader();
    let summary = WasmSummary.init(allocator, hdr.kind, hdr.version, hdr.layer, wasm.len);
    errdefer summary.deinit();

    while (!r.eof()) {
        const sec = try r.readSection();
        let cname: ([]const u8)? = null;
        if (sec.id == SEC_CUSTOM) {
            summary.custom_section_count += 1;
            let cr = BinaryReader.init(sec.payload);
            const nm = cr.readString() catch null;
            cname = nm;
            if (nm != null and std.mem.eql(u8, nm.?, "name")) {
                summary.has_name_section = true;
            }
        } else if (hdr.kind == WasmBinaryKind.CoreModule) {
            let sr = BinaryReader.init(sec.payload);
            if (sec.id == SEC_TYPE) {
                summary.type_count = sr.readVarU32() catch 0;
            } else if (sec.id == SEC_IMPORT) {
                summary.import_count = sr.readVarU32() catch 0;
            } else if (sec.id == SEC_FUNCTION) {
                summary.function_count = sr.readVarU32() catch 0;
            } else if (sec.id == SEC_TABLE) {
                summary.table_count = sr.readVarU32() catch 0;
            } else if (sec.id == SEC_MEMORY) {
                summary.memory_count = sr.readVarU32() catch 0;
            } else if (sec.id == SEC_GLOBAL) {
                summary.global_count = sr.readVarU32() catch 0;
            } else if (sec.id == SEC_EXPORT) {
                summary.export_count = sr.readVarU32() catch 0;
            } else if (sec.id == SEC_START) {
                summary.has_start = true;
            } else if (sec.id == SEC_DATA) {
                summary.data_count = sr.readVarU32() catch 0;
            }
        }
        try summary.sections.append(allocator, SectionSummary {
            id: sec.id,
            offset: sec.offset,
            size: sec.payload.len,
            custom_name: cname,
        });
    }
    return summary;
}

/// Callback sink type matching `wasmprinter::PrintIoWrite` / `PrintFmtWrite`.
pub type WriteChunkFn = fn (ctx: *anyopaque, chunk: []const u8): !void;

/// Streaming output adapter that prints WAT directly into a user callback sink.
pub struct PrintSink {
    pub ctx: *anyopaque,
    pub write_fn: WriteChunkFn,

    pub static fn init(ctx: *anyopaque, write_fn: WriteChunkFn): PrintSink {
        return PrintSink { ctx: ctx, write_fn: write_fn };
    }

    pub fn printWasm(allocator: std.mem.Allocator, wasm: []const u8, config: Config): !void {
        let r = BinaryReader.init(wasm);
        const hdr = try r.readHeader();
        let p = PrintBuffer.init(allocator);
        defer p.deinit();
        p.style = config.style;
        p.indent_text = config.indent_text;
        p.print_offsets = config.print_offsets;

        switch (hdr.kind) {
            WasmBinaryKind.CoreModule => {
                let mp = CoreModulePrinter.init(allocator, config);
                defer mp.deinit();
                try mp.printModule(wasm, &p);
            },
            WasmBinaryKind.Component => {
                let cp = ComponentPrinter.init(allocator, config);
                try cp.printComponent(wasm, &p);
            },
        }
        try _.write_fn(_.ctx, p.asSlice());
    }
}

/// Read a `.wasm` file from disk and disassemble it into a WAT UTF-8 string (`wasmprinter::print_file`).
pub fn printFile(allocator: std.mem.Allocator, path: []const u8, config: Config): ![]u8 {
    let zpath = try allocator.allocSentinel(u8, path.len, 0);
    defer allocator.free(zpath);
    std.mem.copyForwards(u8, zpath[0..path.len], path);

    const fd = unsafe { c.open(zpath.ptr, @bitCast(@as(c_int, 0)), @as(c_uint, 0)) };
    if (fd < 0) return error.FileOpenFailed;
    defer * = unsafe { c.close(fd) };

    let data = std.ArrayListUnmanaged(u8).empty;
    defer data.deinit(allocator);
    let chunk: [4096]u8 = undefined;
    while (true) {
        const n = unsafe { c.read(fd, chunk[0..].ptr, chunk.len) };
        if (n < 0) return error.FileReadFailed;
        if (n == 0) break;
        try data.appendSlice(allocator, chunk[0..@intCast(n)]);
    }

    let r = BinaryReader.init(data.items);
    const hdr = try r.readHeader();
    let p = PrintBuffer.init(allocator);
    errdefer p.deinit();
    p.style = config.style;
    p.indent_text = config.indent_text;
    p.print_offsets = config.print_offsets;

    switch (hdr.kind) {
        WasmBinaryKind.CoreModule => {
            let mp = CoreModulePrinter.init(allocator, config);
            defer mp.deinit();
            try mp.printModule(data.items, &p);
        },
        WasmBinaryKind.Component => {
            let cp = ComponentPrinter.init(allocator, config);
            try cp.printComponent(data.items, &p);
        },
    }
    return try p.toOwnedSlice();
}
