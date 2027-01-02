// Schema validation (`TableValidator`) and cell sanitization (`CellSanitizer`) for `tabled`.

const std = @import("std");
import { ManagedStringMap, ManagedVec, OwnedBytes } from "cap:col";

import { Entity, Position, stripAnsiAlloc } from "../../papergrid/src/index.cp";
import { Color } from "./color.cp";
import { globMatch, parseLooseFloat } from "./settings_pipeline.cp";
import { Table } from "./tables.cp";
import { cleanCharset, copyStruct } from "./util.cp";

/// Column validation rule types for `TableValidator`.
pub enum ValidationRuleKind {
    NotEmpty,
    IsInteger,
    IsFloat,
    MinLength,
    MaxLength,
    NumericMin,
    NumericMax,
    MatchesGlob,
    Unique,
}

/// A single column validation rule.
pub struct ValidationRule {
    pub col: usize,
    pub kind: ValidationRuleKind,
    pub len_bound: usize = 0,
    pub num_bound: f64 = 0.0,
    pub pattern: []const u8 = "",

    pub static fn notEmpty(col: usize): ValidationRule {
        return ValidationRule { .col = col, .kind = .NotEmpty };
    }

    pub static fn isInteger(col: usize): ValidationRule {
        return ValidationRule { .col = col, .kind = .IsInteger };
    }

    pub static fn isFloat(col: usize): ValidationRule {
        return ValidationRule { .col = col, .kind = .IsFloat };
    }

    pub static fn minLength(col: usize, n: usize): ValidationRule {
        return ValidationRule { .col = col, .kind = .MinLength, .len_bound = n };
    }

    pub static fn maxLength(col: usize, n: usize): ValidationRule {
        return ValidationRule { .col = col, .kind = .MaxLength, .len_bound = n };
    }

    pub static fn numericMin(col: usize, lo: f64): ValidationRule {
        return ValidationRule { .col = col, .kind = .NumericMin, .num_bound = lo };
    }

    pub static fn numericMax(col: usize, hi: f64): ValidationRule {
        return ValidationRule { .col = col, .kind = .NumericMax, .num_bound = hi };
    }

    pub static fn matchesGlob(col: usize, pat: []const u8): ValidationRule {
        return ValidationRule { .col = col, .kind = .MatchesGlob, .pattern = pat };
    }

    pub static fn unique(col: usize): ValidationRule {
        return ValidationRule { .col = col, .kind = .Unique };
    }
}

/// A single cell validation violation discovered by `TableValidator`.
pub struct ValidationViolation {
    pub pos: Position,
    pub rule_kind: ValidationRuleKind,
    pub message: []const u8,
}

/// Owned list of `ValidationViolation` entries returned by `TableValidator.validate`.
pub struct ValidationViolationList {
    pub inner: ManagedVec<ValidationViolation>,
    pub items: []ValidationViolation,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.inner.deinit();
        _.items = &.{};
    }
}

/// Validates a `Table` against a list of `ValidationRule`s and can highlight violating cells.
pub struct TableValidator {
    pub rules: ManagedVec<ValidationRule>? = null,
    pub skip_header: bool = true,

    pub static fn init(): TableValidator {
        return TableValidator {};
    }

    fn ensureRules(*_, alloc: std.mem.Allocator): *ManagedVec<ValidationRule> {
        if (_.rules == null) {
            _.rules = ManagedVec<ValidationRule>.init(alloc);
        }
        return &_.rules.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.rules != null) {
            _.rules.?.deinit();
            _.rules = null;
        }
    }

    pub fn addRule(*_, alloc: std.mem.Allocator, rule: ValidationRule): !*TableValidator {
        try _.ensureRules(alloc).push(rule);
        return _;
    }

    pub fn includeHeader(*_): *TableValidator {
        _.skip_header = false;
        return _;
    }

    /// Runs all configured rules against `table` and returns all violations.
    pub fn validate(alloc: std.mem.Allocator, table: *const Table): !ValidationViolationList {
        let violations = ManagedVec<ValidationViolation>.init(alloc);

        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        const start: usize = if (_.skip_header) 1 else 0;

        const rule_items: []const ValidationRule = if (rs := _.rules) rs.items else &.{};
        for (rule of rule_items) {
            if (rule.col >= n_cols) continue;

            if (rule.kind == .Unique) {
                let seen = ManagedStringMap<bool>.init(alloc);
                let r = start;
                while (r < n_rows) {
                    defer r += 1;
                    const pos = Position.init(r, rule.col);
                    const val = table.records.getText(pos);
                    if (seen.get(val) != null) {
                        try violations.push(ValidationViolation {
                            .pos = pos,
                            .rule_kind = .Unique,
                            .message = "duplicate value in unique column",
                        });
                    } else {
                        try seen.put(val, true);
                    }
                }
                continue;
            }

            let r = start;
            while (r < n_rows) {
                defer r += 1;
                const pos = Position.init(r, rule.col);
                const val = table.records.getText(pos);
                const trimmed = std.mem.trim(u8, val, " \t\r\n");

                switch (rule.kind) {
                    .NotEmpty => {
                        if (trimmed.len == 0) {
                            try violations.push(ValidationViolation {
                                .pos = pos,
                                .rule_kind = .NotEmpty,
                                .message = "cell must not be empty",
                            });
                        }
                    },
                    .IsInteger => {
                        if ((std.fmt.parseInt(i64, trimmed, 10) catch null) == null) {
                            try violations.push(ValidationViolation {
                                .pos = pos,
                                .rule_kind = .IsInteger,
                                .message = "expected integer",
                            });
                        }
                    },
                    .IsFloat => {
                        if (parseLooseFloat(trimmed) == null) {
                            try violations.push(ValidationViolation {
                                .pos = pos,
                                .rule_kind = .IsFloat,
                                .message = "expected numeric value",
                            });
                        }
                    },
                    .MinLength => {
                        if (val.len < rule.len_bound) {
                            try violations.push(ValidationViolation {
                                .pos = pos,
                                .rule_kind = .MinLength,
                                .message = "cell shorter than minimum length",
                            });
                        }
                    },
                    .MaxLength => {
                        if (val.len > rule.len_bound) {
                            try violations.push(ValidationViolation {
                                .pos = pos,
                                .rule_kind = .MaxLength,
                                .message = "cell exceeds maximum length",
                            });
                        }
                    },
                    .NumericMin => {
                        const v = parseLooseFloat(trimmed);
                        if (v == null || v.? < rule.num_bound) {
                            try violations.push(ValidationViolation {
                                .pos = pos,
                                .rule_kind = .NumericMin,
                                .message = "value below minimum bound",
                            });
                        }
                    },
                    .NumericMax => {
                        const v = parseLooseFloat(trimmed);
                        if (v == null || v.? > rule.num_bound) {
                            try violations.push(ValidationViolation {
                                .pos = pos,
                                .rule_kind = .NumericMax,
                                .message = "value above maximum bound",
                            });
                        }
                    },
                    .MatchesGlob => {
                        if (!globMatch(rule.pattern, val)) {
                            try violations.push(ValidationViolation {
                                .pos = pos,
                                .rule_kind = .MatchesGlob,
                                .message = "value does not match pattern",
                            });
                        }
                    },
                    .Unique => {},
                }
            }
        }

        const items = violations.items;
        return ValidationViolationList {
            .inner = violations,
            .items = items,
        };
    }

    /// Highlights every cell in `violations` with `error_color` (e.g. `Color.FG_RED`).
    pub static fn highlightViolations(
        alloc: std.mem.Allocator,
        table: *Table,
        violations: []const ValidationViolation,
        error_color: Color,
    ): !void {
        for (v of violations) {
            try error_color.applyEntity(alloc, &table.cfg, Entity.cell(v.pos.row, v.pos.col));
        }
    }
}

/// Sanitizes cell text across a `Table` (stripping ANSI, collapsing whitespace, removing control chars).
pub struct CellSanitizer {
    pub strip_ansi: bool = false,
    pub clean_control: bool = true,
    pub collapse_spaces: bool = false,
    pub single_line: bool = false,

    pub static fn init(): CellSanitizer {
        return CellSanitizer {};
    }

    pub fn withStripAnsi(on: bool): CellSanitizer {
        let copy = copyStruct(CellSanitizer, _);
        copy.strip_ansi = on;
        return copy;
    }

    pub fn withCollapseSpaces(on: bool): CellSanitizer {
        let copy = copyStruct(CellSanitizer, _);
        copy.collapse_spaces = on;
        return copy;
    }

    pub fn withSingleLine(on: bool): CellSanitizer {
        let copy = copyStruct(CellSanitizer, _);
        copy.single_line = on;
        return copy;
    }

    pub fn sanitizeText(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
        let cur = if (_.strip_ansi)
            try stripAnsiAlloc(alloc, input)
        else
            try unsafe { alloc.dupe(u8, input) };

        if (_.clean_control) {
            const cleaned = try cleanCharset(alloc, cur);
            unsafe { alloc.free(cur); }
            cur = cleaned;
        }

        if (_.single_line) {
            let si: usize = 0;
            while (si < cur.len) {
                defer si += 1;
                if (cur[si] == '\n' || cur[si] == '\t') cur[si] = ' ';
            }
        }

        if (_.collapse_spaces) {
            let out = OwnedBytes.init(alloc);
            let prev_space = false;
            for (b of cur) {
                if (b == ' ') {
                    if (!prev_space) try out.appendByte(' ');
                    prev_space = true;
                } else {
                    try out.appendByte(b);
                    prev_space = false;
                }
            }
            unsafe { alloc.free(cur); }
            cur = try out.toOwnedSlice();
        }

        return cur;
    }

    pub fn apply(alloc: std.mem.Allocator, table: *Table): !void {
        let r: usize = 0;
        while (r < table.countRows()) {
            defer r += 1;
            let c: usize = 0;
            while (c < table.countColumns()) {
                defer c += 1;
                const pos = Position.init(r, c);
                const orig = table.records.getText(pos);
                const san = try _.sanitizeText(alloc, orig);
                defer { unsafe { alloc.free(san); } }
                if (!std.mem.eql(u8, orig, san)) {
                    try table.records.setCell(alloc, pos, san);
                }
            }
        }
        table.dims.clear();
    }
}
