// WebAssembly Core Module WAT printer and `Config` builder.
// Ported from crates.io/wasmprinter@0.264.0 src/lib.rs.

import { bytesEq } from "cap:bin";
import { BinaryReader, WasmBinaryKind } from "./reader.cp";
import { PrintBuffer, PrintStyle } from "./print.cp";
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
    EXTERN_FUNC,
    EXTERN_TABLE,
    EXTERN_MEMORY,
    EXTERN_GLOBAL,
    EXTERN_TAG,
    ValType,
    Limits,
    TableType,
    GlobalType,
    ModuleNames,
    readValType,
} from "./types.cp";
import { OperatorState } from "./operand_stack.cp";
import { printExpression } from "./operator_core.cp";
import { printFoldedExpression } from "./folded.cp";
import { printKnownCustomSection } from "./custom_sections.cp";

const std = @import("std");

/// Configuration controlling WAT formatting (`wasmprinter::Config`).
pub struct Config {
    pub print_offsets: bool,
    pub print_skeleton: bool,
    pub name_unnamed: bool,
    pub fold_instructions: bool,
    pub print_custom_sections: bool,
    pub indent_text: []const u8,
    pub style: PrintStyle,

    pub static fn default(): Config {
        return Config {
            print_offsets: false,
            print_skeleton: false,
            name_unnamed: false,
            fold_instructions: false,
            print_custom_sections: false,
            indent_text: "  ",
            style: PrintStyle.Plain,
        };
    }

    pub fn printOffsets(*_, enable: bool): *Config {
        _.print_offsets = enable;
        return _;
    }

    pub fn printSkeleton(*_, enable: bool): *Config {
        _.print_skeleton = enable;
        return _;
    }

    pub fn nameUnnamed(*_, enable: bool): *Config {
        _.name_unnamed = enable;
        return _;
    }

    pub fn foldInstructions(*_, enable: bool): *Config {
        _.fold_instructions = enable;
        return _;
    }

    pub fn printCustomSections(*_, enable: bool): *Config {
        _.print_custom_sections = enable;
        return _;
    }

    pub fn indentText(*_, text: []const u8): *Config {
        _.indent_text = text;
        return _;
    }

    pub fn color(*_, enable: bool): *Config {
        _.style = if (enable) PrintStyle.AnsiColor else PrintStyle.Plain;
        return _;
    }
}

/// Stored function type signature (`params`, `results`) for printing function headers.
pub struct FuncTypeSig {
    pub params: std.ArrayListUnmanaged(ValType),
    pub results: std.ArrayListUnmanaged(ValType),

    pub static fn init(): FuncTypeSig {
        return FuncTypeSig {
            params: std.ArrayListUnmanaged(ValType).empty,
            results: std.ArrayListUnmanaged(ValType).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.params.deinit(allocator);
        _.results.deinit(allocator);
    }
}

/// Stateful Core WebAssembly Module -> WAT printer.
pub struct CoreModulePrinter {
    pub allocator: std.mem.Allocator,
    pub config: Config,
    pub names: ModuleNames,
    pub types: std.ArrayListUnmanaged(FuncTypeSig),
    pub func_type_indices: std.ArrayListUnmanaged(u32),
    pub num_imported_funcs: u32,
    pub num_imported_tables: u32,
    pub num_imported_memories: u32,
    pub num_imported_globals: u32,
    pub num_imported_tags: u32,
    pub next_func: u32,
    pub next_table: u32,
    pub next_memory: u32,
    pub next_global: u32,
    pub next_tag: u32,
    pub next_elem: u32,
    pub next_data: u32,

    pub static fn init(allocator: std.mem.Allocator, config: Config): CoreModulePrinter {
        return CoreModulePrinter {
            allocator: allocator,
            config: config,
            names: ModuleNames.init(allocator),
            types: std.ArrayListUnmanaged(FuncTypeSig).empty,
            func_type_indices: std.ArrayListUnmanaged(u32).empty,
            num_imported_funcs: 0,
            num_imported_tables: 0,
            num_imported_memories: 0,
            num_imported_globals: 0,
            num_imported_tags: 0,
            next_func: 0,
            next_table: 0,
            next_memory: 0,
            next_global: 0,
            next_tag: 0,
            next_elem: 0,
            next_data: 0,
        };
    }

    pub fn deinit(*_) {
        _.names.deinit();
        for (t of _.types.items) {
            let sig = t;
            sig.deinit(_.allocator);
        }
        _.types.deinit(_.allocator);
        _.func_type_indices.deinit(_.allocator);
    }

    /// Pre-scan the module binary for a custom `"name"` section so names are available for all earlier sections.
    pub fn prescanNames(*_, wasm: []const u8): !void {
        let r = BinaryReader.init(wasm);
        * = try r.readHeader();
        while (!r.eof()) {
            const sec = try r.readSection();
            if (sec.id == SEC_CUSTOM) {
                let cr = BinaryReader.init(sec.payload);
                const cname = cr.readString() catch continue;
                if (bytesEq(cname, "name")) {
                    _.names.parseNameSection(sec.payload[cr.pos..]) catch {};
                }
            }
        }
    }

    /// Print a complete Core WebAssembly binary into `p`.
    pub fn printModule(*_, wasm: []const u8, p: *PrintBuffer): !void {
        try _.prescanNames(wasm);

        let r = BinaryReader.init(wasm);
        const hdr = try r.readHeader();
        if (hdr.kind != WasmBinaryKind.CoreModule) return error.ExpectedCoreModule;

        try p.writeIndent();
        try p.writeStr("(");
        try p.writeKeyword("module");
        if (mname := _.names.module_name) {
            try p.writeSpace();
            try p.writeName(mname);
        }
        p.indent();

        let has_body = false;
        while (!r.eof()) {
            const sec = try r.readSection();
            const emitted = try _.printSection(sec.id, sec.payload, sec.offset, p);
            if (emitted) has_body = true;
        }

        p.dedent();
        if (has_body) {
            try p.newline();
            try p.writeIndent();
        }
        try p.writeStr(")");
        try p.newline();
    }

    fn printSection(*_, id: u8, payload: []const u8, offset: usize, p: *PrintBuffer): !bool {
        let r = BinaryReader.initWithOffset(payload, offset);
        switch (id) {
            SEC_TYPE => { try _.printTypeSection(&r, p); return true; },
            SEC_IMPORT => { try _.printImportSection(&r, p); return true; },
            SEC_FUNCTION => { try _.parseFunctionSection(&r); return false; },
            SEC_TABLE => { try _.printTableSection(&r, p); return true; },
            SEC_MEMORY => { try _.printMemorySection(&r, p); return true; },
            SEC_TAG => { try _.printTagSection(&r, p); return true; },
            SEC_GLOBAL => { try _.printGlobalSection(&r, p); return true; },
            SEC_EXPORT => { try _.printExportSection(&r, p); return true; },
            SEC_START => { try _.printStartSection(&r, p); return true; },
            SEC_ELEMENT => { try _.printElementSection(&r, p); return true; },
            SEC_DATA_COUNT => {
                * = try r.readVarU32();
                return false;
            },
            SEC_CODE => { try _.printCodeSection(&r, p); return true; },
            SEC_DATA => { try _.printDataSection(&r, p); return true; },
            SEC_CUSTOM => {
                if (!_.config.print_custom_sections) return false;
                const cname = r.readString() catch return false;
                try p.newline();
                try printKnownCustomSection(_.allocator, cname, payload[r.pos..], p);
                return true;
            },
            else => return false,
        }
    }

    fn printIndexOrName(p: *PrintBuffer, name: ([]const u8)?, idx: u32): !void {
        try p.writeSpace();
        if (nm := name) {
            try p.writeName(nm);
        } else if (_.config.name_unnamed) {
            let tmp: [24]u8 = undefined;
            const s = std.fmt.bufPrint(tmp[0..], "id{d}", .{idx}) catch "id";
            try p.writeName(s);
        } else {
            try p.writeStr("(;");
            try p.writeU32(idx);
            try p.writeStr(";)");
        }
    }

    fn printTypeSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const type_idx: u32 = @intCast(_.types.items.len);
            const tag = try r.readByte();
            let sig = FuncTypeSig.init();
            errdefer sig.deinit(_.allocator);

            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("type");
            try _.printIndexOrName(p, _.names.typeName(type_idx), type_idx);

            if (tag == 0x60) {
                const nparams = try r.readVarU32();
                let pi: u32 = 0;
                while (pi < nparams) {
                    try sig.params.append(_.allocator, try readValType(r));
                    pi += 1;
                }
                const nresults = try r.readVarU32();
                let ri: u32 = 0;
                while (ri < nresults) {
                    try sig.results.append(_.allocator, try readValType(r));
                    ri += 1;
                }
                try p.writeStr(" (");
                try p.writeKeyword("func");
                try printFuncTypeParts(p, sig.params.items, sig.results.items);
                try p.writeStr(")");
            } else if (tag == 0x5f) {
                // GC struct type
                const nfields = try r.readVarU32();
                try p.writeStr(" (");
                try p.writeKeyword("struct");
                let fi: u32 = 0;
                while (fi < nfields) {
                    const vt = try readValType(r);
                    const mut_b = try r.readByte();
                    try p.writeStr(" (");
                    try p.writeKeyword("field");
                    try p.writeSpace();
                    if (mut_b == 1) {
                        try p.writeStr("(mut ");
                        try vt.print(p);
                        try p.writeStr(")");
                    } else {
                        try vt.print(p);
                    }
                    try p.writeStr(")");
                    fi += 1;
                }
                try p.writeStr(")");
            } else if (tag == 0x5e) {
                // GC array type
                const vt = try readValType(r);
                const mut_b = try r.readByte();
                try p.writeStr(" (");
                try p.writeKeyword("array");
                try p.writeSpace();
                if (mut_b == 1) {
                    try p.writeStr("(mut ");
                    try vt.print(p);
                    try p.writeStr(")");
                } else {
                    try vt.print(p);
                }
                try p.writeStr(")");
            } else {
                try p.writeStr(" (func)");
            }

            try p.writeStr(")");
            try _.types.append(_.allocator, sig);
            i += 1;
        }
    }

    fn printImportSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const module_name = try r.readString();
            const field_name = try r.readString();
            const kind = try r.readByte();

            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("import");
            try p.writeSpace();
            try p.writeEscapedString(module_name);
            try p.writeSpace();
            try p.writeEscapedString(field_name);
            try p.writeStr(" (");

            switch (kind) {
                EXTERN_FUNC => {
                    const tidx = try r.readVarU32();
                    const fidx = _.next_func;
                    _.next_func += 1;
                    _.num_imported_funcs += 1;
                    try p.writeKeyword("func");
                    try _.printIndexOrName(p, _.names.funcName(fidx), fidx);
                    try p.writeStr(" (");
                    try p.writeKeyword("type");
                    try p.writeSpace();
                    try p.writeU32(tidx);
                    try p.writeStr(")");
                },
                EXTERN_TABLE => {
                    const tt = try TableType.read(r);
                    const tidx = _.next_table;
                    _.next_table += 1;
                    _.num_imported_tables += 1;
                    try p.writeKeyword("table");
                    try _.printIndexOrName(p, _.names.tableName(tidx), tidx);
                    try p.writeSpace();
                    try tt.print(p);
                },
                EXTERN_MEMORY => {
                    const lim = try Limits.read(r);
                    const midx = _.next_memory;
                    _.next_memory += 1;
                    _.num_imported_memories += 1;
                    try p.writeKeyword("memory");
                    try _.printIndexOrName(p, _.names.memoryName(midx), midx);
                    try p.writeSpace();
                    try lim.print(p);
                },
                EXTERN_GLOBAL => {
                    const gt = try GlobalType.read(r);
                    const gidx = _.next_global;
                    _.next_global += 1;
                    _.num_imported_globals += 1;
                    try p.writeKeyword("global");
                    try _.printIndexOrName(p, _.names.globalName(gidx), gidx);
                    try p.writeSpace();
                    try gt.print(p);
                },
                EXTERN_TAG => {
                    * = try r.readByte(); // attribute (0 = exception)
                    const tidx = try r.readVarU32();
                    const tag_idx = _.next_tag;
                    _.next_tag += 1;
                    _.num_imported_tags += 1;
                    try p.writeKeyword("tag");
                    try _.printIndexOrName(p, _.names.tagName(tag_idx), tag_idx);
                    try p.writeStr(" (");
                    try p.writeKeyword("type");
                    try p.writeSpace();
                    try p.writeU32(tidx);
                    try p.writeStr(")");
                },
                else => return error.InvalidImportKind,
            }
            try p.writeStr("))");
            i += 1;
        }
    }

    fn parseFunctionSection(*_, r: *BinaryReader): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const tidx = try r.readVarU32();
            try _.func_type_indices.append(_.allocator, tidx);
            i += 1;
        }
    }

    fn printTableSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const tt = try TableType.read(r);
            const tidx = _.next_table;
            _.next_table += 1;
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("table");
            try _.printIndexOrName(p, _.names.tableName(tidx), tidx);
            try p.writeSpace();
            try tt.print(p);
            try p.writeStr(")");
            i += 1;
        }
    }

    fn printMemorySection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const lim = try Limits.read(r);
            const midx = _.next_memory;
            _.next_memory += 1;
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("memory");
            try _.printIndexOrName(p, _.names.memoryName(midx), midx);
            try p.writeSpace();
            try lim.print(p);
            try p.writeStr(")");
            i += 1;
        }
    }

    fn printTagSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            * = try r.readByte();
            const tidx = try r.readVarU32();
            const tag_idx = _.next_tag;
            _.next_tag += 1;
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("tag");
            try _.printIndexOrName(p, _.names.tagName(tag_idx), tag_idx);
            try p.writeStr(" (");
            try p.writeKeyword("type");
            try p.writeSpace();
            try p.writeU32(tidx);
            try p.writeStr("))");
            i += 1;
        }
    }

    fn printGlobalSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const gt = try GlobalType.read(r);
            const gidx = _.next_global;
            _.next_global += 1;
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("global");
            try _.printIndexOrName(p, _.names.globalName(gidx), gidx);
            try p.writeSpace();
            try gt.print(p);
            try p.writeStr(" (");
            let op_state = OperatorState.init(_.allocator, 0, false);
            defer op_state.deinit();
            try printExpression(r, p, &_.names, &op_state, true);
            try p.writeStr("))");
            i += 1;
        }
    }

    fn printExportSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const name = try r.readString();
            const kind = try r.readByte();
            const idx = try r.readVarU32();
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("export");
            try p.writeSpace();
            try p.writeEscapedString(name);
            try p.writeStr(" (");
            switch (kind) {
                EXTERN_FUNC => {
                    try p.writeKeyword("func");
                    try p.writeSpace();
                    if (nm := _.names.funcName(idx)) { try p.writeName(nm); } else { try p.writeU32(idx); }
                },
                EXTERN_TABLE => {
                    try p.writeKeyword("table");
                    try p.writeSpace();
                    if (nm := _.names.tableName(idx)) { try p.writeName(nm); } else { try p.writeU32(idx); }
                },
                EXTERN_MEMORY => {
                    try p.writeKeyword("memory");
                    try p.writeSpace();
                    if (nm := _.names.memoryName(idx)) { try p.writeName(nm); } else { try p.writeU32(idx); }
                },
                EXTERN_GLOBAL => {
                    try p.writeKeyword("global");
                    try p.writeSpace();
                    if (nm := _.names.globalName(idx)) { try p.writeName(nm); } else { try p.writeU32(idx); }
                },
                EXTERN_TAG => {
                    try p.writeKeyword("tag");
                    try p.writeSpace();
                    if (nm := _.names.tagName(idx)) { try p.writeName(nm); } else { try p.writeU32(idx); }
                },
                else => return error.InvalidExportKind,
            }
            try p.writeStr("))");
            i += 1;
        }
    }

    fn printStartSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const fidx = try r.readVarU32();
        try p.newline();
        try p.writeIndent();
        try p.writeStr("(");
        try p.writeKeyword("start");
        try p.writeSpace();
        if (nm := _.names.funcName(fidx)) { try p.writeName(nm); } else { try p.writeU32(fidx); }
        try p.writeStr(")");
    }

    fn printElementSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const flags = try r.readVarU32();
            const eidx = _.next_elem;
            _.next_elem += 1;
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("elem");
            try _.printIndexOrName(p, _.names.elemName(eidx), eidx);

            if (flags == 0) {
                // Active, table 0, offset expr, vec(funcidx)
                try p.writeStr(" (");
                let op_state = OperatorState.init(_.allocator, 0, false);
                defer op_state.deinit();
                try printExpression(r, p, &_.names, &op_state, true);
                try p.writeStr(") ");
                try p.writeKeyword("func");
                const n = try r.readVarU32();
                let k: u32 = 0;
                while (k < n) {
                    const f = try r.readVarU32();
                    try p.writeSpace();
                    try p.writeU32(f);
                    k += 1;
                }
            } else if (flags == 1 or flags == 3) {
                if (flags == 3) {
                    try p.writeSpace();
                    try p.writeKeyword("declare");
                }
                * = try r.readByte(); // elemkind 0x00
                try p.writeSpace();
                try p.writeKeyword("func");
                const n = try r.readVarU32();
                let k: u32 = 0;
                while (k < n) {
                    const f = try r.readVarU32();
                    try p.writeSpace();
                    try p.writeU32(f);
                    k += 1;
                }
            } else if (flags == 2) {
                const table_idx = try r.readVarU32();
                try p.writeStr(" (");
                try p.writeKeyword("table");
                try p.writeSpace();
                try p.writeU32(table_idx);
                try p.writeStr(") (");
                let op_state = OperatorState.init(_.allocator, 0, false);
                defer op_state.deinit();
                try printExpression(r, p, &_.names, &op_state, true);
                try p.writeStr(") ");
                * = try r.readByte();
                try p.writeKeyword("func");
                const n = try r.readVarU32();
                let k: u32 = 0;
                while (k < n) {
                    const f = try r.readVarU32();
                    try p.writeSpace();
                    try p.writeU32(f);
                    k += 1;
                }
            } else {
                // Expression-based element segment (flags 4..7)
                const is_active = (flags & 1) == 0;
                const has_table_idx = (flags & 2) != 0;
                if (is_active) {
                    if (has_table_idx) {
                        const tidx = try r.readVarU32();
                        try p.writeStr(" (table ");
                        try p.writeU32(tidx);
                        try p.writeStr(")");
                    }
                    try p.writeStr(" (");
                    let op_state = OperatorState.init(_.allocator, 0, false);
                    defer op_state.deinit();
                    try printExpression(r, p, &_.names, &op_state, true);
                    try p.writeStr(")");
                } else if (has_table_idx) {
                    try p.writeStr(" declare");
                }
                if ((flags & 4) != 0 and (flags != 4)) {
                    const rt = try readValType(r);
                    try p.writeSpace();
                    try rt.print(p);
                }
                const n = try r.readVarU32();
                let k: u32 = 0;
                while (k < n) {
                    try p.writeStr(" (item ");
                    let op_state = OperatorState.init(_.allocator, 0, false);
                    defer op_state.deinit();
                    try printExpression(r, p, &_.names, &op_state, true);
                    try p.writeStr(")");
                    k += 1;
                }
            }
            try p.writeStr(")");
            i += 1;
        }
    }

    fn printCodeSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const body_size: usize = @intCast(try r.readVarU32());
            const body_off = r.originalOffset();
            const body_bytes = try r.readBytes(body_size);
            const fidx = _.next_func;
            _.next_func += 1;
            const tidx: u32 = if (@as(usize, i) < _.func_type_indices.items.len) _.func_type_indices.items[@as(usize, i)] else 0;

            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("func");
            try _.printIndexOrName(p, _.names.funcName(fidx), fidx);
            try p.writeStr(" (");
            try p.writeKeyword("type");
            try p.writeSpace();
            try p.writeU32(tidx);
            try p.writeStr(")");

            let num_params: u32 = 0;
            if (@as(usize, tidx) < _.types.items.len) {
                const sig = _.types.items[@as(usize, tidx)];
                num_params = @intCast(sig.params.items.len);
                try printFuncTypeParts(p, sig.params.items, sig.results.items);
            }

            if (_.config.print_skeleton) {
                try p.writeStr(" ...)");
                i += 1;
                continue;
            }

            let br = BinaryReader.initWithOffset(body_bytes, body_off);
            const local_decl_cnt = try br.readVarU32();
            p.indent();
            try p.newline();

            let cur_local = num_params;
            let li: u32 = 0;
            while (li < local_decl_cnt) {
                const n_locals = try br.readVarU32();
                const vt = try readValType(&br);
                if (n_locals > 0) {
                    try p.writeIndent();
                    try p.writeStr("(");
                    try p.writeKeyword("local");
                    let k: u32 = 0;
                    while (k < n_locals) {
                        if (nm := _.names.localName(fidx, cur_local)) {
                            try p.writeSpace();
                            try p.writeName(nm);
                        }
                        try p.writeSpace();
                        try vt.print(p);
                        cur_local += 1;
                        k += 1;
                    }
                    try p.writeStr(")");
                    try p.newline();
                }
                li += 1;
            }

            if (_.config.fold_instructions) {
                try printFoldedExpression(_.allocator, &br, p, &_.names, fidx);
            } else {
                let op_state = OperatorState.init(_.allocator, fidx, _.config.print_offsets);
                defer op_state.deinit();
                try printExpression(&br, p, &_.names, &op_state, false);
            }

            p.dedent();
            try p.writeIndent();
            try p.writeStr(")");
            i += 1;
        }
    }

    fn printDataSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const flags = try r.readVarU32();
            const didx = _.next_data;
            _.next_data += 1;
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("data");
            try _.printIndexOrName(p, _.names.dataName(didx), didx);

            if (flags == 0) {
                try p.writeStr(" (");
                let op_state = OperatorState.init(_.allocator, 0, false);
                defer op_state.deinit();
                try printExpression(r, p, &_.names, &op_state, true);
                try p.writeStr(")");
            } else if (flags == 2) {
                const midx = try r.readVarU32();
                try p.writeStr(" (");
                try p.writeKeyword("memory");
                try p.writeSpace();
                try p.writeU32(midx);
                try p.writeStr(") (");
                let op_state = OperatorState.init(_.allocator, 0, false);
                defer op_state.deinit();
                try printExpression(r, p, &_.names, &op_state, true);
                try p.writeStr(")");
            }
            const bytes = try r.readString();
            try p.writeSpace();
            try p.writeEscapedBytes(bytes);
            try p.writeStr(")");
            i += 1;
        }
    }
}

fn printFuncTypeParts(p: *PrintBuffer, params: []const ValType, results: []const ValType): !void {
    if (params.len > 0) {
        try p.writeStr(" (");
        try p.writeKeyword("param");
        for (pt of params) {
            try p.writeSpace();
            try pt.print(p);
        }
        try p.writeStr(")");
    }
    if (results.len > 0) {
        try p.writeStr(" (");
        try p.writeKeyword("result");
        for (rt of results) {
            try p.writeSpace();
            try rt.print(p);
        }
        try p.writeStr(")");
    }
}
