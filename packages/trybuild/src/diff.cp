// packages/trybuild/src/diff.cp — Line-by-line stderr diff engine and renderer
// Ported 1:1 from crates.io/trybuild@1.0.127 (src/diff.rs)

import { CpVec } from "cap:col";
import { StrBuf, strEquals } from "./env_path.cp";

/// Kind of diff entry for an individual line.
pub enum DiffOp {
    Equal,
    Delete,
    Insert,
}

/// Rendering highlight mode matching `trybuild/src/diff.rs::Render`.
pub enum RenderMode {
    Highlight,
    Context,
    Skip,
}

/// Single line inside a computed `LineDiff`.
pub struct DiffLine {
    pub op: DiffOp;
    pub line_no_expected: usize;
    pub line_no_actual: usize;
    pub text: string;
}

/// Splits a multi-line string into individual lines (excluding `\n`, trimming trailing `\r`).
pub fn splitLines(input: string): CpVec<string> {
    let lines = CpVec<string>.new();
    let start: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == 10) {
            let end = i;
            if (end > start && input[end - 1] == 13) {
                end -= 1;
            }
            lines.push(input[start..end]);
            start = i + 1;
        }
        i += 1;
    }
    if (start < input.len) {
        let end = input.len;
        if (end > start && input[end - 1] == 13) {
            end -= 1;
        }
        lines.push(input[start..end]);
    }
    return lines;
}

/// Line-level diff between expected and actual compiler stderr outputs.
pub struct LineDiff {
    pub lines: CpVec<DiffLine>;
    pub equal_count: usize;
    pub delete_count: usize;
    pub insert_count: usize;

    pub static fn compute(expected: string, actual: string): LineDiff {
        let exp_lines = splitLines(expected);
        defer exp_lines.deinit();
        let act_lines = splitLines(actual);
        defer act_lines.deinit();

        let result = LineDiff {
            lines: CpVec<DiffLine>.new(),
            equal_count: 0,
            delete_count: 0,
            insert_count: 0,
        };

        let i: usize = 0;
        let j: usize = 0;
        while (i < exp_lines.len && j < act_lines.len) {
            if (strEquals(exp_lines.data[i], act_lines.data[j])) {
                result.lines.push(DiffLine {
                    op: DiffOp.Equal,
                    line_no_expected: i + 1,
                    line_no_actual: j + 1,
                    text: exp_lines.data[i],
                });
                result.equal_count += 1;
                i += 1;
                j += 1;
            } else {
                // Look ahead up to 8 lines to resynchronize
                let found_in_act: usize? = null;
                let look: usize = 1;
                while (look <= 8 && j + look < act_lines.len) {
                    if (strEquals(exp_lines.data[i], act_lines.data[j + look])) {
                        found_in_act = j + look;
                        break;
                    }
                    look += 1;
                }
                let found_in_exp: usize? = null;
                look = 1;
                while (look <= 8 && i + look < exp_lines.len) {
                    if (strEquals(exp_lines.data[i + look], act_lines.data[j])) {
                        found_in_exp = i + look;
                        break;
                    }
                    look += 1;
                }

                if (fa := found_in_act) {
                    while (j < fa) {
                        result.lines.push(DiffLine {
                            op: DiffOp.Insert,
                            line_no_expected: 0,
                            line_no_actual: j + 1,
                            text: act_lines.data[j],
                        });
                        result.insert_count += 1;
                        j += 1;
                    }
                } else if (fe := found_in_exp) {
                    while (i < fe) {
                        result.lines.push(DiffLine {
                            op: DiffOp.Delete,
                            line_no_expected: i + 1,
                            line_no_actual: 0,
                            text: exp_lines.data[i],
                        });
                        result.delete_count += 1;
                        i += 1;
                    }
                } else {
                    result.lines.push(DiffLine {
                        op: DiffOp.Delete,
                        line_no_expected: i + 1,
                        line_no_actual: 0,
                        text: exp_lines.data[i],
                    });
                    result.delete_count += 1;
                    result.lines.push(DiffLine {
                        op: DiffOp.Insert,
                        line_no_expected: 0,
                        line_no_actual: j + 1,
                        text: act_lines.data[j],
                    });
                    result.insert_count += 1;
                    i += 1;
                    j += 1;
                }
            }
        }

        while (i < exp_lines.len) {
            result.lines.push(DiffLine {
                op: DiffOp.Delete,
                line_no_expected: i + 1,
                line_no_actual: 0,
                text: exp_lines.data[i],
            });
            result.delete_count += 1;
            i += 1;
        }

        while (j < act_lines.len) {
            result.lines.push(DiffLine {
                op: DiffOp.Insert,
                line_no_expected: 0,
                line_no_actual: j + 1,
                text: act_lines.data[j],
            });
            result.insert_count += 1;
            j += 1;
        }

        return result;
    }

    pub fn deinit(*_) {
        _.lines.deinit();
    }

    pub fn isEmpty(): bool {
        return _.delete_count == 0 && _.insert_count == 0;
    }

    pub fn hasChanges(): bool {
        return !_.isEmpty();
    }

    /// Classifies how a diff line should be rendered when showing expected or actual output.
    pub fn renderModeFor(idx: usize, is_expected: bool): RenderMode {
        if (idx >= _.lines.len) {
            return RenderMode.Skip;
        }
        let op = _.lines.data[idx].op;
        if (op == DiffOp.Equal) {
            return RenderMode.Context;
        }
        if (is_expected && op == DiffOp.Delete) {
            return RenderMode.Highlight;
        }
        if (!is_expected && op == DiffOp.Insert) {
            return RenderMode.Highlight;
        }
        return RenderMode.Skip;
    }

    /// Renders a unified-style diff summary into `out`.
    pub fn renderUnified(out: *StrBuf) {
        let i: usize = 0;
        while (i < _.lines.len) {
            let line = _.lines.data[i];
            match (line.op) {
                DiffOp.Equal => {
                    out.pushStr("  ");
                    out.pushLine(line.text);
                },
                DiffOp.Delete => {
                    out.pushStr("- ");
                    out.pushLine(line.text);
                },
                DiffOp.Insert => {
                    out.pushStr("+ ");
                    out.pushLine(line.text);
                },
            }
            i += 1;
        }
    }
}
