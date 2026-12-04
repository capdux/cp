// Source: crates.io/tinytemplate (https://github.com/bheisler/TinyTemplate)
// Bytecode interpreter and `TinyTemplate` registry (1:1 parity with `template.rs` & `lib.rs`).

import { bytesEq } from "cap:bin";
import {
    TinyError,
    TinyErrorKind,
    makeGenericError,
    makeFormatError,
    lookupError,
    notIterableError,
    unknownTemplateError,
    unknownFormatterError,
    calledTemplateError,
    calledFormatterError,
} from "./error.cp";
import {
    PathStepKind,
    PathStep,
    LookupPath,
    InstructionKind,
    Instruction,
} from "./instruction.cp";
import {
    TinyValueKind,
    ValueStore,
    OutputWriter,
    BuiltinFormatterKind,
    BuiltinFormatter,
    VALUE_NULL_ID,
} from "./value.cp";
import {
    TemplateCompiler,
    MAX_INSTRUCTIONS,
} from "./compiler.cp";

/// Maximum depth of the runtime context stack during template evaluation.
pub const MAX_CONTEXT_STACK_DEPTH: usize = 32;
/// Maximum number of templates registered in a `TinyTemplate` registry.
pub const MAX_TEMPLATES: usize = 16;
/// Maximum number of named formatters registered in a `TinyTemplate` registry.
pub const MAX_FORMATTERS: usize = 16;
/// Maximum recursive `{{ call ... }}` nesting depth to guard against infinite recursion.
pub const MAX_CALL_DEPTH: usize = 8;

/// Kind of element on the bytecode VM's runtime context stack.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ContextElementKind {
    /// Root object context shadowing everything below it.
    Object,
    /// Named context (`{{ with path as name }}`) shadowing only `name`.
    Named,
    /// Iteration context (`{{ for name in array }}`) tracking index and length.
    Iteration,
}

/// A single frame on the runtime `RenderContext` stack.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct ContextElement {
    /// Element kind.
    pub kind: ContextElementKind = ContextElementKind.Object,
    /// Shadowed variable name (for `Named` and `Iteration`).
    pub name: []const u8 = "",
    /// Active `TinyValue` node ID (current element for `Iteration`, bound value for `Named`/`Object`).
    pub value_id: usize = 0,
    /// Array `TinyValue` node ID being iterated over (for `Iteration`).
    pub array_id: usize = 0,
    /// Current 0-based iteration index (`0xFFFFFFFF` before first `Iterate`).
    pub index: usize = 0,
    /// Total length of the array being iterated over.
    pub length: usize = 0,
}

/// Result of a context path lookup (either a `TinyValue` node ID or a `TinyError`).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
struct LookupResult {
    value_id: usize = 0,
    err: TinyError = TinyError{},
}

/// Result of querying the innermost loop's `(index, length)`.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
struct LoopIndexResult {
    index: usize = 0,
    length: usize = 0,
    err: TinyError = TinyError{},
}

/// Runtime context stack used by the TinyTemplate bytecode interpreter.
/// Mirrors `tinytemplate::template::RenderContext`.
@[Copy, Clone, Debug]
pub struct RenderContext {
    /// Original template source string for error line/column lookup.
    pub original_text: []const u8 = "",
    /// Stack of active context layers.
    pub stack: [32]ContextElement = undefined,
    /// Current stack depth.
    pub depth: usize = 0,

    /// Initializes a `RenderContext` with a root `Object` layer pointing to `root_id`.
    pub static fn init(original_text: []const u8, root_id: usize): RenderContext {
        let ctx = RenderContext{
            original_text: original_text,
            stack: undefined,
            depth: 1,
        };
        ctx.stack[0] = ContextElement{
            kind: ContextElementKind.Object,
            name: "",
            value_id: root_id,
            array_id: 0,
            index: 0,
            length: 0,
        };
        return ctx;
    }

    /// Pushes a `ContextElement` onto the stack. Returns false if `MAX_CONTEXT_STACK_DEPTH` is exceeded.
    pub fn push(*_, elem: ContextElement): bool {
        if (_.depth >= MAX_CONTEXT_STACK_DEPTH) {
            return false;
        }
        _.stack[_.depth] = elem;
        _.depth += 1;
        return true;
    }

    /// Pops the topmost `ContextElement` from the stack.
    pub fn pop(*_) {
        if (_.depth > 0) {
            _.depth -= 1;
        }
    }

    /// Looks up a `LookupPath` through the context stack from top to bottom.
    pub fn lookup(store: *const ValueStore, path: []const PathStep): LookupResult {
        if (path.len == 0) {
            return LookupResult{
                value_id: VALUE_NULL_ID,
                err: makeGenericError("Attempted lookup with an empty path."),
            };
        }
        let i = _.depth;
        while (i > 0) {
            i -= 1;
            const layer = _.stack[i];
            if (layer.kind == ContextElementKind.Object) {
                return _.lookupIn(store, path, layer.value_id);
            }
            if (bytesEq(layer.name, path[0].text)) {
                return _.lookupIn(store, path[1..path.len], layer.value_id);
            }
        }
        return LookupResult{
            value_id: VALUE_NULL_ID,
            err: makeGenericError("Attempted to do a lookup with an empty context stack."),
        };
    }

    /// Looks up `path` starting from `object_id` in `store`.
    /// Numeric steps try array indexing first, then fall back to object string-key lookup.
    pub fn lookupIn(
        store: *const ValueStore,
        path: []const PathStep,
        object_id: usize,
    ): LookupResult {
        let current_id = object_id;
        let i: usize = 0;
        while (i < path.len) : (i += 1) {
            const step = path[i];
            if (step.kind == PathStepKind.Index) {
                const arr_next = store.getArrayIndex(current_id, step.index);
                if (arr_next != null) {
                    current_id = arr_next.?;
                    continue;
                }
            }
            const field_next = store.getField(current_id, step.text);
            if (field_next != null) {
                current_id = field_next.?;
            } else {
                return LookupResult{
                    value_id: VALUE_NULL_ID,
                    err: lookupError(_.original_text, step.source_offset),
                };
            }
        }
        return LookupResult{
            value_id: current_id,
            err: TinyError{},
        };
    }

    /// Returns `(index, length)` for the innermost `Iteration` layer on the stack.
    pub fn lookupIndex(): LoopIndexResult {
        let i = _.depth;
        while (i > 0) {
            i -= 1;
            if (_.stack[i].kind == ContextElementKind.Iteration) {
                return LoopIndexResult{
                    index: _.stack[i].index,
                    length: _.stack[i].length,
                    err: TinyError{},
                };
            }
        }
        return LoopIndexResult{
            index: 0,
            length: 0,
            err: makeGenericError("Used @index outside of a foreach block."),
        };
    }

    /// Returns the root `Object` value node ID from layer 0 of the stack.
    pub fn lookupRoot(): LookupResult {
        if (_.depth == 0 || _.stack[0].kind != ContextElementKind.Object) {
            return LookupResult{
                value_id: VALUE_NULL_ID,
                err: makeGenericError("Expected Object value at root of context stack."),
            };
        }
        return LookupResult{
            value_id: _.stack[0].value_id,
            err: TinyError{},
        };
    }
}

/// Named formatter entry stored in `TinyTemplate`.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct FormatterEntry {
    /// Registered formatter name (e.g. `"unescaped"`, `"upper"`, `"lower"`).
    pub name: []const u8 = "",
    /// Formatter behavior kind.
    pub formatter: BuiltinFormatter = BuiltinFormatter{},
}

/// A compiled TinyTemplate bytecode program (`tinytemplate::template::Template` parity).
@[Copy, Clone, Debug]
pub struct CompiledTemplate {
    /// Registered template name.
    pub name: []const u8 = "",
    /// Original template source string.
    pub original_text: []const u8 = "",
    /// Compiled bytecode instruction array.
    pub instructions: [256]Instruction = undefined,
    /// Number of valid instructions in `instructions[0..instruction_len]`.
    pub instruction_len: usize = 0,

    /// Compiles `text` into a `CompiledTemplate`, returning an error in `out_err` if parsing fails.
    pub static fn compile(name: []const u8, text: []const u8, out_err: *TinyError): CompiledTemplate {
        let compiler = TemplateCompiler.new(text);
        const res = compiler.compile();
        out_err.* = res.err;
        return CompiledTemplate{
            name: name,
            original_text: text,
            instructions: res.instructions,
            instruction_len: res.instruction_len,
        };
    }
}

/// Trait for constructing a default `TinyTemplate` registry (`core::default::Default` parity).
pub trait DefaultTemplateRegistry {
    /// Creates a default `TinyTemplate` registry with built-in `"unescaped"` formatter.
    pub static fn defaultRegistry(): Self;
}

/// The main TinyTemplate registry holding compiled templates and named value formatters.
/// Mirrors `tinytemplate::TinyTemplate`.
@[Copy, Clone, Debug]
pub struct TinyTemplate {
    /// Registered compiled templates.
    pub templates: [16]CompiledTemplate = undefined,
    /// Number of registered templates.
    pub template_count: usize = 0,
    /// Registered named formatters.
    pub formatters: [16]FormatterEntry = undefined,
    /// Number of registered formatters.
    pub formatter_count: usize = 0,
    /// Default value formatter applied to `{ path }` expressions without a `| formatter`.
    pub default_formatter: BuiltinFormatter = BuiltinFormatter{},

    /// Creates a new `TinyTemplate` registry with `"unescaped"` pre-registered.
    pub static fn new(): TinyTemplate {
        let tt = TinyTemplate{
            templates: undefined,
            template_count: 0,
            formatters: undefined,
            formatter_count: 0,
            default_formatter: BuiltinFormatter{ kind: BuiltinFormatterKind.Escaped },
        };
        * = tt.add_formatter("unescaped", BuiltinFormatterKind.Unescaped);
        return tt;
    }

    /// Parses, compiles, and registers `text` under `name`.
    /// Returns `TinyError{}` (`kind == None`) on success, or a parse/capacity error.
    pub fn add_template(*_, name: []const u8, text: []const u8): TinyError {
        let compile_err = TinyError{};
        const compiled = CompiledTemplate.compile(name, text, &compile_err);
        if (compile_err.isErr()) {
            return compile_err;
        }
        let i: usize = 0;
        while (i < _.template_count) : (i += 1) {
            if (bytesEq(_.templates[i].name, name)) {
                _.templates[i] = compiled;
                return TinyError{};
            }
        }
        if (_.template_count >= MAX_TEMPLATES) {
            return makeGenericError("Template registry is full.");
        }
        _.templates[_.template_count] = compiled;
        _.template_count += 1;
        return TinyError{};
    }

    /// Changes the default value formatter from `Escaped` to `kind`.
    pub fn set_default_formatter(*_, kind: BuiltinFormatterKind) {
        _.default_formatter = BuiltinFormatter{ kind: kind };
    }

    /// Registers a named value formatter (`kind`) under `name`.
    pub fn add_formatter(*_, name: []const u8, kind: BuiltinFormatterKind): bool {
        let i: usize = 0;
        while (i < _.formatter_count) : (i += 1) {
            if (bytesEq(_.formatters[i].name, name)) {
                _.formatters[i].formatter = BuiltinFormatter{ kind: kind };
                return true;
            }
        }
        if (_.formatter_count >= MAX_FORMATTERS) {
            return false;
        }
        _.formatters[_.formatter_count] = FormatterEntry{
            name: name,
            formatter: BuiltinFormatter{ kind: kind },
        };
        _.formatter_count += 1;
        return true;
    }

    /// Returns true if a template named `name` is registered.
    pub fn has_template(name: []const u8): bool {
        return _.findTemplateIndex(name) != null;
    }

    /// Returns the number of registered templates.
    pub fn template_count_len(): usize {
        return _.template_count;
    }

    fn findTemplateIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.template_count) : (i += 1) {
            if (bytesEq(_.templates[i].name, name)) {
                return i;
            }
        }
        return null;
    }

    fn findFormatter(name: []const u8): BuiltinFormatter? {
        let i: usize = 0;
        while (i < _.formatter_count) : (i += 1) {
            if (bytesEq(_.formatters[i].name, name)) {
                return _.formatters[i].formatter;
            }
        }
        return null;
    }

    /// Renders the registered template named `template_name` using `root_id` in `store`
    /// into `out`. Writes the number of output bytes to `written_len`.
    pub fn render_value(
        template_name: []const u8,
        store: *const ValueStore,
        root_id: usize,
        out: []u8,
        written_len: *usize,
    ): TinyError {
        written_len.* = 0;
        const idx_opt = _.findTemplateIndex(template_name);
        if (idx_opt == null) {
            return makeGenericError("Unknown template.");
        }
        let writer = OutputWriter.init(out);
        const err = _.executeTemplate(idx_opt.?, store, root_id, &writer, 0);
        written_len.* = writer.pos;
        return err;
    }

    /// Executes bytecode template `tpl_idx` against `store`/`root_id`, appending into `output`.
    fn executeTemplate(
        tpl_idx: usize,
        store: *const ValueStore,
        root_id: usize,
        output: *OutputWriter,
        call_depth: usize,
    ): TinyError {
        if (call_depth >= MAX_CALL_DEPTH) {
            return makeGenericError("Maximum sub-template call depth exceeded.");
        }
        const tpl = _.templates[tpl_idx];
        let pc: usize = 0;
        let render_ctx = RenderContext.init(tpl.original_text, root_id);

        while (pc < tpl.instruction_len) {
            const instr = tpl.instructions[pc];

            if (instr.kind == InstructionKind.Literal) {
                if (!output.pushStr(instr.text)) {
                    return makeFormatError("Output buffer too small");
                }
                pc += 1;
                continue;
            }

            if (instr.kind == InstructionKind.Value) {
                const path_slice = instr.path.asSlice();
                if (path_slice.len == 0) {
                    return makeGenericError("Empty path in Value instruction.");
                }
                const first_text = path_slice[0].text;
                if (first_text.len > 0 && first_text[0] == ('@' as u8)) {
                    if (bytesEq(first_text, "@index")) {
                        const li = render_ctx.lookupIndex();
                        if (li.err.isErr()) return li.err;
                        if (!output.pushUsize(li.index)) {
                            return makeFormatError("Output buffer too small");
                        }
                    } else if (bytesEq(first_text, "@first")) {
                        const li = render_ctx.lookupIndex();
                        if (li.err.isErr()) return li.err;
                        const s: []const u8 = if (li.index == 0) "true" else "false";
                        if (!output.pushStr(s)) {
                            return makeFormatError("Output buffer too small");
                        }
                    } else if (bytesEq(first_text, "@last")) {
                        const li = render_ctx.lookupIndex();
                        if (li.err.isErr()) return li.err;
                        const s: []const u8 = if (li.length > 0 && li.index + 1 == li.length) "true" else "false";
                        if (!output.pushStr(s)) {
                            return makeFormatError("Output buffer too small");
                        }
                    } else if (bytesEq(first_text, "@root")) {
                        const root_res = render_ctx.lookupRoot();
                        if (root_res.err.isErr()) return root_res.err;
                        const fmt_err = _.default_formatter.applyFormat(store.getNode(root_res.value_id), output);
                        if (fmt_err.isErr()) return fmt_err;
                    } else {
                        return makeGenericError("Unknown @-keyword.");
                    }
                } else {
                    const res = render_ctx.lookup(store, path_slice);
                    if (res.err.isErr()) return res.err;
                    const fmt_err = _.default_formatter.applyFormat(store.getNode(res.value_id), output);
                    if (fmt_err.isErr()) return fmt_err;
                }
                pc += 1;
                continue;
            }

            if (instr.kind == InstructionKind.FormattedValue) {
                const path_slice = instr.path.asSlice();
                const res = render_ctx.lookup(store, path_slice);
                if (res.err.isErr()) return res.err;
                const fmt_opt = _.findFormatter(instr.name);
                if (fmt_opt == null) {
                    return unknownFormatterError(tpl.original_text, instr.name_offset);
                }
                const formatter = fmt_opt.?;
                const fmt_err = formatter.applyFormat(store.getNode(res.value_id), output);
                if (fmt_err.isErr()) {
                    return calledFormatterError(tpl.original_text, instr.name, instr.name_offset, fmt_err);
                }
                pc += 1;
                continue;
            }

            if (instr.kind == InstructionKind.Branch) {
                const path_slice = instr.path.asSlice();
                if (path_slice.len == 0) {
                    return makeGenericError("Empty path in Branch instruction.");
                }
                const first_text = path_slice[0].text;
                let truthy = false;
                if (first_text.len > 0 && first_text[0] == ('@' as u8)) {
                    if (bytesEq(first_text, "@index")) {
                        const li = render_ctx.lookupIndex();
                        if (li.err.isErr()) return li.err;
                        truthy = li.index != 0;
                    } else if (bytesEq(first_text, "@first")) {
                        const li = render_ctx.lookupIndex();
                        if (li.err.isErr()) return li.err;
                        truthy = li.index == 0;
                    } else if (bytesEq(first_text, "@last")) {
                        const li = render_ctx.lookupIndex();
                        if (li.err.isErr()) return li.err;
                        truthy = li.length > 0 && li.index + 1 == li.length;
                    } else if (bytesEq(first_text, "@root")) {
                        const root_res = render_ctx.lookupRoot();
                        if (root_res.err.isErr()) return root_res.err;
                        truthy = store.isTruthy(root_res.value_id);
                    } else {
                        return makeGenericError("Unknown @-keyword in branch.");
                    }
                } else {
                    const res = render_ctx.lookup(store, path_slice);
                    if (res.err.isErr()) return res.err;
                    truthy = store.isTruthy(res.value_id);
                }

                if (instr.negate) {
                    truthy = !truthy;
                }
                if (truthy) {
                    pc = instr.target;
                } else {
                    pc += 1;
                }
                continue;
            }

            if (instr.kind == InstructionKind.PushNamedContext) {
                const res = render_ctx.lookup(store, instr.path.asSlice());
                if (res.err.isErr()) return res.err;
                if (!render_ctx.push(ContextElement{
                    kind: ContextElementKind.Named,
                    name: instr.name,
                    value_id: res.value_id,
                    array_id: 0,
                    index: 0,
                    length: 0,
                })) {
                    return makeGenericError("Render context stack overflow.");
                }
                pc += 1;
                continue;
            }

            if (instr.kind == InstructionKind.PushIterationContext) {
                const path_slice = instr.path.asSlice();
                if (path_slice.len == 0) {
                    return makeGenericError("Empty path in PushIterationContext.");
                }
                let arr_id: usize = VALUE_NULL_ID;
                const first_text = path_slice[0].text;
                if (bytesEq(first_text, "@root")) {
                    const root_res = render_ctx.lookupRoot();
                    if (root_res.err.isErr()) return root_res.err;
                    arr_id = root_res.value_id;
                } else if (first_text.len > 0 && first_text[0] == ('@' as u8)) {
                    return notIterableError(tpl.original_text, instr.path.lastOffset());
                } else {
                    const res = render_ctx.lookup(store, path_slice);
                    if (res.err.isErr()) return res.err;
                    arr_id = res.value_id;
                }
                const arr_node = store.getNode(arr_id);
                if (arr_node.kind != TinyValueKind.Array) {
                    return notIterableError(tpl.original_text, instr.path.lastOffset());
                }
                if (!render_ctx.push(ContextElement{
                    kind: ContextElementKind.Iteration,
                    name: instr.name,
                    value_id: VALUE_NULL_ID,
                    array_id: arr_id,
                    index: 0xFFFFFFFF,
                    length: store.arrayLen(arr_id),
                })) {
                    return makeGenericError("Render context stack overflow.");
                }
                pc += 1;
                continue;
            }

            if (instr.kind == InstructionKind.PopContext) {
                render_ctx.pop();
                pc += 1;
                continue;
            }

            if (instr.kind == InstructionKind.Goto) {
                pc = instr.target;
                continue;
            }

            if (instr.kind == InstructionKind.Iterate) {
                if (render_ctx.depth == 0
                    || render_ctx.stack[render_ctx.depth - 1].kind != ContextElementKind.Iteration)
                {
                    return makeGenericError("Malformed program: Iterate without Iteration context.");
                }
                const top_idx = render_ctx.depth - 1;
                const next_i: usize = if (render_ctx.stack[top_idx].index == 0xFFFFFFFF)
                    0
                else
                    render_ctx.stack[top_idx].index + 1;

                if (next_i < render_ctx.stack[top_idx].length) {
                    const item_opt = store.getArrayIndex(render_ctx.stack[top_idx].array_id, next_i);
                    render_ctx.stack[top_idx].index = next_i;
                    render_ctx.stack[top_idx].value_id = item_opt ?? VALUE_NULL_ID;
                    pc += 1;
                } else {
                    pc = instr.target;
                }
                continue;
            }

            if (instr.kind == InstructionKind.Call) {
                const res = render_ctx.lookup(store, instr.path.asSlice());
                if (res.err.isErr()) return res.err;
                const sub_idx_opt = _.findTemplateIndex(instr.name);
                if (sub_idx_opt == null) {
                    return unknownTemplateError(tpl.original_text, instr.name_offset);
                }
                const sub_err = _.executeTemplate(sub_idx_opt.?, store, res.value_id, output, call_depth + 1);
                if (sub_err.isErr()) {
                    return calledTemplateError(tpl.original_text, instr.name, instr.name_offset, sub_err);
                }
                pc += 1;
                continue;
            }

            pc += 1;
        }
        return TinyError{};
    }
}

impl DefaultTemplateRegistry for TinyTemplate {
    pub static fn defaultRegistry(): TinyTemplate {
        return TinyTemplate.new();
    }
}
