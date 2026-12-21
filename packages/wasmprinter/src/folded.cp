// Folded S-expression WAT instruction printer (`Config.fold_instructions`).
// Ported from crates.io/wasmprinter@0.264.0 src/operator.rs (PrintOperatorFolded).

import { BinaryReader } from "./reader.cp";
import { PrintBuffer } from "./print.cp";
import { ModuleNames } from "./types.cp";
import { OperatorState, ControlKind } from "./operand_stack.cp";
import { printSingleOp } from "./operator_core.cp";
import { coreOpcodeArity } from "./simd_full.cp";

const std = @import("std");

import { ManagedVec } from "cap:col";

/// A folded S-expression node representing `(op child_0 child_1 ...)`.
pub struct FoldedExpr {
    pub allocator: std.mem.Allocator,
    pub head: []u8,
    pub children: std.ArrayListUnmanaged(*FoldedExpr),

    pub static fn create(allocator: std.mem.Allocator, head: []const u8): !*FoldedExpr {
        let node = try unsafe { allocator.create(FoldedExpr) };
        errdefer { unsafe { allocator.destroy(node); } }
        const dup = try unsafe { allocator.dupe(u8, head) };
        node.* = FoldedExpr {
            allocator: allocator,
            head: dup,
            children: std.ArrayListUnmanaged(*FoldedExpr).empty,
        };
        return node;
    }

    pub fn deinit(*_) {
        const alloc = _.allocator;
        for (ch of _.children.items) {
            ch.deinit();
        }
        _.children.deinit(alloc);
        unsafe { alloc.free(_.head); }
        unsafe { alloc.destroy(_); }
    }

    pub fn formatTo(p: *PrintBuffer): !void {
        try p.writeChar('(');
        try p.writeStr(_.head);
        for (ch of _.children.items) {
            try p.writeSpace();
            try ch.formatTo(p);
        }
        try p.writeChar(')');
    }
}

/// Fold a flat WebAssembly expression into nested S-expressions such as `(i32.add (local.get 0) (local.get 1))`.
pub fn printFoldedExpression(
    allocator: std.mem.Allocator,
    r: *BinaryReader,
    p: *PrintBuffer,
    names: *const ModuleNames,
    func_index: u32,
): !void {
    let state = OperatorState.init(allocator, func_index, false);
    defer state.deinit();
    * = try state.stack.pushFrame(ControlKind.Function, 0, 0);

    let expr_stack = ManagedVec<*FoldedExpr>.init(allocator);
    defer {
        for (e of expr_stack.items) e.deinit();
        expr_stack.deinit();
    }

    let tmp_buf = PrintBuffer.init(allocator);
    defer tmp_buf.deinit();

    while (!r.eof()) {
        const opcode = try r.readByte();
        if (opcode == 0x0b) {
            * = state.stack.popFrame();
            if (state.stack.depth() == 0) break;
            // Flush current stack inside nested block
            for (e of expr_stack.items) {
                try p.writeIndent();
                try e.formatTo(p);
                try p.newline();
                e.deinit();
            }
            expr_stack.clearRetainingCapacity();
            p.dedent();
            try p.writeIndent();
            try p.writeStr(")");
            try p.newline();
            continue;
        }
        if (opcode == 0x05) {
            for (e of expr_stack.items) {
                try p.writeIndent();
                try e.formatTo(p);
                try p.newline();
                e.deinit();
            }
            expr_stack.clearRetainingCapacity();
            p.dedent();
            try p.writeIndent();
            try p.writeStr(") (else");
            try p.newline();
            p.indent();
            continue;
        }

        tmp_buf.clear();
        try printSingleOp(opcode, r, &tmp_buf, names, &state, true);

        // Structured control flow opens a multi-line folded block
        if (opcode == 0x02 or opcode == 0x03 or opcode == 0x04) {
            for (e of expr_stack.items) {
                try p.writeIndent();
                try e.formatTo(p);
                try p.newline();
                e.deinit();
            }
            expr_stack.clearRetainingCapacity();
            try p.writeIndent();
            try p.writeChar('(');
            try p.writeStr(tmp_buf.asSlice());
            try p.newline();
            p.indent();
            continue;
        }

        const arity = coreOpcodeArity(opcode);
        let node = try FoldedExpr.create(allocator, tmp_buf.asSlice());
        errdefer node.deinit();

        const pop_cnt = @min(arity.pops, expr_stack.items.len);
        if (pop_cnt > 0) {
            const start = expr_stack.items.len - pop_cnt;
            let k = start;
            while (k < expr_stack.items.len) {
                try node.children.append(allocator, expr_stack.items[k]);
                k += 1;
            }
            expr_stack.items.len = start;
        }

        if (arity.pushes > 0) {
            try expr_stack.push(node);
        } else {
            try p.writeIndent();
            try node.formatTo(p);
            try p.newline();
            node.deinit();
        }
    }

    for (e of expr_stack.items) {
        try p.writeIndent();
        try e.formatTo(p);
        try p.newline();
        e.deinit();
    }
    expr_stack.clearRetainingCapacity();
}
