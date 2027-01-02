// BuildKit Dockerfile parser & frontend metadata helper.
// Parses multi-stage Dockerfiles (`FROM ... AS ...`, `ARG`, `ENV`, `LABEL`, `EXPOSE`, `RUN`, `COPY`, `ADD`, `WORKDIR`, `CMD`, `ENTRYPOINT`)
// and resolves per-Dockerfile `.dockerignore` paths (`<dockerfile>.dockerignore` vs `.dockerignore`).

const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

/// Recognized Dockerfile instruction kinds.
pub enum DockerfileInstructionKind: u8 {
    From,
    Arg,
    Env,
    Label,
    Expose,
    Run,
    Copy,
    Add,
    Workdir,
    User,
    Volume,
    Cmd,
    Entrypoint,
    Healthcheck,
    Shell,
    Stopsignal,
    Onbuild,
    Unknown,

    pub static fn parse(keyword: []const u8): DockerfileInstructionKind {
        if (std.ascii.eqlIgnoreCase(keyword, "FROM")) return DockerfileInstructionKind.From;
        if (std.ascii.eqlIgnoreCase(keyword, "ARG")) return DockerfileInstructionKind.Arg;
        if (std.ascii.eqlIgnoreCase(keyword, "ENV")) return DockerfileInstructionKind.Env;
        if (std.ascii.eqlIgnoreCase(keyword, "LABEL")) return DockerfileInstructionKind.Label;
        if (std.ascii.eqlIgnoreCase(keyword, "EXPOSE")) return DockerfileInstructionKind.Expose;
        if (std.ascii.eqlIgnoreCase(keyword, "RUN")) return DockerfileInstructionKind.Run;
        if (std.ascii.eqlIgnoreCase(keyword, "COPY")) return DockerfileInstructionKind.Copy;
        if (std.ascii.eqlIgnoreCase(keyword, "ADD")) return DockerfileInstructionKind.Add;
        if (std.ascii.eqlIgnoreCase(keyword, "WORKDIR")) return DockerfileInstructionKind.Workdir;
        if (std.ascii.eqlIgnoreCase(keyword, "USER")) return DockerfileInstructionKind.User;
        if (std.ascii.eqlIgnoreCase(keyword, "VOLUME")) return DockerfileInstructionKind.Volume;
        if (std.ascii.eqlIgnoreCase(keyword, "CMD")) return DockerfileInstructionKind.Cmd;
        if (std.ascii.eqlIgnoreCase(keyword, "ENTRYPOINT")) return DockerfileInstructionKind.Entrypoint;
        if (std.ascii.eqlIgnoreCase(keyword, "HEALTHCHECK")) return DockerfileInstructionKind.Healthcheck;
        if (std.ascii.eqlIgnoreCase(keyword, "SHELL")) return DockerfileInstructionKind.Shell;
        if (std.ascii.eqlIgnoreCase(keyword, "STOPSIGNAL")) return DockerfileInstructionKind.Stopsignal;
        if (std.ascii.eqlIgnoreCase(keyword, "ONBUILD")) return DockerfileInstructionKind.Onbuild;
        return DockerfileInstructionKind.Unknown;
    }
}

/// A single parsed Dockerfile instruction (with backslash line continuations joined).
pub struct DockerfileInstruction {
    pub line_number: usize,
    pub kind: DockerfileInstructionKind,
    pub keyword: []u8,
    pub rest: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.keyword.len > 0) unsafe { alloc.free(_.keyword); }
        if (_.rest.len > 0) unsafe { alloc.free(_.rest); }
        _.keyword = [];
        _.rest = [];
    }
}

/// A parsed build stage started by a `FROM [--platform=...] <image> [AS <name>]` instruction.
pub struct DockerfileStage {
    pub index: usize,
    pub base_image: []u8,
    pub alias: ([]u8)?,
    pub platform: ([]u8)?,
    pub start_line: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.base_image.len > 0) unsafe { alloc.free(_.base_image); }
        if (a := _.alias) unsafe { alloc.free(a); }
        if (p := _.platform) unsafe { alloc.free(p); }
        _.base_image = [];
        _.alias = null;
        _.platform = null;
    }
}

/// Parsed Dockerfile containing syntax directive, escape directive, stages, and instructions.
pub struct ParsedDockerfile {
    pub syntax_directive: ([]u8)?,
    pub escape_char: u8,
    pub stages: ManagedVec<DockerfileStage>,
    pub instructions: ManagedVec<DockerfileInstruction>,

    pub static fn init(): ParsedDockerfile {
        return ParsedDockerfile {
            syntax_directive: null,
            escape_char: '\\',
            stages: ManagedVec<DockerfileStage>.init(std.heap.page_allocator),
            instructions: ManagedVec<DockerfileInstruction>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (sd := _.syntax_directive) unsafe { alloc.free(sd); }
        let i: usize = 0;
        while (i < _.stages.items.len) {
            _.stages.items[i].deinit(alloc);
            i += 1;
        }
        _.stages.deinit();
        let j: usize = 0;
        while (j < _.instructions.items.len) {
            _.instructions.items[j].deinit(alloc);
            j += 1;
        }
        _.instructions.deinit();
    }

    pub fn stageCount(): usize {
        return _.stages.items.len;
    }

    pub fn instructionCount(): usize {
        return _.instructions.items.len;
    }

    /// Find a build stage by its `AS <alias>` name (case-insensitive per BuildKit specification).
    pub fn findStageIndex(alias: []const u8): usize? {
        let i: usize = 0;
        while (i < _.stages.items.len) {
            if (a := _.stages.items[i].alias) {
                if (std.ascii.eqlIgnoreCase(a, alias)) return i;
            }
            i += 1;
        }
        return null;
    }
}

/// Parse Dockerfile text into directives, stages, and joined instructions.
pub fn parseDockerfile(alloc: std.mem.Allocator, text: []const u8): !ParsedDockerfile {
    let parsed = ParsedDockerfile.init();
    errdefer parsed.deinit(alloc);

    let line_iter = std.mem.splitScalar(u8, text, '\n');
    let line_no: usize = 0;
    let header_directives_allowed = true;
    let pending = OwnedBytes.init(alloc);
    let pending_start_line: usize = 0;

    while (raw_line := line_iter.next()) {
        line_no += 1;
        let line = std.mem.trimEnd(u8, raw_line, "\r");
        const trimmed = std.mem.trim(u8, line, " \t");

        if (pending.items.len == 0) {
            if (trimmed.len == 0) {
                header_directives_allowed = false;
                continue;
            }
            if (trimmed[0] == '#') {
                if (header_directives_allowed) {
                    const body = std.mem.trim(u8, trimmed[1..], " \t");
                    if (eq := std.mem.indexOfScalar(u8, body, '=')) {
                        const key = std.mem.trim(u8, body[0..eq], " \t");
                        const val = std.mem.trim(u8, body[eq + 1 ..], " \t");
                        if (std.ascii.eqlIgnoreCase(key, "syntax") && val.len > 0) {
                            if (old := parsed.syntax_directive) unsafe { alloc.free(old); }
                            parsed.syntax_directive = try unsafe { alloc.dupe(u8, val) };
                        } else if (std.ascii.eqlIgnoreCase(key, "escape") && val.len == 1) {
                            if (val[0] == '\\' || val[0] == '`') {
                                parsed.escape_char = val[0];
                            }
                        }
                    }
                }
                continue;
            }
            header_directives_allowed = false;
            pending_start_line = line_no;
        } else {
            // Skip comment lines inside a line continuation
            if (trimmed.len > 0 && trimmed[0] == '#') continue;
        }

        // Check for trailing escape continuation
        const rtrimmed = std.mem.trimEnd(u8, line, " \t");
        if (rtrimmed.len > 0 && rtrimmed[rtrimmed.len - 1] == parsed.escape_char) {
            try pending.appendSlice(rtrimmed[0 .. rtrimmed.len - 1]);
            try pending.appendByte(' ');
            continue;
        }

        try pending.appendSlice(trimmed);
        try recordInstruction(alloc, &parsed, pending_start_line, pending.items);
        pending.clearRetainingCapacity();
    }

    if (pending.items.len > 0) {
        try recordInstruction(alloc, &parsed, pending_start_line, pending.items);
    }

    return parsed;
}

fn recordInstruction(
    alloc: std.mem.Allocator,
    parsed: *ParsedDockerfile,
    line_no: usize,
    full_text: []const u8,
): !void {
    const trimmed = std.mem.trim(u8, full_text, " \t");
    if (trimmed.len == 0) return;

    let kw_end: usize = 0;
    while (kw_end < trimmed.len && trimmed[kw_end] != ' ' && trimmed[kw_end] != '\t') {
        kw_end += 1;
    }
    const kw = trimmed[0..kw_end];
    const rest = std.mem.trim(u8, trimmed[kw_end..], " \t");
    const kind = DockerfileInstructionKind.parse(kw);

    if (parsed.instructions.buf.len == 0) parsed.instructions.alloc = alloc;
    try parsed.instructions.push(DockerfileInstruction {
        line_number: line_no,
        kind: kind,
        keyword: try unsafe { alloc.dupe(u8, kw) },
        rest: try unsafe { alloc.dupe(u8, rest) },
    });

    if (kind == DockerfileInstructionKind.From) {
        try parseFromStage(alloc, parsed, line_no, rest);
    }
}

fn parseFromStage(
    alloc: std.mem.Allocator,
    parsed: *ParsedDockerfile,
    line_no: usize,
    rest: []const u8,
): !void {
    let tok_iter = std.mem.tokenizeAny(u8, rest, " \t");
    let platform: ([]u8)? = null;
    errdefer if (p := platform) unsafe { alloc.free(p); }
    let base_image: ([]u8)? = null;
    errdefer if (b := base_image) unsafe { alloc.free(b); }
    let alias: ([]u8)? = null;
    errdefer if (a := alias) unsafe { alloc.free(a); }

    let expect_alias = false;
    while (tok := tok_iter.next()) {
        if (expect_alias) {
            alias = try unsafe { alloc.dupe(u8, tok) };
            break;
        }
        if (std.mem.startsWith(u8, tok, "--platform=")) {
            platform = try unsafe { alloc.dupe(u8, tok[11..]) };
        } else if (base_image == null) {
            base_image = try unsafe { alloc.dupe(u8, tok) };
        } else if (std.ascii.eqlIgnoreCase(tok, "AS")) {
            expect_alias = true;
        }
    }

    const img = base_image orelse try unsafe { alloc.dupe(u8, "") };
    if (parsed.stages.buf.len == 0) parsed.stages.alloc = alloc;
    try parsed.stages.push(DockerfileStage {
        index: parsed.stages.items.len,
        base_image: img,
        alias: alias,
        platform: platform,
        start_line: line_no,
    });
}

/// Resolve the `.dockerignore` filename for a given Dockerfile path per BuildKit precedence:
/// 1. `<dockerfile>.dockerignore` if it exists on disk
/// 2. `.dockerignore` in `context_dir`
pub fn resolveDockerignorePathAlloc(
    alloc: std.mem.Allocator,
    context_dir: []const u8,
    dockerfile_rel: []const u8,
): !([]u8)? {
    const specific_name = try std.fmt.allocPrint(alloc, "{s}.dockerignore", .{ dockerfile_rel });
    defer { unsafe { alloc.free(specific_name); } }
    const specific_path = try std.fs.path.join(alloc, &.{ context_dir, specific_name });
    if (fileReadable(specific_path)) {
        return specific_path;
    }
    unsafe { alloc.free(specific_path); }

    const default_path = try std.fs.path.join(alloc, &.{ context_dir, ".dockerignore" });
    if (fileReadable(default_path)) {
        return default_path;
    }
    unsafe { alloc.free(default_path); }
    return null;
}

fn fileReadable(path: []const u8): bool {
    std.fs.cwd().access(path, .{}) catch return false;
    return true;
}
