// packages/chumsky/src/label.cp — Labelled parsers, expected labels, and context propagation (chumsky::label)
// Faithful port of chumsky@0.14.2 src/label.rs.

const std = @import("std");
import { SimpleSpan } from "./span.cp";
import { Rich, RichPattern } from "./error.cp";

/// Controls how a labelled parser overrides debug/EBNF display information.
/// Mirrors `chumsky::label::DebugInfoOverride`.
pub enum DebugInfoOverride {
    /// Inherit the inner parser's debug display.
    None,
    /// Replace the inner parser's display with a custom label name.
    Name: string,
    /// Hide the inner parser details completely in EBNF output.
    Hidden,

    fn isHidden(): bool {
        return switch (_) {
            .Hidden => true,
            else => false,
        };
    }

    fn getName(): string? {
        return switch (_) {
            .Name s => s,
            else => null,
        };
    }
}

/// Configuration for how a label interacts with errors (expected vs context).
pub struct LabelConfig {
    label: RichPattern,
    is_context: bool = false,
    override_debug: DebugInfoOverride = .None,
    override_expected: bool = true,

    static fn expected(name: string): LabelConfig {
        return LabelConfig{
            label: RichPattern.label(name),
            is_context: false,
            override_debug: .Name(name),
            override_expected: true,
        };
    }

    static fn context(name: string): LabelConfig {
        return LabelConfig{
            label: RichPattern.label(name),
            is_context: true,
            override_debug: .Name(name),
            override_expected: false,
        };
    }

    static fn expectedAndContext(name: string): LabelConfig {
        return LabelConfig{
            label: RichPattern.label(name),
            is_context: true,
            override_debug: .Name(name),
            override_expected: true,
        };
    }

    static fn fromPattern(pat: RichPattern): LabelConfig {
        return LabelConfig{
            label: pat,
            is_context: false,
            override_debug: .None,
            override_expected: true,
        };
    }

    fn asContext(): LabelConfig {
        let copy = _.*;
        copy.is_context = true;
        return copy;
    }

    fn withHiddenDebug(): LabelConfig {
        let copy = _.*;
        copy.override_debug = .Hidden;
        return copy;
    }

    /// Apply this label configuration to a `Rich` error produced at `start_offset..end_offset`.
    fn applyToError(alloc: std.mem.Allocator, err_val: *Rich, parser_span: SimpleSpan)! {
        if (_.override_expected && err_val.span.start == parser_span.start) {
            try err_val.labelWith(alloc, _.label);
        }
        if (_.is_context) {
            try err_val.pushContext(alloc, _.label, parser_span);
        }
    }
}

/// Active frame on the label stack during parser execution.
pub struct LabelFrame {
    config: LabelConfig,
    start_offset: usize,
    context_id: usize,

    static fn init(config: LabelConfig, start_offset: usize, context_id: usize): LabelFrame {
        return LabelFrame{
            config: config,
            start_offset: start_offset,
            context_id: context_id,
        };
    }

    fn makeSpan(end_offset: usize): SimpleSpan {
        return SimpleSpan.init(_.context_id, _.start_offset, end_offset);
    }
}

/// Dynamic stack tracking nested `labelled` / `as_context` scopes during parsing.
pub struct LabelStack {
    frames: std.ArrayListUnmanaged(LabelFrame) = .empty,

    static fn init(): LabelStack {
        return LabelStack{ frames: .empty };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.frames.deinit(alloc);
    }

    fn push(*_, alloc: std.mem.Allocator, config: LabelConfig, start_offset: usize, ctx_id: usize)! {
        try _.frames.append(alloc, LabelFrame.init(config, start_offset, ctx_id));
    }

    fn pop(*_): LabelFrame? {
        if (_.frames.items.len == 0) return null;
        return _.frames.pop();
    }

    fn depth(): usize {
        return _.frames.items.len;
    }

    fn isEmpty(): bool {
        return _.frames.items.len == 0;
    }

    fn top(): LabelFrame? {
        if (_.frames.items.len == 0) return null;
        return _.frames.items[_.frames.items.len - 1];
    }

    /// Apply all active context frames in the stack to `err_val`.
    fn decorateError(alloc: std.mem.Allocator, err_val: *Rich, current_offset: usize)! {
        let i: usize = _.frames.items.len;
        while (i > 0) {
            i -= 1;
            const frame = _.frames.items[i];
            const sp = frame.makeSpan(current_offset);
            if (frame.config.is_context) {
                try err_val.pushContext(alloc, frame.config.label, sp);
            }
        }
    }

    fn truncate(*_, saved_depth: usize) {
        if (saved_depth < _.frames.items.len) {
            _.frames.items.len = saved_depth;
        }
    }
}

/// Descriptor for a `Labelled` combinator node (mirrors `chumsky::label::Labelled<A, L>`).
pub struct LabelledSpec {
    inner_id: usize,
    config: LabelConfig,

    static fn init(inner_id: usize, label_name: string): LabelledSpec {
        return LabelledSpec{
            inner_id: inner_id,
            config: LabelConfig.expected(label_name),
        };
    }

    static fn withConfig(inner_id: usize, cfg: LabelConfig): LabelledSpec {
        return LabelledSpec{
            inner_id: inner_id,
            config: cfg,
        };
    }

    fn asContext(): LabelledSpec {
        return LabelledSpec{
            inner_id: _.inner_id,
            config: _.config.asContext(),
        };
    }
}

/// Trait mirror for `chumsky::label::LabelError`.
pub trait LabelError {
    fn labelWith(*_, alloc: std.mem.Allocator, label: RichPattern)!;
    fn pushContext(*_, alloc: std.mem.Allocator, label: RichPattern, span: SimpleSpan)!;
}
