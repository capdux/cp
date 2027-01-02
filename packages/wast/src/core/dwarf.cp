// DWARF v4 debug info generator (`.debug_info`, `.debug_abbrev`, `.debug_line`, `.debug_str`)
// for mapping WebAssembly code offsets back to WAT source lines and columns.
// Ported from crates.io/wast@264.0.0 src/core/binary/dwarf.rs.

import { Span, LineCol } from "../error.cp";
import { BinaryWriter, GenerateDwarf } from "../encode.cp";
import { OwnedBytes, ManagedVec } from "cap:col";

const std = @import("std");

// DWARF v4 Tags
pub const DW_TAG_COMPILE_UNIT: u32 = 0x11;
pub const DW_TAG_SUBPROGRAM: u32 = 0x2e;
pub const DW_TAG_FORMAL_PARAMETER: u32 = 0x05;
pub const DW_TAG_VARIABLE: u32 = 0x34;
pub const DW_TAG_BASE_TYPE: u32 = 0x24;

// DWARF v4 Attributes
pub const DW_AT_LOCATION: u32 = 0x02;
pub const DW_AT_NAME: u32 = 0x03;
pub const DW_AT_STMT_LIST: u32 = 0x10;
pub const DW_AT_LOW_PC: u32 = 0x11;
pub const DW_AT_HIGH_PC: u32 = 0x12;
pub const DW_AT_LANGUAGE: u32 = 0x13;
pub const DW_AT_COMP_DIR: u32 = 0x1b;
pub const DW_AT_PRODUCER: u32 = 0x25;
pub const DW_AT_DECL_FILE: u32 = 0x3a;
pub const DW_AT_DECL_LINE: u32 = 0x3b;
pub const DW_AT_DECL_COLUMN: u32 = 0x39;
pub const DW_AT_TYPE: u32 = 0x49;
pub const DW_AT_BYTE_SIZE: u32 = 0x0b;
pub const DW_AT_ENCODING: u32 = 0x3e;

// DWARF v4 Forms
pub const DW_FORM_ADDR: u32 = 0x01;
pub const DW_FORM_DATA1: u32 = 0x0b;
pub const DW_FORM_DATA2: u32 = 0x05;
pub const DW_FORM_DATA4: u32 = 0x06;
pub const DW_FORM_STRING: u32 = 0x08;
pub const DW_FORM_STRP: u32 = 0x0e;
pub const DW_FORM_UDATA: u32 = 0x0f;
pub const DW_FORM_REF4: u32 = 0x13;
pub const DW_FORM_SEC_OFFSET: u32 = 0x17;
pub const DW_FORM_EXPRLOC: u32 = 0x18;

// DWARF Line Number Standard Opcodes
pub const DW_LNS_COPY: u8 = 0x01;
pub const DW_LNS_ADVANCE_PC: u8 = 0x02;
pub const DW_LNS_ADVANCE_LINE: u8 = 0x03;
pub const DW_LNS_SET_FILE: u8 = 0x04;
pub const DW_LNS_SET_COLUMN: u8 = 0x05;
pub const DW_LNS_NEGATE_STMT: u8 = 0x06;
pub const DW_LNS_SET_BASIC_BLOCK: u8 = 0x07;
pub const DW_LNS_CONST_ADD_PC: u8 = 0x08;
pub const DW_LNS_FIXED_ADVANCE_PC: u8 = 0x09;

// DWARF Line Number Extended Opcodes
pub const DW_LNE_END_SEQUENCE: u8 = 0x01;
pub const DW_LNE_SET_ADDRESS: u8 = 0x02;
pub const DW_LNE_DEFINE_FILE: u8 = 0x03;

// DWARF Children flags
pub const DW_CHILDREN_NO: u8 = 0x00;
pub const DW_CHILDREN_YES: u8 = 0x01;

/// A single instruction-to-source-location mapping recorded during code section encoding.
pub struct DwarfLineRow {
    pub code_offset: u32,
    pub line: u32,
    pub column: u32,
    pub is_stmt: bool,
}

/// A recorded function subprogram range for `.debug_info`.
pub struct DwarfSubprogram {
    pub name: []const u8,
    pub func_idx: u32,
    pub low_pc: u32,
    pub high_pc: u32,
    pub decl_line: u32,
    pub decl_col: u32,
}

/// String table builder for `.debug_str`.
pub struct DwarfStringTable {
    pub data: OwnedBytes,

    pub static fn init(): DwarfStringTable {
        return DwarfStringTable {
            data: OwnedBytes.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.data.deinit();
    }

    /// Interns a NUL-terminated string in `.debug_str` and returns its byte offset.
    pub fn add(*_, alloc: std.mem.Allocator, s: []const u8): u32! {
        if (_.data.buf.len == 0) _.data.alloc = alloc;
        const offset: u32 = @as(u32, @intCast(_.data.items.len));
        try _.data.appendSlice(s);
        try _.data.appendByte(0);
        return offset;
    }

    pub fn bytes(): []const u8 {
        return _.data.items;
    }
}

/// Builder that collects source-line & subprogram metadata during Core WebAssembly encoding
/// and emits standard DWARF v4 custom sections (`".debug_info"`, `".debug_abbrev"`, `".debug_line"`, `".debug_str"`).
pub struct DwarfBuilder {
    pub mode: GenerateDwarf,
    pub filename: []const u8,
    pub comp_dir: []const u8,
    pub producer: []const u8,
    pub source_text: []const u8,
    pub rows: ManagedVec<DwarfLineRow>,
    pub subprograms: ManagedVec<DwarfSubprogram>,
    pub code_start_pc: u32,
    pub code_end_pc: u32,

    pub static fn init(mode: GenerateDwarf, filename: []const u8, source_text: []const u8): DwarfBuilder {
        return DwarfBuilder {
            mode: mode,
            filename: filename,
            comp_dir: ".",
            producer: "wast-cp 264.0.0",
            source_text: source_text,
            rows: ManagedVec<DwarfLineRow>.init(std.heap.page_allocator),
            subprograms: ManagedVec<DwarfSubprogram>.init(std.heap.page_allocator),
            code_start_pc: 0,
            code_end_pc: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.rows.deinit();
        _.subprograms.deinit();
    }

    pub fn isEnabled(): bool {
        return _.mode != GenerateDwarf.None;
    }

    /// Records a source span at a given byte offset within the WebAssembly code section.
    pub fn recordInstr(*_, alloc: std.mem.Allocator, code_offset: u32, span: Span): void! {
        if (_.mode == GenerateDwarf.None) return;
        const lc = span.linecolIn(_.source_text);
        const line1: u32 = @as(u32, @intCast(lc.line + 1));
        const col1: u32 = @as(u32, @intCast(lc.col + 1));

        // Coalesce consecutive rows at identical (line, col)
        if (_.rows.items.len > 0) {
            const last = _.rows.items[_.rows.items.len - 1];
            if (last.line == line1 && last.column == col1) return;
        }
        if (_.rows.buf.len == 0) _.rows.alloc = alloc;
        try _.rows.push(DwarfLineRow {
            code_offset: code_offset,
            line: line1,
            column: col1,
            is_stmt: true,
        });
        if (code_offset > _.code_end_pc) {
            _.code_end_pc = code_offset;
        }
    }

    /// Records a function subprogram range for `.debug_info`.
    pub fn recordSubprogram(
        *_,
        alloc: std.mem.Allocator,
        name: []const u8,
        func_idx: u32,
        low_pc: u32,
        high_pc: u32,
        span: Span,
    ): void! {
        if (_.mode == GenerateDwarf.None) return;
        const lc = span.linecolIn(_.source_text);
        if (_.subprograms.buf.len == 0) _.subprograms.alloc = alloc;
        try _.subprograms.push(DwarfSubprogram {
            name: name,
            func_idx: func_idx,
            low_pc: low_pc,
            high_pc: high_pc,
            decl_line: @as(u32, @intCast(lc.line + 1)),
            decl_col: @as(u32, @intCast(lc.col + 1)),
        });
        if (high_pc > _.code_end_pc) {
            _.code_end_pc = high_pc;
        }
    }

    /// Emits all DWARF custom sections (`.debug_str`, `.debug_abbrev`, `.debug_info`, `.debug_line`) into `out`.
    pub fn emitSections(alloc: std.mem.Allocator, out: *BinaryWriter): void! {
        if (_.mode == GenerateDwarf.None) return;

        let str_tab = DwarfStringTable.init();
        defer str_tab.deinit(alloc);

        let abbrev = BinaryWriter.init(alloc);
        defer abbrev.deinit();

        let info = BinaryWriter.init(alloc);
        defer info.deinit();

        let line = BinaryWriter.init(alloc);
        defer line.deinit();

        try _.buildAbbrev(&abbrev);
        try _.buildInfo(alloc, &info, &str_tab);
        try _.buildLine(alloc, &line);

        try out.writeCustomSection(".debug_str", str_tab.bytes());
        try out.writeCustomSection(".debug_abbrev", abbrev.bytes());
        try out.writeCustomSection(".debug_info", info.bytes());
        try out.writeCustomSection(".debug_line", line.bytes());
    }

    fn buildAbbrev(w: *BinaryWriter): void! {
        // Abbreviation 1: DW_TAG_compile_unit
        try w.writeU32(1);
        try w.writeU32(DW_TAG_COMPILE_UNIT);
        try w.writeByte(if (_.subprograms.items.len > 0) DW_CHILDREN_YES else DW_CHILDREN_NO);
        try writeAttrForm(w, DW_AT_PRODUCER, DW_FORM_STRP);
        try writeAttrForm(w, DW_AT_NAME, DW_FORM_STRP);
        try writeAttrForm(w, DW_AT_COMP_DIR, DW_FORM_STRP);
        try writeAttrForm(w, DW_AT_STMT_LIST, DW_FORM_SEC_OFFSET);
        try writeAttrForm(w, DW_AT_LOW_PC, DW_FORM_ADDR);
        try writeAttrForm(w, DW_AT_HIGH_PC, DW_FORM_DATA4);
        try writeAttrForm(w, 0, 0);

        // Abbreviation 2: DW_TAG_subprogram
        if (_.subprograms.items.len > 0) {
            try w.writeU32(2);
            try w.writeU32(DW_TAG_SUBPROGRAM);
            try w.writeByte(DW_CHILDREN_NO);
            try writeAttrForm(w, DW_AT_NAME, DW_FORM_STRP);
            try writeAttrForm(w, DW_AT_LOW_PC, DW_FORM_ADDR);
            try writeAttrForm(w, DW_AT_HIGH_PC, DW_FORM_DATA4);
            try writeAttrForm(w, DW_AT_DECL_FILE, DW_FORM_DATA1);
            try writeAttrForm(w, DW_AT_DECL_LINE, DW_FORM_UDATA);
            try writeAttrForm(w, DW_AT_DECL_COLUMN, DW_FORM_UDATA);
            try writeAttrForm(w, 0, 0);
        }

        // End of abbreviation table
        try w.writeU32(0);
    }

    fn buildInfo(alloc: std.mem.Allocator, out: *BinaryWriter, str_tab: *DwarfStringTable): void! {
        let body = BinaryWriter.init(alloc);
        defer body.deinit();

        // DWARF v4 CU header (after unit_length)
        try body.writeByte(4); // version low byte
        try body.writeByte(0); // version high byte
        try body.writeLeU32(0); // debug_abbrev_offset
        try body.writeByte(4); // address_size = 4 (wasm32 code offsets)

        // CU DIE (abbrev 1)
        try body.writeU32(1);
        const prod_off = try str_tab.add(alloc, _.producer);
        const name_off = try str_tab.add(alloc, _.filename);
        const dir_off = try str_tab.add(alloc, _.comp_dir);
        try body.writeLeU32(prod_off);
        try body.writeLeU32(name_off);
        try body.writeLeU32(dir_off);
        try body.writeLeU32(0); // DW_AT_stmt_list = 0
        try body.writeLeU32(_.code_start_pc);
        const cu_size = if (_.code_end_pc >= _.code_start_pc) _.code_end_pc - _.code_start_pc else 0;
        try body.writeLeU32(cu_size);

        // Child subprogram DIEs (abbrev 2)
        if (_.subprograms.items.len > 0) {
            for (sp of _.subprograms.items) {
                try body.writeU32(2);
                const sp_name_off = try str_tab.add(alloc, sp.name);
                try body.writeLeU32(sp_name_off);
                try body.writeLeU32(sp.low_pc);
                const sp_len = if (sp.high_pc >= sp.low_pc) sp.high_pc - sp.low_pc else 0;
                try body.writeLeU32(sp_len);
                try body.writeByte(1); // file index 1
                try body.writeU32(sp.decl_line);
                try body.writeU32(sp.decl_col);
            }
            try body.writeU32(0); // end of CU children
        }

        // Unit length prefix (32-bit DWARF)
        try out.writeLeU32(@as(u32, @intCast(body.len())));
        try out.writeBytes(body.bytes());
    }

    fn buildLine(alloc: std.mem.Allocator, out: *BinaryWriter): void! {
        let header = BinaryWriter.init(alloc);
        defer header.deinit();

        try header.writeByte(1); // minimum_instruction_length = 1
        try header.writeByte(1); // maximum_operations_per_instruction = 1
        try header.writeByte(1); // default_is_stmt = true
        try header.writeByte(@as(u8, @bitCast(@as(i8, -5)))); // line_base = -5
        try header.writeByte(14); // line_range = 14
        try header.writeByte(13); // opcode_base = 13

        // Standard opcode lengths (1..12)
        const std_lens: [12]u8 = [0, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 1];
        try header.writeBytes(std_lens[0..]);

        // Include directories (empty list terminated by 0)
        try header.writeByte(0);

        // File names table: 1 entry + terminator
        try header.writeBytes(_.filename);
        try header.writeByte(0); // NUL
        try header.writeU32(0);  // dir index
        try header.writeU32(0);  // mtime
        try header.writeU32(0);  // file size
        try header.writeByte(0); // end of file names

        // Line number program
        let prog = BinaryWriter.init(alloc);
        defer prog.deinit();

        let cur_addr: u32 = 0;
        let cur_line: i64 = 1;
        let cur_col: u32 = 0;
        let initialized: bool = false;

        for (row of _.rows.items) {
            if (!initialized) {
                // Extended opcode: DW_LNE_set_address (len = 1 + 4 = 5)
                try prog.writeByte(0);
                try prog.writeU32(5);
                try prog.writeByte(DW_LNE_SET_ADDRESS);
                try prog.writeLeU32(row.code_offset);
                cur_addr = row.code_offset;
                initialized = true;
            } else if (row.code_offset > cur_addr) {
                try prog.writeByte(DW_LNS_ADVANCE_PC);
                try prog.writeU32(row.code_offset - cur_addr);
                cur_addr = row.code_offset;
            }

            const target_line: i64 = @as(i64, row.line);
            if (target_line != cur_line) {
                try prog.writeByte(DW_LNS_ADVANCE_LINE);
                try prog.writeI64(target_line - cur_line);
                cur_line = target_line;
            }

            if (row.column != cur_col) {
                try prog.writeByte(DW_LNS_SET_COLUMN);
                try prog.writeU32(row.column);
                cur_col = row.column;
            }

            try prog.writeByte(DW_LNS_COPY);
        }

        // End sequence
        try prog.writeByte(0);
        try prog.writeU32(1);
        try prog.writeByte(DW_LNE_END_SEQUENCE);

        // Assemble full `.debug_line` unit
        let unit = BinaryWriter.init(alloc);
        defer unit.deinit();

        try unit.writeByte(4); // version 4
        try unit.writeByte(0);
        try unit.writeLeU32(@as(u32, @intCast(header.len())));
        try unit.writeBytes(header.bytes());
        try unit.writeBytes(prog.bytes());

        try out.writeLeU32(@as(u32, @intCast(unit.len())));
        try out.writeBytes(unit.bytes());
    }
}

fn writeAttrForm(w: *BinaryWriter, attr: u32, form: u32): void! {
    try w.writeU32(attr);
    try w.writeU32(form);
}
