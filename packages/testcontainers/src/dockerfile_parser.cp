// Dockerfile instruction parser, multi-stage graph, and ARG/ENV expansion for buildable images.

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { StringKV } from "./image.cp";
import { ContainerPort } from "./ports.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub enum DockerfileInstructionKind: u8 {
    From,
    Arg,
    Env,
    Expose,
    Workdir,
    User,
    Copy,
    Add,
    Run,
    Entrypoint,
    Cmd,
    Label,
    Healthcheck,
    Unknown,

    pub static fn parse(word: []const u8): DockerfileInstructionKind {
        if (eqIgnoreCase(word, "FROM")) return .From;
        if (eqIgnoreCase(word, "ARG")) return .Arg;
        if (eqIgnoreCase(word, "ENV")) return .Env;
        if (eqIgnoreCase(word, "EXPOSE")) return .Expose;
        if (eqIgnoreCase(word, "WORKDIR")) return .Workdir;
        if (eqIgnoreCase(word, "USER")) return .User;
        if (eqIgnoreCase(word, "COPY")) return .Copy;
        if (eqIgnoreCase(word, "ADD")) return .Add;
        if (eqIgnoreCase(word, "RUN")) return .Run;
        if (eqIgnoreCase(word, "ENTRYPOINT")) return .Entrypoint;
        if (eqIgnoreCase(word, "CMD")) return .Cmd;
        if (eqIgnoreCase(word, "LABEL")) return .Label;
        if (eqIgnoreCase(word, "HEALTHCHECK")) return .Healthcheck;
        return .Unknown;
    }
}

pub struct DockerfileInstruction {
    kind: DockerfileInstructionKind = .Unknown,
    line_no: usize = 0,
    argument: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.argument);
    }
}

/// Build stage parsed from a `FROM <image> [AS <alias>]` directive.
pub struct BuildStage {
    base_image: []u8 = [],
    alias: ([]u8)? = null,
    exposed_ports: ManagedVec<ContainerPort> = ManagedVec<ContainerPort>.init(std.heap.page_allocator),
    env_vars: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),
    workdir: ([]u8)? = null,
    user: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.base_image);
        if (a := _.alias) freeBytes(alloc, a);
        _.exposed_ports.deinit();
        for (*kv of _.env_vars.items) kv.deinit(alloc);
        _.env_vars.deinit();
        if (w := _.workdir) freeBytes(alloc, w);
        if (u := _.user) freeBytes(alloc, u);
    }
}

/// Parsed Dockerfile AST supporting multi-stage builds, EXPOSE port extraction, and ENV/ARG defaults.
pub struct ParsedDockerfile {
    instructions: ManagedVec<DockerfileInstruction> = ManagedVec<DockerfileInstruction>.init(std.heap.page_allocator),
    stages: ManagedVec<BuildStage> = ManagedVec<BuildStage>.init(std.heap.page_allocator),
    args: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn parse(alloc: std.mem.Allocator, content: []const u8): ParsedDockerfile! {
        let df = ParsedDockerfile{};
        errdefer df.deinit(alloc);

        let pos: usize = 0;
        let line_no: usize = 0;
        while (pos < content.len) {
            let end = pos;
            while (end < content.len && content[end] != '\n') : (end += 1) {}
            line_no += 1;
            const raw_line = std.mem.trim(u8, content[pos..end], " \t\r");
            pos = if (end < content.len) end + 1 else content.len;
            if (raw_line.len == 0 || raw_line[0] == '#') continue;

            // Split first keyword
            let sp: usize = 0;
            while (sp < raw_line.len && raw_line[sp] != ' ' && raw_line[sp] != '\t') : (sp += 1) {}
            const kw = raw_line[0..sp];
            const rest = std.mem.trimStart(u8, raw_line[sp..], " \t");
            const kind = DockerfileInstructionKind.parse(kw);

            if (df.instructions.buf.len == 0) df.instructions.alloc = alloc;
            df.instructions.push(DockerfileInstruction{
                kind: kind,
                line_no: line_no,
                argument: dupeBytes(alloc, rest)?,
            })?;

            switch (kind) {
                .From => {
                    let base_img: []const u8 = rest;
                    let stage_alias: ([]const u8)? = null;
                    if (as_idx := findAsKeyword(rest)) {
                        base_img = std.mem.trim(u8, rest[0..as_idx], " \t");
                        stage_alias = std.mem.trim(u8, rest[as_idx + 4 ..], " \t");
                    }
                    let stage = BuildStage{
                        base_image: dupeBytes(alloc, base_img)?,
                    };
                    errdefer stage.deinit(alloc);
                    if (al := stage_alias) {
                        if (al.len > 0) stage.alias = dupeBytes(alloc, al)?;
                    }
                    if (df.stages.buf.len == 0) df.stages.alloc = alloc;
                    df.stages.push(stage)?;
                },
                .Arg => {
                    if (eq := std.mem.indexOfScalar(u8, rest, '=')) {
                        if (df.args.buf.len == 0) df.args.alloc = alloc;
                        df.args.push(StringKV.init(alloc, rest[0..eq], rest[eq + 1 ..])?)?;
                    } else if (rest.len > 0) {
                        if (df.args.buf.len == 0) df.args.alloc = alloc;
                        df.args.push(StringKV.init(alloc, rest, "")?)?;
                    }
                },
                .Expose => {
                    if (df.stages.items.len > 0) {
                        let st = &df.stages.items[df.stages.items.len - 1];
                        let p: usize = 0;
                        while (p < rest.len) {
                            while (p < rest.len && (rest[p] == ' ' || rest[p] == '\t')) : (p += 1) {}
                            if (p >= rest.len) break;
                            const s = p;
                            while (p < rest.len && rest[p] != ' ' && rest[p] != '\t') : (p += 1) {}
                            if (cp := ContainerPort.parse(rest[s..p]) catch null) {
                                if (st.exposed_ports.buf.len == 0) st.exposed_ports.alloc = alloc;
                                st.exposed_ports.push(cp)?;
                            }
                        }
                    }
                },
                .Env => {
                    if (df.stages.items.len > 0) {
                        let st = &df.stages.items[df.stages.items.len - 1];
                        if (eq := std.mem.indexOfScalar(u8, rest, '=')) {
                            const k = std.mem.trim(u8, rest[0..eq], " \t");
                            const v = std.mem.trim(u8, rest[eq + 1 ..], " \t\"'");
                            if (st.env_vars.buf.len == 0) st.env_vars.alloc = alloc;
                            st.env_vars.push(StringKV.init(alloc, k, v)?)?;
                        }
                    }
                },
                .Workdir => {
                    if (df.stages.items.len > 0) {
                        let st = &df.stages.items[df.stages.items.len - 1];
                        if (old := st.workdir) freeBytes(alloc, old);
                        st.workdir = dupeBytes(alloc, rest)?;
                    }
                },
                .User => {
                    if (df.stages.items.len > 0) {
                        let st = &df.stages.items[df.stages.items.len - 1];
                        if (old := st.user) freeBytes(alloc, old);
                        st.user = dupeBytes(alloc, rest)?;
                    }
                },
                else => {},
            }
        }
        return df;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*inst of _.instructions.items) inst.deinit(alloc);
        _.instructions.deinit();
        for (*st of _.stages.items) st.deinit(alloc);
        _.stages.deinit();
        for (*kv of _.args.items) kv.deinit(alloc);
        _.args.deinit();
    }

    pub fn stageCount(): usize { return _.stages.items.len; }
    pub fn instructionCount(): usize { return _.instructions.items.len; }

    pub fn findStageByAlias(alias: []const u8): usize? {
        for (i of 0.._.stages.items.len) {
            if (al := _.stages.items[i].alias) {
                if (strEq(al, alias)) return @intCast(i);
            }
        }
        return null;
    }
}

fn findAsKeyword(s: []const u8): usize? {
    if (s.len < 4) return null;
    for (i of 0 .. s.len - 3) {
        if (s[i] == ' ' && (s[i + 1] == 'A' || s[i + 1] == 'a') && (s[i + 2] == 'S' || s[i + 2] == 's') && s[i + 3] == ' ') {
            return @intCast(i);
        }
    }
    return null;
}
