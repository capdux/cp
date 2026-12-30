// cpc_cp/src/sema/diag.cp
// AI-First 3-part semantic diagnostic emitters (`error[Exxxx]` + cause + help + suggestion).
// 1:1 lossless parity with `cpc/src/sema/mod.rs::SemaError::to_diagnostic`.

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { Span } from "../span.cp";
import { findStandardBuiltinImport, findClosestMatch } from "../diagnostic.cp";
import { SemaTypeId, TY_ANY, TY_UNKNOWN, TY_USIZE, TY_I32 } from "./types.cp";
import { Analyzer } from "./state.cp";

pub fn emitUndefinedSymbol(az: *Analyzer, sym: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("undefined symbol '{s}'", .{sym})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("identifier '{s}' is not declared in current scope or imported modules.", .{sym})?;
    let help = OwnedBytes.init(az.alloc);
    let sug = OwnedBytes.init(az.alloc);
    if (mod_path := findStandardBuiltinImport(sym)) {
        help.appendFmt("'{s}' is a standard library symbol in '{s}'.", .{ sym, mod_path })?;
        sug.appendFmt("import {{ {s} }} from \"{s}\";", .{ sym, mod_path })?;
    } else {
        let known = ManagedVec<[]const u8>.init(az.alloc);
        az.collectKnownSymbols(&known)?;
        if (closest := findClosestMatch(az.alloc, sym, known.asSlice(), 3)?) {
            help.appendFmt("a symbol with a similar name '{s}' exists in scope.", .{closest})?;
            sug.appendFmt("did you mean '{s}'?", .{closest})?;
        } else {
            help.appendSlice("declare the identifier before use with 'let' / 'const' or import it from a module.")?;
            sug.appendFmt("let {s} = ...;", .{sym})?;
        }
    }
    * = az.emitDiag("E0206", msg.asSlice(), span, cause.asSlice(), help.asSlice(), sug.asSlice())?;
}

pub fn emitTypeMismatch(az: *Analyzer, expected: SemaTypeId, found: SemaTypeId, span: Span): RaiiColError!void {
    let exp_s = OwnedBytes.init(az.alloc);
    az.ty_pool.formatType(expected, &exp_s)?;
    let fnd_s = OwnedBytes.init(az.alloc);
    az.ty_pool.formatType(found, &fnd_s)?;
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("type mismatch: expected '{s}', found '{s}'", .{ exp_s.asSlice(), fnd_s.asSlice() })?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("expression has type '{s}', but the target requires '{s}'.", .{ fnd_s.asSlice(), exp_s.asSlice() })?;
    let help = OwnedBytes.init(az.alloc);
    let sug = OwnedBytes.init(az.alloc);
    switch (az.ty_pool.get(found)) {
        .Optional => |inner| {
            if (inner == expected) {
                help.appendSlice("the value is an Optional ('T?'). It may be null.")?;
                sug.appendSlice("unwrap the optional using '?? <default_value>' or Walrus binding 'if (v := opt) { ... }'")?;
            } else if (inner == TY_UNKNOWN || inner == TY_ANY) {
                help.appendFmt("'null' cannot be assigned to non-optional type '{s}'.", .{exp_s.asSlice()})?;
                sug.appendFmt("change the type annotation to '{s}?' to allow null", .{exp_s.asSlice()})?;
            } else {
                help.appendSlice("types must match exactly in CP's strong static type system.")?;
                sug.appendFmt("ensure the expression evaluates to '{s}'", .{exp_s.asSlice()})?;
            }
        },
        .ErrorUnion => |inner| {
            if (az.ty_pool.get(expected) == .Object) {
                help.appendSlice("cannot destructure an Error Union directly; unwrap it first.")?;
                sug.appendSlice("propagate the error using '?' (e.g. 'const { ... } = expr?;') or handle it using 'catch'")?;
            } else if (inner == expected) {
                help.appendSlice("the value is an Error Union ('T ! Error'). It may contain an error.")?;
                sug.appendSlice("propagate the error using '?' (e.g. 'expr ?') or handle it using 'catch'")?;
            } else {
                help.appendSlice("types must match exactly in CP's strong static type system.")?;
                sug.appendFmt("ensure the expression evaluates to '{s}'", .{exp_s.asSlice()})?;
            }
        },
        else => {
            if (expected == TY_USIZE && found == TY_I32) {
                help.appendSlice("CP requires explicit numeric conversions between signed and unsigned types.")?;
                sug.appendSlice("convert explicitly using 'usize(val)'")?;
            } else {
                help.appendSlice("types must match exactly in CP's strong static type system.")?;
                sug.appendFmt("ensure the expression evaluates to '{s}'", .{exp_s.asSlice()})?;
            }
        },
    }
    * = az.emitDiag("E0207", msg.asSlice(), span, cause.asSlice(), help.asSlice(), sug.asSlice())?;
}

pub fn emitCannotMutateReadOnly(az: *Analyzer, name: []const u8, span: Span): RaiiColError!void {
    const is_recv = std.mem.eql(u8, name, "_") || std.mem.eql(u8, name, "this") || std.mem.eql(u8, name, "self");
    if (is_recv) {
        * = az.emitDiag(
            "E0130",
            "cannot perform mutable operation in a read-only method",
            span,
            "method receiver is read-only by default in CP.",
            "methods that modify instance fields must declare a mutable receiver parameter '*_'.",
            "add '*_' as the first parameter of the method: fn method(*_) { ... }",
        )?;
    } else {
        let msg = OwnedBytes.init(az.alloc);
        msg.appendFmt("cannot mutate read-only borrow '{s}'", .{name})?;
        let cause = OwnedBytes.init(az.alloc);
        cause.appendFmt("parameter '{s}' is a read-only borrow (immutable by default in CP).", .{name})?;
        let sug = OwnedBytes.init(az.alloc);
        sug.appendFmt("parameter '{s}' is a read-only borrow. Add '*' to declare it as mutable: '{s}: *<Type>'", .{ name, name })?;
        * = az.emitDiag("E0201", msg.asSlice(), span, cause.asSlice(), "in CP, function parameters are read-only by default. Use '*_' for mutable method receivers or 'v: *T' for mutable parameters.", sug.asSlice())?;
    }
}

pub fn emitParameterReassignment(az: *Analyzer, name: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("cannot reassign to read-only parameter '{s}'", .{name})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("function parameter '{s}' is a read-only borrow (immutable by default in CP).", .{name})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("declare mutable borrow '{s}: *<Type>' or copy locally 'let {s}_local = {s};'", .{ name, name, name })?;
    * = az.emitDiag("E0133", msg.asSlice(), span, cause.asSlice(), "in CP, function parameters are immutable by default.", sug.asSlice())?;
}

pub fn emitMutableBorrowConflict(az: *Analyzer, name: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("cannot borrow '{s}' as mutable because it is already borrowed as immutable", .{name})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("variable '{s}' is already borrowed as immutable in the current scope.", .{name})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("ensure immutable borrows of '{s}' end before taking a mutable borrow, or clone the value.", .{name})?;
    * = az.emitDiag("E0202", msg.asSlice(), span, cause.asSlice(), "CP enforces aliasing XOR mutability at compile time (single writer OR multiple readers).", sug.asSlice())?;
}

pub fn emitUseOfMovedValue(az: *Analyzer, name: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("use of moved value '{s}'", .{name})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("value of '{s}' was moved and its ownership was transferred.", .{name})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("omit 'move'/'own' if you only need read-only access to '{s}', or use '*{s}' for mutable borrow", .{ name, name })?;
    * = az.emitDiag("E0203", msg.asSlice(), span, cause.asSlice(), "variables moved via 'move' or 'own' transfer ownership and cannot be accessed afterwards.", sug.asSlice())?;
}

pub fn emitConstAssignment(az: *Analyzer, name: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("cannot assign to const variable '{s}'", .{name})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("variable '{s}' is declared with 'const' and cannot be reassigned.", .{name})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("change 'const {s}' to 'let {s}' to allow reassignment", .{ name, name })?;
    * = az.emitDiag("E0204", msg.asSlice(), span, cause.asSlice(), "variables declared with 'const' are immutable bindings.", sug.asSlice())?;
}

pub fn emitAwaitOutsideAsync(az: *Analyzer, span: Span): RaiiColError!void {
    * = az.emitDiag(
        "E0205",
        "'await' can only be used in async functions",
        span,
        "'await' pauses execution and requires state-machine CPS transformation.",
        "in CP, 'await' can only be used inside functions marked with 'async fn'.",
        "declare the enclosing function as async: 'async fn ...'",
    )?;
}

pub fn emitReservedIdent(az: *Analyzer, name: []const u8, span: Span, is_catch_err: bool): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    let cause = OwnedBytes.init(az.alloc);
    let sug = OwnedBytes.init(az.alloc);
    if (is_catch_err) {
        msg.appendFmt("reserved identifier '{s}' used as catch payload", .{name})?;
        cause.appendFmt("'{s}' is a reserved identifier in CP/Zig.", .{name})?;
        * = az.emitDiag("E0134", msg.asSlice(), span, cause.asSlice(), "error catch payload should use 'e' or a descriptive non-reserved identifier.", "replace 'err' with 'e'")?;
    } else {
        msg.appendFmt("reserved keyword '{s}' used as identifier", .{name})?;
        cause.appendFmt("'{s}' is a reserved language keyword in CP/Zig.", .{name})?;
        sug.appendFmt("replace with @\"{s}\"", .{name})?;
        * = az.emitDiag("E0134", msg.asSlice(), span, cause.asSlice(), "escape the identifier with @\"...\" or rename it.", sug.asSlice())?;
    }
}

pub fn emitDuplicateVarDecl(az: *Analyzer, name: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("cannot redeclare variable '{s}'", .{name})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("identifier '{s}' is already bound in the current block scope.", .{name})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("remove 'let' to reassign to '{s}', or rename the new variable", .{name})?;
    * = az.emitDiag("E0214", msg.asSlice(), span, cause.asSlice(), "block-scoped variables cannot be redeclared with 'let' in the same scope.", sug.asSlice())?;
}

pub fn emitMultipleRestInPattern(az: *Analyzer, span: Span): RaiiColError!void {
    * = az.emitDiag(
        "E0215",
        "destructuring pattern cannot contain multiple '...' rest elements",
        span,
        "a pattern can only have at most one rest element '...' to avoid ambiguity in slice length.",
        "ensure only one rest element exists in array or object pattern.",
        "remove additional '...' rest elements from the pattern",
    )?;
}

pub fn emitTraitBoundNotSatisfied(
    az: *Analyzer,
    type_name: []const u8,
    trait_name: []const u8,
    missing_method: ([]const u8)?,
    span: Span,
): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("type '{s}' does not satisfy trait bound '{s}'", .{ type_name, trait_name })?;
    let cause = OwnedBytes.init(az.alloc);
    let help = OwnedBytes.init(az.alloc);
    let sug = OwnedBytes.init(az.alloc);
    if (method := missing_method) {
        cause.appendFmt("type '{s}' is missing required method '{s}' from trait '{s}'.", .{ type_name, method, trait_name })?;
        help.appendFmt("trait '{s}' requires method '{s}'. Ensure '{s}' implements it.", .{ trait_name, method, type_name })?;
        sug.appendFmt("implement method '{s}' on '{s}':\n  fn {s}(...): void {{ ... }}", .{ method, type_name, method })?;
    } else {
        cause.appendFmt("type '{s}' does not satisfy trait bound '{s}'.", .{ type_name, trait_name })?;
        help.appendFmt("generic parameter requires a type satisfying trait '{s}'.", .{trait_name})?;
        sug.appendFmt("pass an argument whose type satisfies trait '{s}'.", .{trait_name})?;
    }
    * = az.emitDiag("E0301", msg.asSlice(), span, cause.asSlice(), help.asSlice(), sug.asSlice())?;
}

pub fn emitManualHeapAllocation(az: *Analyzer, receiver: []const u8, method: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("manual heap allocation/free is forbidden in safe CP: '{s}.{s}()'", .{ receiver, method })?;
    * = az.emitDiag(
        "E0230",
        msg.asSlice(),
        span,
        "manual alloc/free + errdefer is prone to memory leaks and OOM double-free.",
        "use CP RAII containers (OwnedBytes, OwnedStr, ManagedVec<T>, CpVec<T>, Map, Set), structs with ~init()/~errinit(), or @arena.",
        "replace manual memory management with a RAII container, or isolate low-level allocator internals inside 'unsafe { ... }'.",
    )?;
}

pub fn emitUnmanagedZigContainer(az: *Analyzer, container: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("unmanaged Zig container '{s}' is forbidden in safe CP", .{container})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("'{s}' requires manual allocator threading and deinit(), bypassing CP automatic RAII cleanup.", .{container})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("replace '{s}' with ManagedVec<T> / CpVec<T> / Map / Set, or isolate low-level container internals inside 'unsafe {{ ... }}'.", .{container})?;
    * = az.emitDiag("E0231", msg.asSlice(), span, cause.asSlice(), "use CP RAII containers instead: ManagedVec<T> / CpVec<T> (for dynamic arrays), Map<K, V> (for hash maps), or Set<T> (for sets).", sug.asSlice())?;
}

pub fn emitMetaError(az: *Analyzer, msg: []const u8, span: Span, help: []const u8): RaiiColError!void {
    * = az.emitDiag("E0290", msg, span, msg, help, "")?;
}
