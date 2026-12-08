// WebAssembly Component Model binary -> WAT printer.
// Ported from crates.io/wasmprinter@0.264.0 src/component.rs.

import { BinaryReader, WasmBinaryKind } from "./reader.cp";
import { PrintBuffer } from "./print.cp";
import { Config, CoreModulePrinter } from "./module_printer.cp";

const std = @import("std");

/// Component Model section IDs.
pub const COMP_SEC_CUSTOM: u8 = 0;
pub const COMP_SEC_CORE_MODULE: u8 = 1;
pub const COMP_SEC_CORE_INSTANCE: u8 = 2;
pub const COMP_SEC_CORE_TYPE: u8 = 3;
pub const COMP_SEC_COMPONENT: u8 = 4;
pub const COMP_SEC_INSTANCE: u8 = 5;
pub const COMP_SEC_ALIAS: u8 = 6;
pub const COMP_SEC_TYPE: u8 = 7;
pub const COMP_SEC_CANON: u8 = 8;
pub const COMP_SEC_START: u8 = 9;
pub const COMP_SEC_IMPORT: u8 = 10;
pub const COMP_SEC_EXPORT: u8 = 11;

/// Stateful WebAssembly Component Model -> WAT printer (`wasmprinter::component`).
pub struct ComponentPrinter {
    pub allocator: std.mem.Allocator,
    pub config: Config,
    pub next_core_module: u32,
    pub next_core_instance: u32,
    pub next_core_type: u32,
    pub next_core_func: u32,
    pub next_component: u32,
    pub next_instance: u32,
    pub next_type: u32,
    pub next_func: u32,
    pub next_value: u32,

    pub static fn init(allocator: std.mem.Allocator, config: Config): ComponentPrinter {
        return ComponentPrinter {
            allocator: allocator,
            config: config,
            next_core_module: 0,
            next_core_instance: 0,
            next_core_type: 0,
            next_core_func: 0,
            next_component: 0,
            next_instance: 0,
            next_type: 0,
            next_func: 0,
            next_value: 0,
        };
    }

    /// Print a WebAssembly Component Model binary into `p`.
    pub fn printComponent(*_, wasm: []const u8, p: *PrintBuffer): !void {
        let r = BinaryReader.init(wasm);
        const hdr = try r.readHeader();
        if (hdr.kind != WasmBinaryKind.Component) return error.ExpectedComponent;

        try p.writeIndent();
        try p.writeStr("(");
        try p.writeKeyword("component");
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
            COMP_SEC_CORE_MODULE => {
                const idx = _.next_core_module;
                _.next_core_module += 1;
                try p.newline();
                try p.writeIndent();
                try p.writeStr("(");
                try p.writeKeyword("core module");
                try p.writeStr(" (;");
                try p.writeU32(idx);
                try p.writeStr(";)");
                if (_.config.print_skeleton) {
                    try p.writeStr(" ...)");
                    return true;
                }
                p.indent();
                try p.newline();
                let mp = CoreModulePrinter.init(_.allocator, _.config);
                defer mp.deinit();
                try mp.printModule(payload, p);
                p.dedent();
                try p.writeIndent();
                try p.writeStr(")");
                return true;
            },
            COMP_SEC_CORE_INSTANCE => {
                try _.printCoreInstanceSection(&r, p);
                return true;
            },
            COMP_SEC_CORE_TYPE => {
                const count = try r.readVarU32();
                let i: u32 = 0;
                while (i < count) {
                    const idx = _.next_core_type;
                    _.next_core_type += 1;
                    try p.newline();
                    try p.writeIndent();
                    try p.writeStr("(");
                    try p.writeKeyword("core type");
                    try p.writeStr(" (;");
                    try p.writeU32(idx);
                    try p.writeStr(";) ...)");
                    i += 1;
                }
                return count > 0;
            },
            COMP_SEC_COMPONENT => {
                const idx = _.next_component;
                _.next_component += 1;
                try p.newline();
                try p.writeIndent();
                try p.writeStr("(");
                try p.writeKeyword("component");
                try p.writeStr(" (;");
                try p.writeU32(idx);
                try p.writeStr(";)");
                p.indent();
                try p.newline();
                let sub = ComponentPrinter.init(_.allocator, _.config);
                try sub.printComponent(payload, p);
                p.dedent();
                try p.writeIndent();
                try p.writeStr(")");
                return true;
            },
            COMP_SEC_INSTANCE => {
                try _.printInstanceSection(&r, p);
                return true;
            },
            COMP_SEC_ALIAS => {
                try _.printAliasSection(&r, p);
                return true;
            },
            COMP_SEC_TYPE => {
                try _.printComponentTypeSection(&r, p);
                return true;
            },
            COMP_SEC_CANON => {
                try _.printCanonSection(&r, p);
                return true;
            },
            COMP_SEC_START => {
                try _.printComponentStartSection(&r, p);
                return true;
            },
            COMP_SEC_IMPORT => {
                try _.printComponentImportSection(&r, p);
                return true;
            },
            COMP_SEC_EXPORT => {
                try _.printComponentExportSection(&r, p);
                return true;
            },
            else => return false,
        }
    }

    fn printCoreInstanceSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const idx = _.next_core_instance;
            _.next_core_instance += 1;
            const kind = try r.readByte();
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("core instance");
            try p.writeStr(" (;");
            try p.writeU32(idx);
            try p.writeStr(";)");
            if (kind == 0x00) {
                const mod_idx = try r.readVarU32();
                try p.writeStr(" (");
                try p.writeKeyword("instantiate");
                try p.writeSpace();
                try p.writeU32(mod_idx);
                const nargs = try r.readVarU32();
                let ai: u32 = 0;
                while (ai < nargs) {
                    const aname = try r.readString();
                    * = try r.readByte(); // 0x12 instance
                    const aidx = try r.readVarU32();
                    try p.writeStr(" (");
                    try p.writeKeyword("with");
                    try p.writeSpace();
                    try p.writeEscapedString(aname);
                    try p.writeStr(" (instance ");
                    try p.writeU32(aidx);
                    try p.writeStr("))");
                    ai += 1;
                }
                try p.writeStr(")");
            } else if (kind == 0x01) {
                const nex = try r.readVarU32();
                let ei: u32 = 0;
                while (ei < nex) {
                    const ename = try r.readString();
                    const ekind = try r.readByte();
                    const eidx = try r.readVarU32();
                    try p.writeStr(" (");
                    try p.writeKeyword("export");
                    try p.writeSpace();
                    try p.writeEscapedString(ename);
                    try p.writeStr(" (");
                    try printCoreSortName(ekind, p);
                    try p.writeSpace();
                    try p.writeU32(eidx);
                    try p.writeStr("))");
                    ei += 1;
                }
            }
            try p.writeStr(")");
            i += 1;
        }
    }

    fn printInstanceSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const idx = _.next_instance;
            _.next_instance += 1;
            const kind = try r.readByte();
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("instance");
            try p.writeStr(" (;");
            try p.writeU32(idx);
            try p.writeStr(";)");
            if (kind == 0x00) {
                const comp_idx = try r.readVarU32();
                try p.writeStr(" (");
                try p.writeKeyword("instantiate");
                try p.writeSpace();
                try p.writeU32(comp_idx);
                const nargs = try r.readVarU32();
                let ai: u32 = 0;
                while (ai < nargs) {
                    const aname = try r.readString();
                    try p.writeStr(" (");
                    try p.writeKeyword("with");
                    try p.writeSpace();
                    try p.writeEscapedString(aname);
                    try p.writeSpace();
                    try printComponentSortRef(r, p);
                    try p.writeStr(")");
                    ai += 1;
                }
                try p.writeStr(")");
            } else if (kind == 0x01) {
                const nex = try r.readVarU32();
                let ei: u32 = 0;
                while (ei < nex) {
                    const ename = try readComponentExternName(r);
                    try p.writeStr(" (");
                    try p.writeKeyword("export");
                    try p.writeSpace();
                    try p.writeEscapedString(ename);
                    try p.writeSpace();
                    try printComponentSortRef(r, p);
                    try p.writeStr(")");
                    ei += 1;
                }
            }
            try p.writeStr(")");
            i += 1;
        }
    }

    fn printAliasSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const sort = try r.readByte();
            let core_sort: u8 = 0;
            if (sort == 0x00) {
                core_sort = try r.readByte();
            }
            const target = try r.readByte();
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("alias");
            if (target == 0x00) {
                const inst = try r.readVarU32();
                const name = try r.readString();
                try p.writeStr(" ");
                try p.writeKeyword("export");
                try p.writeSpace();
                try p.writeU32(inst);
                try p.writeSpace();
                try p.writeEscapedString(name);
            } else if (target == 0x01) {
                const inst = try r.readVarU32();
                const name = try r.readString();
                try p.writeStr(" ");
                try p.writeKeyword("core export");
                try p.writeSpace();
                try p.writeU32(inst);
                try p.writeSpace();
                try p.writeEscapedString(name);
            } else if (target == 0x02) {
                const ct = try r.readVarU32();
                const idx = try r.readVarU32();
                try p.writeStr(" ");
                try p.writeKeyword("outer");
                try p.writeSpace();
                try p.writeU32(ct);
                try p.writeSpace();
                try p.writeU32(idx);
            }
            try p.writeStr(" (");
            if (sort == 0x00) {
                try p.writeKeyword("core");
                try p.writeSpace();
                try printCoreSortName(core_sort, p);
            } else {
                try printComponentSortName(sort, p);
            }
            try p.writeStr("))");
            i += 1;
        }
    }

    fn printComponentTypeSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const idx = _.next_type;
            _.next_type += 1;
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("type");
            try p.writeStr(" (;");
            try p.writeU32(idx);
            try p.writeStr(";) ");
            try printComponentTypeDef(r, p);
            try p.writeStr(")");
            i += 1;
        }
    }

    fn printCanonSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const kind = try r.readByte();
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            if (kind == 0x00) {
                // canon lift
                * = try r.readByte(); // 0x00
                const core_func = try r.readVarU32();
                const nopts = try r.readVarU32();
                try p.writeKeyword("func");
                const fidx = _.next_func;
                _.next_func += 1;
                try p.writeStr(" (;");
                try p.writeU32(fidx);
                try p.writeStr(";) (");
                try p.writeKeyword("canon lift");
                try p.writeStr(" (core func ");
                try p.writeU32(core_func);
                try p.writeStr(")");
                try printCanonOptions(r, nopts, p);
                const tidx = try r.readVarU32();
                try p.writeStr(") (type ");
                try p.writeU32(tidx);
                try p.writeStr(")");
            } else if (kind == 0x01) {
                // canon lower
                * = try r.readByte(); // 0x00
                const func_idx = try r.readVarU32();
                const nopts = try r.readVarU32();
                const cfidx = _.next_core_func;
                _.next_core_func += 1;
                try p.writeKeyword("core func");
                try p.writeStr(" (;");
                try p.writeU32(cfidx);
                try p.writeStr(";) (");
                try p.writeKeyword("canon lower");
                try p.writeStr(" (func ");
                try p.writeU32(func_idx);
                try p.writeStr(")");
                try printCanonOptions(r, nopts, p);
                try p.writeStr(")");
            } else if (kind == 0x02) {
                const ty = try r.readVarU32();
                try p.writeKeyword("core func");
                try p.writeStr(" (canon resource.new ");
                try p.writeU32(ty);
                try p.writeStr(")");
            } else if (kind == 0x03) {
                const ty = try r.readVarU32();
                try p.writeKeyword("core func");
                try p.writeStr(" (canon resource.drop ");
                try p.writeU32(ty);
                try p.writeStr(")");
            } else if (kind == 0x04) {
                const ty = try r.readVarU32();
                try p.writeKeyword("core func");
                try p.writeStr(" (canon resource.rep ");
                try p.writeU32(ty);
                try p.writeStr(")");
            }
            try p.writeStr(")");
            i += 1;
        }
    }

    fn printComponentStartSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const fidx = try r.readVarU32();
        const nargs = try r.readVarU32();
        try p.newline();
        try p.writeIndent();
        try p.writeStr("(");
        try p.writeKeyword("start");
        try p.writeSpace();
        try p.writeU32(fidx);
        let i: u32 = 0;
        while (i < nargs) {
            const arg = try r.readVarU32();
            try p.writeStr(" (value ");
            try p.writeU32(arg);
            try p.writeStr(")");
            i += 1;
        }
        const nres = try r.readVarU32();
        let j: u32 = 0;
        while (j < nres) {
            const vidx = _.next_value;
            _.next_value += 1;
            try p.writeStr(" (result (value (;");
            try p.writeU32(vidx);
            try p.writeStr(";)))");
            j += 1;
        }
        try p.writeStr(")");
    }

    fn printComponentImportSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const name = try readComponentExternName(r);
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("import");
            try p.writeSpace();
            try p.writeEscapedString(name);
            try p.writeSpace();
            try printComponentExternDesc(r, p);
            try p.writeStr(")");
            i += 1;
        }
    }

    fn printComponentExportSection(*_, r: *BinaryReader, p: *PrintBuffer): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const name = try readComponentExternName(r);
            try p.newline();
            try p.writeIndent();
            try p.writeStr("(");
            try p.writeKeyword("export");
            try p.writeSpace();
            try p.writeEscapedString(name);
            try p.writeSpace();
            try printComponentSortRef(r, p);
            const has_desc = try r.readByte();
            if (has_desc == 0x01) {
                try p.writeSpace();
                try printComponentExternDesc(r, p);
            }
            try p.writeStr(")");
            i += 1;
        }
    }
}

fn readComponentExternName(r: *BinaryReader): ![]const u8 {
    const disc = try r.readByte();
    if (disc == 0x00 or disc == 0x01) {
        return try r.readString();
    }
    return error.InvalidComponentExternName;
}

fn printCoreSortName(sort: u8, p: *PrintBuffer): !void {
    switch (sort) {
        0x00 => try p.writeKeyword("func"),
        0x01 => try p.writeKeyword("table"),
        0x02 => try p.writeKeyword("memory"),
        0x03 => try p.writeKeyword("global"),
        0x10 => try p.writeKeyword("type"),
        0x11 => try p.writeKeyword("module"),
        0x12 => try p.writeKeyword("instance"),
        else => try p.writeKeyword("item"),
    }
}

fn printComponentSortName(sort: u8, p: *PrintBuffer): !void {
    switch (sort) {
        0x01 => try p.writeKeyword("func"),
        0x02 => try p.writeKeyword("value"),
        0x03 => try p.writeKeyword("type"),
        0x04 => try p.writeKeyword("component"),
        0x05 => try p.writeKeyword("instance"),
        else => try p.writeKeyword("item"),
    }
}

fn printComponentSortRef(r: *BinaryReader, p: *PrintBuffer): !void {
    const sort = try r.readByte();
    try p.writeStr("(");
    if (sort == 0x00) {
        const cs = try r.readByte();
        const idx = try r.readVarU32();
        try p.writeKeyword("core");
        try p.writeSpace();
        try printCoreSortName(cs, p);
        try p.writeSpace();
        try p.writeU32(idx);
    } else {
        const idx = try r.readVarU32();
        try printComponentSortName(sort, p);
        try p.writeSpace();
        try p.writeU32(idx);
    }
    try p.writeStr(")");
}

fn printComponentExternDesc(r: *BinaryReader, p: *PrintBuffer): !void {
    const kind = try r.readByte();
    try p.writeStr("(");
    switch (kind) {
        0x00 => {
            * = try r.readByte(); // 0x11 module
            const tidx = try r.readVarU32();
            try p.writeKeyword("core module");
            try p.writeStr(" (type ");
            try p.writeU32(tidx);
            try p.writeStr(")");
        },
        0x01 => {
            const tidx = try r.readVarU32();
            try p.writeKeyword("func");
            try p.writeStr(" (type ");
            try p.writeU32(tidx);
            try p.writeStr(")");
        },
        0x02 => {
            try p.writeKeyword("value");
            try p.writeSpace();
            try printComponentValType(r, p);
        },
        0x03 => {
            const bound = try r.readByte();
            try p.writeKeyword("type");
            if (bound == 0x00) {
                const tidx = try r.readVarU32();
                try p.writeStr(" (eq ");
                try p.writeU32(tidx);
                try p.writeStr(")");
            } else {
                try p.writeStr(" (sub resource)");
            }
        },
        0x04 => {
            const tidx = try r.readVarU32();
            try p.writeKeyword("component");
            try p.writeStr(" (type ");
            try p.writeU32(tidx);
            try p.writeStr(")");
        },
        0x05 => {
            const tidx = try r.readVarU32();
            try p.writeKeyword("instance");
            try p.writeStr(" (type ");
            try p.writeU32(tidx);
            try p.writeStr(")");
        },
        else => return error.InvalidComponentExternDesc,
    }
    try p.writeStr(")");
}

fn printComponentValType(r: *BinaryReader, p: *PrintBuffer): !void {
    const b = try r.peekByte();
    if ((b & 0x80) == 0 and b >= 0x70) {
        * = try r.readByte();
        switch (b) {
            0x7f => try p.writeType("bool"),
            0x7e => try p.writeType("s8"),
            0x7d => try p.writeType("u8"),
            0x7c => try p.writeType("s16"),
            0x7b => try p.writeType("u16"),
            0x7a => try p.writeType("s32"),
            0x79 => try p.writeType("u32"),
            0x78 => try p.writeType("s64"),
            0x77 => try p.writeType("u64"),
            0x76 => try p.writeType("f32"),
            0x75 => try p.writeType("f64"),
            0x74 => try p.writeType("char"),
            0x73 => try p.writeType("string"),
            else => try p.writeType("any"),
        }
        return;
    }
    const idx = try r.readVarI33();
    try p.writeU32(@intCast(@max(idx, 0)));
}

fn printComponentTypeDef(r: *BinaryReader, p: *PrintBuffer): !void {
    const tag = try r.readByte();
    switch (tag) {
        0x40 => {
            // Component func type
            try p.writeStr("(");
            try p.writeKeyword("func");
            const nparams = try r.readVarU32();
            let pi: u32 = 0;
            while (pi < nparams) {
                const pname = try r.readString();
                try p.writeStr(" (");
                try p.writeKeyword("param");
                try p.writeSpace();
                try p.writeEscapedString(pname);
                try p.writeSpace();
                try printComponentValType(r, p);
                try p.writeStr(")");
                pi += 1;
            }
            const res_tag = try r.readByte();
            if (res_tag == 0x00) {
                try p.writeStr(" (");
                try p.writeKeyword("result");
                try p.writeSpace();
                try printComponentValType(r, p);
                try p.writeStr(")");
            } else if (res_tag == 0x01) {
                const nres = try r.readVarU32();
                let ri: u32 = 0;
                while (ri < nres) {
                    const rname = try r.readString();
                    try p.writeStr(" (");
                    try p.writeKeyword("result");
                    try p.writeSpace();
                    try p.writeEscapedString(rname);
                    try p.writeSpace();
                    try printComponentValType(r, p);
                    try p.writeStr(")");
                    ri += 1;
                }
            }
            try p.writeStr(")");
        },
        0x72 => {
            // record
            const nf = try r.readVarU32();
            try p.writeStr("(");
            try p.writeKeyword("record");
            let fi: u32 = 0;
            while (fi < nf) {
                const fname = try r.readString();
                try p.writeStr(" (");
                try p.writeKeyword("field");
                try p.writeSpace();
                try p.writeEscapedString(fname);
                try p.writeSpace();
                try printComponentValType(r, p);
                try p.writeStr(")");
                fi += 1;
            }
            try p.writeStr(")");
        },
        0x70 => {
            // list
            try p.writeStr("(");
            try p.writeKeyword("list");
            try p.writeSpace();
            try printComponentValType(r, p);
            try p.writeStr(")");
        },
        0x6f => {
            // tuple
            const nt = try r.readVarU32();
            try p.writeStr("(");
            try p.writeKeyword("tuple");
            let ti: u32 = 0;
            while (ti < nt) {
                try p.writeSpace();
                try printComponentValType(r, p);
                ti += 1;
            }
            try p.writeStr(")");
        },
        0x6b => {
            // option
            try p.writeStr("(");
            try p.writeKeyword("option");
            try p.writeSpace();
            try printComponentValType(r, p);
            try p.writeStr(")");
        },
        0x6a => {
            // result
            const has_ok = try r.readByte();
            try p.writeStr("(");
            try p.writeKeyword("result");
            if (has_ok == 1) {
                try p.writeSpace();
                try printComponentValType(r, p);
            }
            const has_err = try r.readByte();
            if (has_err == 1) {
                try p.writeStr(" (error ");
                try printComponentValType(r, p);
                try p.writeStr(")");
            }
            try p.writeStr(")");
        },
        0x69 => {
            const idx = try r.readVarU32();
            try p.writeStr("(own ");
            try p.writeU32(idx);
            try p.writeStr(")");
        },
        0x68 => {
            const idx = try r.readVarU32();
            try p.writeStr("(borrow ");
            try p.writeU32(idx);
            try p.writeStr(")");
        },
        else => {
            try p.writeType("prim");
        },
    }
}

fn printCanonOptions(r: *BinaryReader, count: u32, p: *PrintBuffer): !void {
    let i: u32 = 0;
    while (i < count) {
        const opt = try r.readByte();
        switch (opt) {
            0x00 => try p.writeStr(" string-encoding=utf8"),
            0x01 => try p.writeStr(" string-encoding=utf16"),
            0x02 => try p.writeStr(" string-encoding=latin1+utf16"),
            0x03 => {
                const mem = try r.readVarU32();
                try p.writeStr(" (memory ");
                try p.writeU32(mem);
                try p.writeStr(")");
            },
            0x04 => {
                const f = try r.readVarU32();
                try p.writeStr(" (realloc ");
                try p.writeU32(f);
                try p.writeStr(")");
            },
            0x05 => {
                const f = try r.readVarU32();
                try p.writeStr(" (post-return ");
                try p.writeU32(f);
                try p.writeStr(")");
            },
            else => {},
        }
        i += 1;
    }
}
