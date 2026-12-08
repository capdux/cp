// Specialized printers and parsers for standard WebAssembly custom sections:
// `producers`, `target_features`, `sourceMappingURL`, `dylink.0`, `linking`, and `build_id`.

import { bytesEq } from "cap:bin";
import { BinaryReader } from "./reader.cp";
import { PrintBuffer } from "./print.cp";

const std = @import("std");

/// Single `(name, version)` entry inside a WebAssembly `producers` custom section field.
pub struct ProducerValue {
    pub name: []const u8,
    pub version: []const u8,
}

/// Named field inside a `producers` section (e.g. `"language"`, `"processed-by"`, `"sdk"`).
pub struct ProducerField {
    pub name: []const u8,
    pub values: std.ArrayListUnmanaged(ProducerValue),

    pub static fn init(name: []const u8): ProducerField {
        return ProducerField { name: name, values: std.ArrayListUnmanaged(ProducerValue).empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.values.deinit(allocator);
    }
}

/// Parsed `producers` custom section.
pub struct ProducersSection {
    pub allocator: std.mem.Allocator,
    pub fields: std.ArrayListUnmanaged(ProducerField),

    pub static fn init(allocator: std.mem.Allocator): ProducersSection {
        return ProducersSection {
            allocator: allocator,
            fields: std.ArrayListUnmanaged(ProducerField).empty,
        };
    }

    pub fn deinit(*_) {
        for (f of _.fields.items) {
            let mut_f = f;
            mut_f.deinit(_.allocator);
        }
        _.fields.deinit(_.allocator);
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): !ProducersSection {
        let out = ProducersSection.init(allocator);
        errdefer out.deinit();
        let r = BinaryReader.init(payload);
        const field_cnt = try r.readVarU32();
        let fi: u32 = 0;
        while (fi < field_cnt) {
            const fname = try r.readString();
            let pf = ProducerField.init(fname);
            errdefer pf.deinit(allocator);
            const val_cnt = try r.readVarU32();
            let vi: u32 = 0;
            while (vi < val_cnt) {
                const vname = try r.readString();
                const vver = try r.readString();
                try pf.values.append(allocator, ProducerValue { name: vname, version: vver });
                vi += 1;
            }
            try out.fields.append(allocator, pf);
            fi += 1;
        }
        return out;
    }

    pub fn print(p: *PrintBuffer): !void {
        try p.writeIndent();
        try p.writeStr("(@producers");
        p.indent();
        for (f of _.fields.items) {
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword(f.name);
            for (v of f.values.items) {
                try p.writeSpace();
                try p.writeEscapedString(v.name);
                try p.writeSpace();
                try p.writeEscapedString(v.version);
            }
            try p.writeStr(")");
        }
        p.dedent();
        try p.newline();
        try p.writeIndent();
        try p.writeStr(")");
    }
}

/// Target feature status prefix byte in `target_features` custom section.
pub enum FeatureStatus {
    Used,       // '+' (0x2b)
    Required,   // '=' (0x3d)
    Disallowed, // '-' (0x2d)

    pub static fn fromByte(b: u8): !FeatureStatus {
        switch (b) {
            '+' => return FeatureStatus.Used,
            '=' => return FeatureStatus.Required,
            '-' => return FeatureStatus.Disallowed,
            else => return error.InvalidFeatureStatus,
        }
    }

    pub fn toChar(): u8 {
        switch (_) {
            FeatureStatus.Used => return '+',
            FeatureStatus.Required => return '=',
            FeatureStatus.Disallowed => return '-',
        }
    }
}

/// Single feature entry in a `target_features` custom section.
pub struct TargetFeature {
    pub status: FeatureStatus,
    pub name: []const u8,
}

/// Parsed `target_features` custom section.
pub struct TargetFeaturesSection {
    pub allocator: std.mem.Allocator,
    pub features: std.ArrayListUnmanaged(TargetFeature),

    pub static fn init(allocator: std.mem.Allocator): TargetFeaturesSection {
        return TargetFeaturesSection {
            allocator: allocator,
            features: std.ArrayListUnmanaged(TargetFeature).empty,
        };
    }

    pub fn deinit(*_) {
        _.features.deinit(_.allocator);
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): !TargetFeaturesSection {
        let out = TargetFeaturesSection.init(allocator);
        errdefer out.deinit();
        let r = BinaryReader.init(payload);
        const cnt = try r.readVarU32();
        let i: u32 = 0;
        while (i < cnt) {
            const st = try FeatureStatus.fromByte(try r.readByte());
            const name = try r.readString();
            try out.features.append(allocator, TargetFeature { status: st, name: name });
            i += 1;
        }
        return out;
    }

    pub fn print(p: *PrintBuffer): !void {
        try p.writeIndent();
        try p.writeStr("(@target_features");
        for (f of _.features.items) {
            try p.writeSpace();
            try p.writeChar(f.status.toChar());
            try p.writeEscapedString(f.name);
        }
        try p.writeStr(")");
    }
}

/// Parsed `dylink.0` dynamic linking metadata subsection (`WASM_DYLINK_MEM_INFO`).
pub struct DylinkMemInfo {
    pub memory_size: u32,
    pub memory_alignment: u32,
    pub table_size: u32,
    pub table_alignment: u32,
}

/// Parsed `dylink.0` custom section.
pub struct DylinkSection {
    pub allocator: std.mem.Allocator,
    pub mem_info: DylinkMemInfo?,
    pub needed: std.ArrayListUnmanaged([]const u8),

    pub static fn init(allocator: std.mem.Allocator): DylinkSection {
        return DylinkSection {
            allocator: allocator,
            mem_info: null,
            needed: std.ArrayListUnmanaged([]const u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.needed.deinit(_.allocator);
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): !DylinkSection {
        let out = DylinkSection.init(allocator);
        errdefer out.deinit();
        let r = BinaryReader.init(payload);
        while (!r.eof()) {
            const sub_id = try r.readByte();
            const sub_len: usize = @intCast(try r.readVarU32());
            const sub_bytes = try r.readBytes(sub_len);
            let sr = BinaryReader.init(sub_bytes);
            if (sub_id == 1) {
                const ms = try sr.readVarU32();
                const ma = try sr.readVarU32();
                const ts = try sr.readVarU32();
                const ta = try sr.readVarU32();
                out.mem_info = DylinkMemInfo {
                    memory_size: ms,
                    memory_alignment: ma,
                    table_size: ts,
                    table_alignment: ta,
                };
            } else if (sub_id == 2) {
                const n = try sr.readVarU32();
                let i: u32 = 0;
                while (i < n) {
                    try out.needed.append(allocator, try sr.readString());
                    i += 1;
                }
            }
        }
        return out;
    }

    pub fn print(p: *PrintBuffer): !void {
        try p.writeIndent();
        try p.writeStr("(@dylink.0");
        if (mi := _.mem_info) {
            try p.writeStr(" (mem-info ");
            try p.writeU32(mi.memory_size);
            try p.writeSpace();
            try p.writeU32(mi.memory_alignment);
            try p.writeSpace();
            try p.writeU32(mi.table_size);
            try p.writeSpace();
            try p.writeU32(mi.table_alignment);
            try p.writeStr(")");
        }
        for (dep of _.needed.items) {
            try p.writeStr(" (needed ");
            try p.writeEscapedString(dep);
            try p.writeStr(")");
        }
        try p.writeStr(")");
    }
}

/// Single relocation entry inside a `reloc.<section>` custom section.
pub struct RelocEntry {
    pub kind: u8,
    pub offset: u32,
    pub index: u32,
    pub addend: i32?,

    pub fn kindName(): []const u8 {
        switch (_.kind) {
            0 => return "R_WASM_FUNCTION_INDEX_LEB",
            1 => return "R_WASM_TABLE_INDEX_SLEB",
            2 => return "R_WASM_TABLE_INDEX_I32",
            3 => return "R_WASM_MEMORY_ADDR_LEB",
            4 => return "R_WASM_MEMORY_ADDR_SLEB",
            5 => return "R_WASM_MEMORY_ADDR_I32",
            6 => return "R_WASM_TYPE_INDEX_LEB",
            7 => return "R_WASM_GLOBAL_INDEX_LEB",
            8 => return "R_WASM_FUNCTION_OFFSET_I32",
            9 => return "R_WASM_SECTION_OFFSET_I32",
            10 => return "R_WASM_TAG_INDEX_LEB",
            13 => return "R_WASM_MEMORY_ADDR_REL_SLEB",
            14 => return "R_WASM_TABLE_INDEX_REL_SLEB",
            15 => return "R_WASM_GLOBAL_INDEX_I32",
            16 => return "R_WASM_MEMORY_ADDR_LEB64",
            17 => return "R_WASM_MEMORY_ADDR_SLEB64",
            18 => return "R_WASM_MEMORY_ADDR_I64",
            else => return "R_WASM_UNKNOWN",
        }
    }
}

/// Parsed `reloc.*` custom section for WebAssembly object files.
pub struct RelocSection {
    pub allocator: std.mem.Allocator,
    pub target_section: u32,
    pub entries: std.ArrayListUnmanaged(RelocEntry),

    pub static fn init(allocator: std.mem.Allocator, target_section: u32): RelocSection {
        return RelocSection {
            allocator: allocator,
            target_section: target_section,
            entries: std.ArrayListUnmanaged(RelocEntry).empty,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): !RelocSection {
        let r = BinaryReader.init(payload);
        const target = try r.readVarU32();
        let out = RelocSection.init(allocator, target);
        errdefer out.deinit();
        const cnt = try r.readVarU32();
        let i: u32 = 0;
        while (i < cnt) {
            const kind = try r.readByte();
            const offset = try r.readVarU32();
            const index = try r.readVarU32();
            let addend: i32? = null;
            if (kind == 3 or kind == 4 or kind == 5 or kind == 8 or kind == 9 or kind == 13 or kind == 16 or kind == 17 or kind == 18) {
                addend = try r.readVarI32();
            }
            try out.entries.append(allocator, RelocEntry {
                kind: kind,
                offset: offset,
                index: index,
                addend: addend,
            });
            i += 1;
        }
        return out;
    }

    pub fn print(p: *PrintBuffer): !void {
        try p.writeIndent();
        try p.writeStr("(@reloc (section ");
        try p.writeU32(_.target_section);
        try p.writeStr(")");
        for (e of _.entries.items) {
            try p.writeStr(" (");
            try p.writeKeyword(e.kindName());
            try p.writeStr(" offset=");
            try p.writeU32(e.offset);
            try p.writeStr(" index=");
            try p.writeU32(e.index);
            if (a := e.addend) {
                try p.writeStr(" addend=");
                try p.writeI32(a);
            }
            try p.writeStr(")");
        }
        try p.writeStr(")");
    }
}

/// Format any recognized WebAssembly custom section (or fall back to generic `(@custom "name" "...")`).
pub fn printKnownCustomSection(
    allocator: std.mem.Allocator,
    name: []const u8,
    payload: []const u8,
    p: *PrintBuffer,
): !void {
    if (name.len > 6 and bytesEq(name[0..6], "reloc.")) {
        let sec = RelocSection.parse(allocator, payload) catch {
            try printGenericCustom(name, payload, p);
            return;
        };
        defer sec.deinit();
        try sec.print(p);
        return;
    }
    if (bytesEq(name, "producers")) {
        let sec = ProducersSection.parse(allocator, payload) catch {
            try printGenericCustom(name, payload, p);
            return;
        };
        defer sec.deinit();
        try sec.print(p);
        return;
    }
    if (bytesEq(name, "target_features")) {
        let sec = TargetFeaturesSection.parse(allocator, payload) catch {
            try printGenericCustom(name, payload, p);
            return;
        };
        defer sec.deinit();
        try sec.print(p);
        return;
    }
    if (bytesEq(name, "dylink.0")) {
        let sec = DylinkSection.parse(allocator, payload) catch {
            try printGenericCustom(name, payload, p);
            return;
        };
        defer sec.deinit();
        try sec.print(p);
        return;
    }
    if (bytesEq(name, "sourceMappingURL")) {
        let r = BinaryReader.init(payload);
        const url = r.readString() catch {
            try printGenericCustom(name, payload, p);
            return;
        };
        try p.writeIndent();
        try p.writeStr("(@sourceMappingURL ");
        try p.writeEscapedString(url);
        try p.writeStr(")");
        return;
    }
    if (bytesEq(name, "build_id")) {
        try p.writeIndent();
        try p.writeStr("(@build_id ");
        try p.writeEscapedBytes(payload);
        try p.writeStr(")");
        return;
    }
    try printGenericCustom(name, payload, p);
}

fn printGenericCustom(name: []const u8, payload: []const u8, p: *PrintBuffer): !void {
    try p.writeIndent();
    try p.writeStr("(@custom ");
    try p.writeEscapedString(name);
    try p.writeSpace();
    try p.writeEscapedBytes(payload);
    try p.writeStr(")");
}
