// Source: crates.io/tinytemplate (https://github.com/bheisler/TinyTemplate)
// Bytecode instructions and lookup path representation (1:1 parity with `instruction.rs`).
//
// TinyTemplate implements a simple bytecode interpreter for its template engine.
// Instructions borrow slices directly from the original template source string so
// literals and path steps incur zero heap allocations during compilation and rendering.

import { writeStr } from "cap:fmt";

/// Maximum number of dotted segments in a single lookup path (e.g. `a.b.0.c`).
pub const MAX_PATH_STEPS: usize = 16;

/// Kind of a single lookup path segment (`PathStep::Name` vs `PathStep::Index`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PathStepKind {
    /// Named object field lookup (or `@`-prefixed special keyword).
    Name,
    /// Parsed non-negative integer index with fallback to string key lookup on objects.
    Index,
}

/// A single step in a dotted context lookup path (`tinytemplate::instruction::PathStep` parity).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct PathStep {
    /// Whether this step is a plain field name or a parsed numeric array index.
    pub kind: PathStepKind = PathStepKind.Name,
    /// Original slice from the template source text.
    pub text: []const u8 = "",
    /// Parsed numeric index when `kind == PathStepKind.Index`.
    pub index: usize = 0,
    /// Byte offset of `text` within the original template source for error reporting.
    pub source_offset: usize = 0,

    /// Creates a `PathStepKind.Name` step.
    pub static fn name(text: []const u8, source_offset: usize): PathStep {
        return PathStep{
            kind: PathStepKind.Name,
            text: text,
            index: 0,
            source_offset: source_offset,
        };
    }

    /// Creates a `PathStepKind.Index` step.
    pub static fn indexed(text: []const u8, index: usize, source_offset: usize): PathStep {
        return PathStep{
            kind: PathStepKind.Index,
            text: text,
            index: index,
            source_offset: source_offset,
        };
    }
}

/// Trait providing `Deref<Target = str>` parity for `PathStep`.
pub trait PathStepDeref {
    /// Returns the underlying string slice of this path step.
    pub fn asStr(): []const u8;
}

impl PathStepDeref for PathStep {
    pub fn asStr(): []const u8 {
        return _.text;
    }
}

/// Inline sequence of named/indexed steps used for looking up values in a context.
/// Mirrors `tinytemplate::instruction::Path`.
@[Copy, Clone, Debug]
pub struct LookupPath {
    /// Inline array of path segments.
    pub steps: [16]PathStep = undefined,
    /// Number of valid segments in `steps[0..len]`.
    pub len: usize = 0,

    /// Creates an empty `LookupPath`.
    pub static fn empty(): LookupPath {
        return LookupPath{
            steps: undefined,
            len: 0,
        };
    }

    /// Appends a `PathStep` to this path. Returns false if `MAX_PATH_STEPS` is exceeded.
    pub fn push(*_, step: PathStep): bool {
        if (_.len >= MAX_PATH_STEPS) {
            return false;
        }
        _.steps[_.len] = step;
        _.len += 1;
        return true;
    }

    /// Returns the active slice of path steps.
    pub fn asSlice(): []const PathStep {
        return _.steps[0.._.len];
    }

    /// Returns the source byte offset of the last step in the path (or 0 if empty).
    pub fn lastOffset(): usize {
        if (_.len == 0) {
            return 0;
        }
        return _.steps[_.len - 1].source_offset;
    }
}

/// Converts a `LookupPath` back into a dotted string in `out` (e.g. `"foo.0.bar"`).
/// Returns the number of bytes written.
pub fn pathToStr(path: []const PathStep, out: []u8): usize {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        if (i > 0) {
            if (pos >= out.len) {
                return pos;
            }
            out[pos] = '.' as u8;
            pos += 1;
        }
        const seg = path[i].text;
        const avail = out.len - pos;
        const to_copy = if (seg.len <= avail) seg.len else avail;
        pos = writeStr(seg[0..to_copy], out, pos);
    }
    return pos;
}

/// Discriminant for TinyTemplate bytecode instructions.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum InstructionKind {
    /// Emit a literal string slice into the output buffer.
    Literal,
    /// Look up the value for `path` and render it using the default formatter.
    Value,
    /// Look up the value for `path` and pass it to the named formatter `name`.
    FormattedValue,
    /// Look up `path` and jump to `target` if truthy (`flag == false`) or falsy (`flag == true`).
    Branch,
    /// Push a named context on the stack shadowing `name` with the value at `path`.
    PushNamedContext,
    /// Push an iteration context shadowing `name` with elements of the array at `path`.
    PushIterationContext,
    /// Pop the topmost context element off the stack.
    PopContext,
    /// Advance the topmost iterator by one; jump to `target` if exhausted.
    Iterate,
    /// Unconditionally jump to instruction index `target`.
    Goto,
    /// Look up template `name` and render it with the value at `path` as its root context.
    Call,
}

/// A single compiled bytecode instruction (`tinytemplate::instruction::Instruction` parity).
@[Copy, Clone, Debug]
pub struct Instruction {
    /// Operation code for this instruction.
    pub kind: InstructionKind = InstructionKind.Literal,
    /// Literal text slice (for `Literal`).
    pub text: []const u8 = "",
    /// Lookup path (for `Value`, `FormattedValue`, `Branch`, `PushNamedContext`, `PushIterationContext`, `Call`).
    pub path: LookupPath = LookupPath{ steps: undefined, len: 0 },
    /// Formatter name, shadowed variable name, or called template name.
    pub name: []const u8 = "",
    /// Source byte offset of `name` for error reporting.
    pub name_offset: usize = 0,
    /// Negation flag for `Branch` (`true` for `if`, `false` for `if not`).
    pub negate: bool = false,
    /// Jump destination instruction index (for `Branch`, `Iterate`, `Goto`).
    pub target: usize = 0,

    /// Creates a `Literal` instruction.
    pub static fn literal(text: []const u8): Instruction {
        return Instruction{
            kind: InstructionKind.Literal,
            text: text,
            path: LookupPath.empty(),
            name: "",
            name_offset: 0,
            negate: false,
            target: 0,
        };
    }

    /// Creates a `Value` instruction.
    pub static fn value(path: LookupPath): Instruction {
        return Instruction{
            kind: InstructionKind.Value,
            text: "",
            path: path,
            name: "",
            name_offset: 0,
            negate: false,
            target: 0,
        };
    }

    /// Creates a `FormattedValue` instruction.
    pub static fn formattedValue(path: LookupPath, name: []const u8, name_offset: usize): Instruction {
        return Instruction{
            kind: InstructionKind.FormattedValue,
            text: "",
            path: path,
            name: name,
            name_offset: name_offset,
            negate: false,
            target: 0,
        };
    }

    /// Creates a `Branch` instruction.
    pub static fn branch(path: LookupPath, negate: bool, target: usize): Instruction {
        return Instruction{
            kind: InstructionKind.Branch,
            text: "",
            path: path,
            name: "",
            name_offset: 0,
            negate: negate,
            target: target,
        };
    }

    /// Creates a `PushNamedContext` instruction.
    pub static fn pushNamedContext(path: LookupPath, name: []const u8, name_offset: usize): Instruction {
        return Instruction{
            kind: InstructionKind.PushNamedContext,
            text: "",
            path: path,
            name: name,
            name_offset: name_offset,
            negate: false,
            target: 0,
        };
    }

    /// Creates a `PushIterationContext` instruction.
    pub static fn pushIterationContext(path: LookupPath, name: []const u8, name_offset: usize): Instruction {
        return Instruction{
            kind: InstructionKind.PushIterationContext,
            text: "",
            path: path,
            name: name,
            name_offset: name_offset,
            negate: false,
            target: 0,
        };
    }

    /// Creates a `PopContext` instruction.
    pub static fn popContext(): Instruction {
        return Instruction{
            kind: InstructionKind.PopContext,
            text: "",
            path: LookupPath.empty(),
            name: "",
            name_offset: 0,
            negate: false,
            target: 0,
        };
    }

    /// Creates an `Iterate` instruction.
    pub static fn iterate(target: usize): Instruction {
        return Instruction{
            kind: InstructionKind.Iterate,
            text: "",
            path: LookupPath.empty(),
            name: "",
            name_offset: 0,
            negate: false,
            target: target,
        };
    }

    /// Creates a `Goto` instruction.
    pub static fn gotoTarget(target: usize): Instruction {
        return Instruction{
            kind: InstructionKind.Goto,
            text: "",
            path: LookupPath.empty(),
            name: "",
            name_offset: 0,
            negate: false,
            target: target,
        };
    }

    /// Creates a `Call` instruction.
    pub static fn callTemplate(name: []const u8, name_offset: usize, path: LookupPath): Instruction {
        return Instruction{
            kind: InstructionKind.Call,
            text: "",
            path: path,
            name: name,
            name_offset: name_offset,
            negate: false,
            target: 0,
        };
    }
}
