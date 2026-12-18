// packages/derive-where/src/codegen_buf.cp — Code generation text buffer and formatting utilities
// Ported 1:1 from crates.io/derive-where@1.7.0 (src/util.rs + token stream builder)

import { CpVec } from "cap:collections";
import {
    DeriveInput,
    GenericParam,
    GenericParamKind,
    FieldsModel,
    FieldsStyle,
    FieldModel,
} from "./data.cp";
import { CustomBound } from "./attr.cp";
import { DeriveTraitSpec } from "./trait_spec.cp";

/// Growable UTF-8 code generation buffer with indentation management.
pub struct CodeBuffer {
    pub bytes: CpVec<u8>;
    pub indent_level: usize;

    pub static fn new(): CodeBuffer {
        return CodeBuffer {
            bytes: CpVec<u8>.new(),
            indent_level: 0,
        };
    }

    pub static fn withCapacity(cap: usize): CodeBuffer {
        return CodeBuffer {
            bytes: CpVec<u8>.withCapacity(cap),
            indent_level: 0,
        };
    }

    pub fn deinit(*_) {
        _.bytes.deinit();
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    pub fn clear(*_) {
        _.bytes.clear();
        _.indent_level = 0;
    }

    /// Appends a raw string slice to the buffer.
    pub fn pushStr(*_, s: string) {
        let i: usize = 0;
        while (i < s.len) {
            _.bytes.push(s[i]);
            i += 1;
        }
    }

    /// Appends a single ASCII byte.
    pub fn pushByte(*_, b: u8) {
        _.bytes.push(b);
    }

    /// Appends an unsigned decimal integer.
    pub fn pushUsize(*_, value: usize) {
        if (value == 0) {
            _.bytes.push(48); // '0'
            return;
        }
        let digits: [24]u8 = [0; 24];
        let count: usize = 0;
        let v = value;
        while (v > 0 && count < 24) {
            digits[count] = (48 + (v % 10)) as u8;
            v = v / 10;
            count += 1;
        }
        while (count > 0) {
            count -= 1;
            _.bytes.push(digits[count]);
        }
    }

    /// Writes `indent_level * 4` spaces.
    pub fn writeIndent(*_) {
        let n = _.indent_level * 4;
        while (n > 0) {
            _.bytes.push(32);
            n -= 1;
        }
    }

    /// Appends an indented line followed by `\n`.
    pub fn pushLine(*_, line: string) {
        if (line.len > 0) {
            _.writeIndent();
            _.pushStr(line);
        }
        _.bytes.push(10);
    }

    /// Appends a newline byte.
    pub fn pushNewline(*_) {
        _.bytes.push(10);
    }

    pub fn indent(*_) {
        _.indent_level += 1;
    }

    pub fn dedent(*_) {
        if (_.indent_level > 0) {
            _.indent_level -= 1;
        }
    }

    /// Returns a read-only string view of the generated code.
    pub fn asString(): string {
        return _.bytes.asSlice();
    }

    /// Returns true if the generated buffer contains `needle`.
    pub fn contains(needle: string): bool {
        const hay = _.bytes.asSlice();
        if (needle.len == 0) {
            return true;
        }
        if (needle.len > hay.len) {
            return false;
        }
        let i: usize = 0;
        const limit = hay.len - needle.len;
        while (i <= limit) {
            let j: usize = 0;
            let matched = true;
            while (j < needle.len) {
                if (hay[i + j] != needle[j]) {
                    matched = false;
                    break;
                }
                j += 1;
            }
            if (matched) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

/// Emits the `<'a, T, const N: usize>` generic parameter list for an `impl` header.
pub fn writeImplGenerics(buf: *CodeBuffer, input: DeriveInput, extra_lifetime: string) {
    if (input.generics.len == 0 && extra_lifetime.len == 0) {
        return;
    }
    buf.pushStr("<");
    let first = true;
    if (extra_lifetime.len > 0) {
        buf.pushStr(extra_lifetime);
        first = false;
    }
    let i: usize = 0;
    while (i < input.generics.len) {
        if (g := input.generics.get(i)) {
            if (!first) {
                buf.pushStr(", ");
            }
            first = false;
            match (g.kind) {
                GenericParamKind.Lifetime => {
                    buf.pushStr(g.name);
                },
                GenericParamKind.Type => {
                    buf.pushStr(g.name);
                    if (g.constraint.len > 0) {
                        buf.pushStr(": ");
                        buf.pushStr(g.constraint);
                    }
                },
                GenericParamKind.Const => {
                    buf.pushStr("const ");
                    buf.pushStr(g.name);
                    buf.pushStr(": ");
                    buf.pushStr(g.constraint);
                },
            }
        }
        i += 1;
    }
    buf.pushStr(">");
}

/// Emits the type generic arguments `<'a, T, N>` for the `for MyType<...>` clause.
pub fn writeTypeGenerics(buf: *CodeBuffer, input: DeriveInput) {
    if (input.generics.len == 0) {
        return;
    }
    buf.pushStr("<");
    let i: usize = 0;
    while (i < input.generics.len) {
        if (g := input.generics.get(i)) {
            if (i > 0) {
                buf.pushStr(", ");
            }
            buf.pushStr(g.name);
        }
        i += 1;
    }
    buf.pushStr(">");
}

/// Emits the `where ...` clause combining existing predicates and `derive_where` bounds.
pub fn writeWhereClause(
    buf: *CodeBuffer,
    input: DeriveInput,
    spec: DeriveTraitSpec,
    bounds: CpVec<CustomBound>,
) {
    const total = input.existing_where.len + bounds.len;
    if (total == 0) {
        return;
    }
    buf.pushNewline();
    buf.writeIndent();
    buf.pushStr("where");
    buf.pushNewline();
    buf.indent();

    let i: usize = 0;
    while (i < input.existing_where.len) {
        if (pred := input.existing_where.get(i)) {
            buf.writeIndent();
            buf.pushStr(pred);
            buf.pushStr(",");
            buf.pushNewline();
        }
        i += 1;
    }

    const qpath = spec.qualifiedPath();
    let j: usize = 0;
    while (j < bounds.len) {
        if (b := bounds.get(j)) {
            buf.writeIndent();
            buf.pushStr(b.target);
            buf.pushStr(": ");
            if (b.hasExplicitBound()) {
                buf.pushStr(b.explicit_bound);
            } else {
                buf.pushStr(qpath);
            }
            buf.pushStr(",");
            buf.pushNewline();
        }
        j += 1;
    }

    buf.dedent();
}

/// Writes the canonical temporary binding name for a field (e.g., `__self_0` or `__other_2`).
pub fn writeTempBinding(buf: *CodeBuffer, prefix: string, index: usize) {
    buf.pushStr(prefix);
    buf.pushUsize(index);
}

/// Writes a field access expression on `receiver` (`self.foo` or `self.0`).
pub fn writeFieldAccess(buf: *CodeBuffer, receiver: string, field: FieldModel) {
    buf.pushStr(receiver);
    buf.pushStr(".");
    if (field.isNamed()) {
        buf.pushStr(field.name);
    } else {
        buf.pushUsize(field.index);
    }
}

/// Writes a destructuring pattern for a struct or variant's fields (e.g., `{ a: __self_0, b: __self_1 }` or `(__self_0, __self_1)`).
pub fn writeDestructurePattern(buf: *CodeBuffer, fields: FieldsModel, prefix: string) {
    match (fields.style) {
        FieldsStyle.Unit => {},
        FieldsStyle.Named => {
            buf.pushStr(" { ");
            let i: usize = 0;
            while (i < fields.items.len) {
                if (f := fields.items.get(i)) {
                    if (i > 0) {
                        buf.pushStr(", ");
                    }
                    buf.pushStr(f.name);
                    buf.pushStr(": ");
                    writeTempBinding(buf, prefix, f.index);
                }
                i += 1;
            }
            buf.pushStr(" }");
        },
        FieldsStyle.Unnamed => {
            buf.pushStr("(");
            let i: usize = 0;
            while (i < fields.items.len) {
                if (f := fields.items.get(i)) {
                    if (i > 0) {
                        buf.pushStr(", ");
                    }
                    writeTempBinding(buf, prefix, f.index);
                }
                i += 1;
            }
            buf.pushStr(")");
        },
    }
}

/// Writes a wildcard destructuring pattern (`{ .. }` / `(..)` / empty for Unit).
pub fn writeWildcardPattern(buf: *CodeBuffer, style: FieldsStyle) {
    match (style) {
        FieldsStyle.Unit => {},
        FieldsStyle.Named => buf.pushStr(" { .. }"),
        FieldsStyle.Unnamed => buf.pushStr("(..)"),
    }
}
