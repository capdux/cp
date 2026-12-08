// packages/chumsky/src/recursive.cp — Direct & Indirect recursive grammar support (chumsky::recursive)
// Faithful port of chumsky@0.14.2 src/recursive.rs: Recursive, Direct, Indirect, recursive().

const std = @import("std");
import { ParserEngine, ParserNode, Parser } from "./parser_core.cp";

/// Mode of recursion (mirrors `chumsky::recursive::{Direct, Indirect}`).
pub enum RecursiveMode {
    /// Direct in-engine slot indirection (zero extra indirection overhead).
    Direct,
    /// Indirect boxed/memo-friendly recursive reference.
    Indirect,
}

/// Recursive parser handle allowing cyclic grammar definitions (`chumsky::recursive::Recursive`).
/// Create via `Recursive.declare(engine, name)`, reference via `rec.asParser()`,
/// and tie the knot with `rec.define(body)`.
pub struct Recursive {
    engine: *ParserEngine!,
    slot: usize,
    node_id: usize,
    mode: RecursiveMode = .Direct,
    name: string = "recursive",
    defined: bool = false,

    /// Declare an initially-undefined recursive parser slot.
    static fn declare(engine: *ParserEngine, label: string): Recursive! {
        return Recursive.declareWithMode(engine, label, .Direct);
    }

    /// Declare an initially-undefined recursive parser slot with explicit `RecursiveMode`.
    static fn declareWithMode(engine: *ParserEngine, label: string, mode: RecursiveMode): Recursive! {
        const slot = try engine.allocRecursiveSlot();
        const nid = try engine.addNode(ParserNode{
            kind: .RecursiveRef,
            name: label,
            recursive_slot: slot,
        });
        return Recursive{
            engine: unsafe { engine as *ParserEngine! },
            slot: slot,
            node_id: nid,
            mode: mode,
            name: label,
            defined: false,
        };
    }

    /// Return a `Parser` handle referencing this recursive rule (can be used inside its own body).
    fn asParser(): Parser {
        return Parser.init(_.engine, _.node_id);
    }

    /// Return a memoised `Parser` handle referencing this recursive rule (useful for Packrat parsing).
    fn asMemoisedParser(): Parser! {
        const p = Parser.init(_.engine, _.node_id);
        return p.memoised();
    }

    /// Bind the recursive slot to its concrete body parser (mirrors `Recursive::define`).
    fn define(*_, body: Parser) {
        unsafe {
            _.engine.defineRecursiveSlot(_.slot, body.id);
        }
        _.defined = true;
    }

    fn isDefined(): bool {
        return _.defined;
    }

    fn getSlot(): usize {
        return _.slot;
    }

    fn getMode(): RecursiveMode {
        return _.mode;
    }

    fn getName(): string {
        return _.name;
    }
}

/// Callback type for `recursive(engine, name, builder)` closure-style grammar construction.
pub type RecursiveBuilderFn = fn (*ParserEngine, Parser) Parser ! anyerror;

/// Construct a recursive parser using a builder callback (mirrors `chumsky::recursive::recursive`).
pub fn recursive(engine: *ParserEngine, label: string, builder: RecursiveBuilderFn): Parser! {
    let rec = try Recursive.declare(engine, label);
    const self_ref = rec.asParser();
    const body = try builder(engine, self_ref);
    rec.define(body);
    return rec.asParser();
}

/// Construct a direct-mode recursive parser.
pub fn recursiveDirect(engine: *ParserEngine, label: string, builder: RecursiveBuilderFn): Parser! {
    let rec = try Recursive.declareWithMode(engine, label, .Direct);
    const self_ref = rec.asParser();
    const body = try builder(engine, self_ref);
    rec.define(body);
    return rec.asParser();
}

/// Construct an indirect-mode recursive parser wrapped in `boxed()`.
pub fn recursiveIndirect(engine: *ParserEngine, label: string, builder: RecursiveBuilderFn): Parser! {
    let rec = try Recursive.declareWithMode(engine, label, .Indirect);
    const self_ref = rec.asParser();
    const raw_body = try builder(engine, self_ref);
    const body = try raw_body.boxed();
    rec.define(body);
    return rec.asParser();
}

/// Helper managing mutually recursive grammar rules (e.g. `expr` <-> `stmt` <-> `block`).
pub struct MutualRecursiveGroup {
    rules: std.ArrayListUnmanaged(Recursive) = .empty,

    static fn init(): MutualRecursiveGroup {
        return MutualRecursiveGroup{ rules: .empty };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.rules.deinit(alloc);
    }

    fn declareRule(*_, alloc: std.mem.Allocator, engine: *ParserEngine, label: string): usize! {
        const idx = _.rules.items.len;
        const r = try Recursive.declare(engine, label);
        try _.rules.append(alloc, r);
        return idx;
    }

    fn refOf(idx: usize): Parser {
        return _.rules.items[idx].asParser();
    }

    fn defineRule(*_, idx: usize, body: Parser) {
        _.rules.items[idx].define(body);
    }

    fn allDefined(): bool {
        let i: usize = 0;
        while (i < _.rules.items.len) : (i += 1) {
            if (!_.rules.items[i].isDefined()) return false;
        }
        return true;
    }

    fn len(): usize {
        return _.rules.items.len;
    }
}
