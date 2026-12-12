// PDF Content Stream `Operation`, `Content` encoder/decoder, and text extraction
// Ported from crates.io/lopdf@0.48.0 src/content.rs & src/parser_aux.rs
const std = @import("std");
import { PdfErr, Object, ObjectKind, StringFormat } from "./object.cp";

pub struct Operation {
    pub operator: []u8;
    pub operands: std.ArrayListUnmanaged(Object);

    pub static fn init(alloc: std.mem.Allocator, op: string): !Operation {
        return Operation{
            operator: alloc.dupe(u8, op)?,
            operands: std.ArrayListUnmanaged(Object).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.operator.len > 0) {
            alloc.free(_.operator);
        }
        let i: usize = 0;
        while (i < _.operands.items.len) {
            _.operands.items[i].deinit(alloc);
            i += 1;
        }
        _.operands.deinit(alloc);
    }

    pub fn pushOperand(*_, alloc: std.mem.Allocator, obj: Object): !void {
        _.operands.append(alloc, obj)?;
    }
}

pub struct Content {
    pub alloc: std.mem.Allocator;
    pub operations: std.ArrayListUnmanaged(Operation);

    pub static fn init(alloc: std.mem.Allocator): Content {
        return Content{
            alloc: alloc,
            operations: std.ArrayListUnmanaged(Operation).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.operations.items.len) {
            _.operations.items[i].deinit(_.alloc);
            i += 1;
        }
        _.operations.deinit(_.alloc);
    }

    pub fn addOperation(*_, op: Operation): !void {
        _.operations.append(_.alloc, op)?;
    }

    pub fn encode(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.operations.items.len) {
            const op = &_.operations.items[i];
            let j: usize = 0;
            while (j < op.operands.items.len) {
                writeInlineObject(alloc, &out, &op.operands.items[j])?;
                out.append(alloc, ' ')?;
                j += 1;
            }
            out.appendSlice(alloc, op.operator)?;
            out.append(alloc, '\n')?;
            i += 1;
        }
        return out.toOwnedSlice(alloc);
    }

    // Extract plain text from Tj / TJ / ' / " text-showing operators in this content stream
    pub fn extractText(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.operations.items.len) {
            const op = &_.operations.items[i];
            if (std.mem.eql(u8, op.operator, "Tj") || std.mem.eql(u8, op.operator, "'")) {
                if (op.operands.items.len >= 1 && op.operands.items[0].kind == .String) {
                    out.appendSlice(alloc, op.operands.items[0].bytes_val)?;
                }
            } else if (std.mem.eql(u8, op.operator, "\"")) {
                if (op.operands.items.len >= 3 && op.operands.items[2].kind == .String) {
                    out.appendSlice(alloc, op.operands.items[2].bytes_val)?;
                }
            } else if (std.mem.eql(u8, op.operator, "TJ")) {
                if (op.operands.items.len >= 1 && op.operands.items[0].kind == .Array) {
                    const arr = op.operands.items[0].array_val.items;
                    let k: usize = 0;
                    while (k < arr.len) {
                        if (arr[k].kind == .String) {
                            out.appendSlice(alloc, arr[k].bytes_val)?;
                        } else if (arr[k].kind == .Integer && arr[k].int_val < -120) {
                            out.append(alloc, ' ')?;
                        } else if (arr[k].kind == .Real && arr[k].real_val < -120.0) {
                            out.append(alloc, ' ')?;
                        }
                        k += 1;
                    }
                }
            } else if (std.mem.eql(u8, op.operator, "T*") || std.mem.eql(u8, op.operator, "TD") || std.mem.eql(u8, op.operator, "Td")) {
                if (out.items.len > 0 && out.items[out.items.len - 1] != '\n') {
                    out.append(alloc, '\n')?;
                }
            }
            i += 1;
        }
        return out.toOwnedSlice(alloc);
    }
}

pub fn writeInlineObject(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), obj: *const Object): !void {
    switch (obj.kind) {
        .Null => out.appendSlice(alloc, "null")?,
        .Boolean => out.appendSlice(alloc, if (obj.bool_val) "true" else "false")?,
        .Integer => {
            let buf: [32]u8 = [0; 32];
            const s = std.fmt.bufPrint(&buf, "{d}", .{obj.int_val}) catch return PdfErr.OutOfMemory;
            out.appendSlice(alloc, s)?;
        },
        .Real => {
            let buf: [64]u8 = [0; 64];
            const s = std.fmt.bufPrint(&buf, "{d:.4}", .{obj.real_val}) catch return PdfErr.OutOfMemory;
            out.appendSlice(alloc, s)?;
        },
        .Name => {
            out.append(alloc, '/')?;
            let i: usize = 0;
            while (i < obj.bytes_val.len) {
                const c = obj.bytes_val[i];
                if (c <= 0x20 || c >= 0x7f || c == '#' || c == '/' || c == '(' || c == ')' || c == '[' || c == ']' || c == '<' || c == '>' || c == '%') {
                    const hex = "0123456789ABCDEF";
                    const esc: [3]u8 = [ '#', hex[(c >> 4) as usize], hex[(c & 0x0f) as usize] ];
                    out.appendSlice(alloc, &esc)?;
                } else {
                    out.append(alloc, c)?;
                }
                i += 1;
            }
        },
        .String => {
            if (obj.str_format == .Hexadecimal) {
                const hex = "0123456789ABCDEF";
                out.append(alloc, '<')?;
                let i: usize = 0;
                while (i < obj.bytes_val.len) {
                    out.append(alloc, hex[(obj.bytes_val[i] >> 4) as usize])?;
                    out.append(alloc, hex[(obj.bytes_val[i] & 0x0f) as usize])?;
                    i += 1;
                }
                out.append(alloc, '>')?;
            } else {
                out.append(alloc, '(')?;
                let i: usize = 0;
                while (i < obj.bytes_val.len) {
                    const c = obj.bytes_val[i];
                    if (c == '(' || c == ')' || c == '\\') {
                        out.append(alloc, '\\')?;
                        out.append(alloc, c)?;
                    } else if (c == '\n') {
                        out.appendSlice(alloc, "\\n")?;
                    } else if (c == '\r') {
                        out.appendSlice(alloc, "\\r")?;
                    } else {
                        out.append(alloc, c)?;
                    }
                    i += 1;
                }
                out.append(alloc, ')')?;
            }
        },
        .Array => {
            out.append(alloc, '[')?;
            let i: usize = 0;
            while (i < obj.array_val.items.len) {
                if (i > 0) { out.append(alloc, ' ')?; }
                writeInlineObject(alloc, out, obj.array_val.items[i])?;
                i += 1;
            }
            out.append(alloc, ']')?;
        },
        .Dictionary => {
            out.appendSlice(alloc, "<<")?;
            if (d := obj.dict_val) {
                let i: usize = 0;
                while (i < d.entries.items.len) {
                    out.append(alloc, '/')?;
                    out.appendSlice(alloc, d.entries.items[i].key)?;
                    out.append(alloc, ' ')?;
                    writeInlineObject(alloc, out, d.entries.items[i].value)?;
                    if (i + 1 < d.entries.items.len) { out.append(alloc, ' ')?; }
                    i += 1;
                }
            }
            out.appendSlice(alloc, ">>")?;
        },
        .Reference => {
            let buf: [48]u8 = [0; 48];
            const s = std.fmt.bufPrint(&buf, "{d} {d} R", .{ obj.ref_val.num, obj.ref_val.gen }) catch return PdfErr.OutOfMemory;
            out.appendSlice(alloc, s)?;
        },
        .Stream => {
            if (st := obj.stream_val) {
                let dict_obj = Object.dictionary(st.dict);
                writeInlineObject(alloc, out, &dict_obj)?;
                out.appendSlice(alloc, "\nstream\n")?;
                out.appendSlice(alloc, st.content)?;
                out.appendSlice(alloc, "\nendstream")?;
            }
        },
    }
}
