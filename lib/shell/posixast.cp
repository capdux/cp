// Source: cp/lib/shell_parser/ast.cp (pure CP POSIX shell command & pipeline AST parser)
const std = @import("std");
import { ManagedVec } from "cap:col";
const Allocator = std.mem.Allocator;
import { ShellError, TokenKind, ShellToken, tokenize, deinitTokens } from "./posixlexer";

pub const RedirectKind = enum {
    Out,
    Append,
    ErrOut,
    ErrAppend,
    In,
    ErrToOut,
    BothOut,
};

pub const Redirect = struct {
    kind: RedirectKind,
    target: []const u8,

    pub fn deinit(*_, alloc: Allocator) {
        if (_.target.len > 0) {
            unsafe { alloc.free(_.target); }
        }
    }
};

pub const Assignment = struct {
    name: []const u8,
    value: []const u8,

    pub fn deinit(*_, alloc: Allocator) {
        if (_.name.len > 0) {
            unsafe { alloc.free(_.name); }
        }
        if (_.value.len > 0) {
            unsafe { alloc.free(_.value); }
        }
    }
};

pub const SimpleCommand = struct {
    assignments: []Assignment,
    argv: [][]const u8,
    redirects: []Redirect,

    pub fn deinit(*_, alloc: Allocator) {
        for (*a of _.assignments) {
            a.deinit(alloc);
        }
        if (_.assignments.len > 0) {
            unsafe { alloc.free(_.assignments); }
        }
        for (arg of _.argv) {
            if (arg.len > 0) {
                unsafe { alloc.free(arg); }
            }
        }
        if (_.argv.len > 0) {
            unsafe { alloc.free(_.argv); }
        }
        for (*r of _.redirects) {
            r.deinit(alloc);
        }
        if (_.redirects.len > 0) {
            unsafe { alloc.free(_.redirects); }
        }
    }
};

pub const Pipeline = struct {
    commands: []SimpleCommand,
    background: bool,

    pub fn deinit(*_, alloc: Allocator) {
        for (*cmd of _.commands) {
            cmd.deinit(alloc);
        }
        if (_.commands.len > 0) {
            unsafe { alloc.free(_.commands); }
        }
    }
};

pub const ListOp = enum {
    Seq,
    And,
    Or,
};

pub const ListItem = struct {
    pipeline: Pipeline,
    op: ListOp?,

    pub fn deinit(*_, alloc: Allocator) {
        _.pipeline.deinit(alloc);
    }
};

pub const ShellScript = struct {
    items: []ListItem,

    pub fn deinit(*_, alloc: Allocator) {
        for (*item of _.items) {
            item.deinit(alloc);
        }
        if (_.items.len > 0) {
            unsafe { alloc.free(_.items); }
        }
    }
};

fn isValidEnvName(name: []const u8): bool {
    if (name.len == 0) {
        return false;
    }
    const first = name[0];
    if (!((first >= 'a' and first <= 'z') or (first >= 'A' and first <= 'Z') or first == '_')) {
        return false;
    }
    let i: usize = 1;
    while (i < name.len) {
        const c = name[i];
        if (!((c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_')) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn mapRedirectKind(kind: TokenKind): RedirectKind? {
    return switch (kind) {
        .RedirectOut => .Out,
        .RedirectAppend => .Append,
        .RedirectErrOut => .ErrOut,
        .RedirectErrAppend => .ErrAppend,
        .RedirectIn => .In,
        .RedirectErrToOut => .ErrToOut,
        .RedirectBothOut => .BothOut,
        else => null,
    };
}

fn isListSeparator(kind: TokenKind): bool {
    return kind == .Semi or kind == .Background or kind == .And or kind == .Or;
}

type Str = []const u8;

fn parseSimpleCommand(alloc: Allocator, tokens: []const ShellToken, idx: *usize): SimpleCommand! {
    let assignments = ManagedVec<Assignment>.init(alloc);
    errdefer {
        for (*a of assignments.items) {
            a.deinit(alloc);
        }
        
    }

    let argv = ManagedVec<Str>.init(alloc);
    errdefer {
        for (arg of argv.items) {
            if (arg.len > 0) {
                unsafe { alloc.free(arg); }
            }
        }
        
    }

    let redirects = ManagedVec<Redirect>.init(alloc);
    errdefer {
        for (*r of redirects.items) {
            r.deinit(alloc);
        }
        
    }

    let parsed_any = false;
    while (idx.* < tokens.len) {
        const tok = tokens[idx.*];
        if (tok.kind == .Pipe or isListSeparator(tok.kind)) {
            break;
        }

        if (rkind := mapRedirectKind(tok.kind)) {
            parsed_any = true;
            idx.* += 1;
            if (rkind == .ErrToOut) {
                try redirects.push(Redirect{
                    .kind = .ErrToOut,
                    .target = "",
                });
                continue;
            }
            if (idx.* >= tokens.len or tokens[idx.*].kind != .Word) {
                return error.UnexpectedToken;
            }
            const target = try unsafe { alloc.dupe(u8, tokens[idx.*].value) };
            errdefer { unsafe { alloc.free(target); } }
            try redirects.push(Redirect{
                .kind = rkind,
                .target = target,
            });
            idx.* += 1;
            continue;
        }

        if (tok.kind == .Word) {
            parsed_any = true;
            if (argv.items.len == 0) {
                if (eq_idx := std.mem.indexOfScalar(u8, tok.value, '=')) {
                    const name_part = tok.value[0..eq_idx];
                    if (isValidEnvName(name_part)) {
                        const val_part = tok.value[eq_idx + 1 ..];
                        const name_dup = try unsafe { alloc.dupe(u8, name_part) };
                        errdefer { unsafe { alloc.free(name_dup); } }
                        const val_dup = try unsafe { alloc.dupe(u8, val_part) };
                        errdefer { unsafe { alloc.free(val_dup); } }
                        try assignments.push(Assignment{
                            .name = name_dup,
                            .value = val_dup,
                        });
                        idx.* += 1;
                        continue;
                    }
                }
            }
            const arg_dup = try unsafe { alloc.dupe(u8, tok.value) };
            errdefer { unsafe { alloc.free(arg_dup); } }
            try argv.push(arg_dup);
            idx.* += 1;
            continue;
        }

        return error.UnexpectedToken;
    }

    if (!parsed_any) {
        return error.UnexpectedToken;
    }

    const out_a = try unsafe { alloc.alloc(Assignment, assignments.len) };
    errdefer { unsafe { alloc.free(out_a); } }
    if (assignments.len > 0) @memcpy(out_a, assignments.items);
    const out_v = try unsafe { alloc.alloc(Str, argv.len) };
    errdefer { unsafe { alloc.free(out_v); } }
    if (argv.len > 0) @memcpy(out_v, argv.items);
    const out_r = try unsafe { alloc.alloc(Redirect, redirects.len) };
    if (redirects.len > 0) @memcpy(out_r, redirects.items);
    assignments.clear();
    argv.clear();
    redirects.clear();
    return SimpleCommand{
        .assignments = out_a,
        .argv = out_v,
        .redirects = out_r,
    };
}

pub fn parseScript(alloc: Allocator, input: []const u8): ShellScript! {
    const tokens = try tokenize(alloc, input);
    defer deinitTokens(alloc, tokens);

    let items = ManagedVec<ListItem>.init(alloc);
    errdefer {
        for (*item of items.items) {
            item.deinit(alloc);
        }
        
    }

    let idx: usize = 0;
    while (idx < tokens.len) {
        let commands = ManagedVec<SimpleCommand>.init(alloc);
        errdefer {
            for (*cmd of commands.items) {
                cmd.deinit(alloc);
            }
            
        }

        const first_cmd = try parseSimpleCommand(alloc, tokens, &idx);
        try commands.push(first_cmd);

        while (idx < tokens.len and tokens[idx].kind == .Pipe) {
            idx += 1;
            if (idx >= tokens.len) {
                return error.UnexpectedToken;
            }
            const next_cmd = try parseSimpleCommand(alloc, tokens, &idx);
            try commands.push(next_cmd);
        }

        let background = false;
        let list_op: ListOp? = null;

        if (idx < tokens.len) {
            const sep = tokens[idx].kind;
            if (sep == .Semi) {
                list_op = .Seq;
                idx += 1;
            } else if (sep == .Background) {
                background = true;
                list_op = .Seq;
                idx += 1;
            } else if (sep == .And) {
                list_op = .And;
                idx += 1;
                if (idx >= tokens.len) {
                    return error.UnexpectedToken;
                }
            } else if (sep == .Or) {
                list_op = .Or;
                idx += 1;
                if (idx >= tokens.len) {
                    return error.UnexpectedToken;
                }
            } else {
                return error.UnexpectedToken;
            }
        }

        const cmd_slice = try unsafe { alloc.alloc(SimpleCommand, commands.len) };
        if (commands.len > 0) @memcpy(cmd_slice, commands.items);
        commands.clear();
        try items.push(ListItem{
            .pipeline = Pipeline{
                .commands = cmd_slice,
                .background = background,
            },
            .op = list_op,
        });
    }

    const out_i = try unsafe { alloc.alloc(ListItem, items.len) };
    if (items.len > 0) @memcpy(out_i, items.items);
    items.clear();
    return ShellScript{
        .items = out_i,
    };
}
