// Containerised/Auto Compose options, lightweight docker-compose YAML parser, and depends_on topological sorter (src/compose/*).

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { StringKV } from "./image.cp";
import { ComposeMode } from "./compose.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Options for running Docker Compose inside a `docker:cli` container (src/compose/mod.rs).
pub struct ContainerisedComposeOptions {
    docker_cli_tag: []u8 = [],
    project_directory: ([]u8)? = null,
    docker_socket_path: []u8 = [],
    compose_files: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    env_vars: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator): ContainerisedComposeOptions! {
        const tag = dupeBytes(alloc, "27-cli")?;
        errdefer freeBytes(alloc, tag);
        return ContainerisedComposeOptions{
            docker_cli_tag: tag,
            docker_socket_path: dupeBytes(alloc, "/var/run/docker.sock")?,
            compose_files: ManagedVec<[]u8>.init(alloc),
            env_vars: ManagedVec<StringKV>.init(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.docker_cli_tag);
        if (pd := _.project_directory) freeBytes(alloc, pd);
        freeBytes(alloc, _.docker_socket_path);
        for (f of _.compose_files.items) freeBytes(alloc, f);
        _.compose_files.deinit();
        for (*kv of _.env_vars.items) kv.deinit(alloc);
        _.env_vars.deinit();
    }

    pub fn setProjectDirectory(*_, alloc: std.mem.Allocator, dir: []const u8): !void {
        if (old := _.project_directory) freeBytes(alloc, old);
        _.project_directory = dupeBytes(alloc, dir)?;
    }

    pub fn addFile(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        if (_.compose_files.buf.len == 0) _.compose_files.alloc = alloc;
        _.compose_files.push(dupeBytes(alloc, path)?)?;
    }
}

/// Auto-detecting Compose options choosing Local CLI when available or falling back to Containerised.
pub struct AutoComposeOptions {
    prefer_local: bool = true,
    local_cli_available: bool = true,
    project_name: ([]u8)? = null,

    pub static fn init(): AutoComposeOptions {
        return AutoComposeOptions{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (pn := _.project_name) { freeBytes(alloc, pn); _.project_name = null; }
    }

    pub fn resolveMode(): ComposeMode {
        if (_.prefer_local && _.local_cli_available) return .Local;
        return .Containerised;
    }
}

/// Service definition parsed from a `docker-compose.yml` document.
pub struct ComposeServiceSpec {
    name: []u8 = [],
    image: []u8 = [],
    ports: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    environment: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),
    depends_on: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.name);
        freeBytes(alloc, _.image);
        for (p of _.ports.items) freeBytes(alloc, p);
        _.ports.deinit();
        for (*kv of _.environment.items) kv.deinit(alloc);
        _.environment.deinit();
        for (d of _.depends_on.items) freeBytes(alloc, d);
        _.depends_on.deinit();
    }
}

/// Parsed `docker-compose.yml` service graph with topological startup ordering.
pub struct ComposeFileModel {
    services: ManagedVec<ComposeServiceSpec> = ManagedVec<ComposeServiceSpec>.init(std.heap.page_allocator),

    pub static fn init(): ComposeFileModel { return ComposeFileModel{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*s of _.services.items) s.deinit(alloc);
        _.services.deinit();
    }

    /// Parse a standard `docker-compose.yml` subset (`services:`, `image:`, `ports:`,
    /// `environment:`, `depends_on:`) into `ComposeFileModel`.
    pub static fn parseYaml(alloc: std.mem.Allocator, yaml: []const u8): ComposeFileModel! {
        let model = ComposeFileModel{
            services: ManagedVec<ComposeServiceSpec>.init(alloc),
        };
        errdefer model.deinit(alloc);

        let in_services = false;
        let current_section: u8 = 0; // 0=none, 1=ports, 2=env, 3=depends_on
        let pos: usize = 0;

        while (pos < yaml.len) {
            let end = pos;
            while (end < yaml.len && yaml[end] != '\n') : (end += 1) {}
            const raw_line = yaml[pos..end];
            pos = if (end < yaml.len) end + 1 else yaml.len;

            const trimmed_right = std.mem.trimEnd(u8, raw_line, " \t\r");
            if (trimmed_right.len == 0) continue;

            let indent: usize = 0;
            while (indent < trimmed_right.len && trimmed_right[indent] == ' ') : (indent += 1) {}
            const line = trimmed_right[indent..];
            if (line.len == 0 || line[0] == '#') continue;

            if (indent == 0) {
                in_services = strEq(line, "services:");
                current_section = 0;
                continue;
            }
            if (!in_services) continue;

            if (indent == 2 && line[line.len - 1] == ':') {
                const svc_name = line[0 .. line.len - 1];
                model.services.push(ComposeServiceSpec{
                    name: dupeBytes(alloc, svc_name)?,
                    ports: ManagedVec<[]u8>.init(alloc),
                    environment: ManagedVec<StringKV>.init(alloc),
                    depends_on: ManagedVec<[]u8>.init(alloc),
                })?;
                current_section = 0;
                continue;
            }

            if (model.services.items.len == 0) continue;
            let svc = &model.services.items[model.services.items.len - 1];

            if (indent == 4) {
                if (startsWith(line, "image:")) {
                    const val = std.mem.trim(u8, line[6..], " \t\"'");
                    freeBytes(alloc, svc.image);
                    svc.image = dupeBytes(alloc, val)?;
                    current_section = 0;
                } else if (strEq(line, "ports:")) {
                    current_section = 1;
                } else if (strEq(line, "environment:")) {
                    current_section = 2;
                } else if (strEq(line, "depends_on:")) {
                    current_section = 3;
                } else {
                    current_section = 0;
                }
            } else if (indent >= 6) {
                if (startsWith(line, "- ")) {
                    const item = std.mem.trim(u8, line[2..], " \t\"'");
                    if (current_section == 1) {
                        svc.ports.push(dupeBytes(alloc, item)?)?;
                    } else if (current_section == 2) {
                        if (eq := std.mem.indexOfScalar(u8, item, '=')) {
                            svc.environment.push(StringKV.init(alloc, item[0..eq], item[eq + 1 ..])?)?;
                        }
                    } else if (current_section == 3) {
                        svc.depends_on.push(dupeBytes(alloc, item)?)?;
                    }
                } else if (current_section == 2) {
                    if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                        const k = std.mem.trim(u8, line[0..colon], " \t");
                        const v = std.mem.trim(u8, line[colon + 1 ..], " \t\"'");
                        if (k.len > 0) svc.environment.push(StringKV.init(alloc, k, v)?)?;
                    }
                }
            }
        }
        return model;
    }

    pub fn serviceCount(): usize {
        return _.services.items.len;
    }

    /// Compute a valid topological startup order respecting `depends_on` edges.
    /// Returns `TcErr.ComposeFailed` if a dependency cycle is detected.
    pub fn startupOrder(alloc: std.mem.Allocator): ManagedVec<[]const u8>! {
        const n = _.services.items.len;
        let in_degree = ManagedVec<usize>.init(alloc);
        defer in_degree.deinit();
        let visited = ManagedVec<bool>.init(alloc);
        defer visited.deinit();
        for (i of 0..n) {
            * = i;
            in_degree.push(0)?;
            visited.push(false)?;
        }

        // Count dependencies that exist within this compose file
        for (i of 0..n) {
            for (dep of _.services.items[i].depends_on.items) {
                if (_.indexOfService(dep) != null) {
                    in_degree.items[i] += 1;
                }
            }
        }

        let order = ManagedVec<[]const u8>.init(alloc);
        errdefer order.deinit();

        let progressed = true;
        while (order.items.len < n && progressed) {
            progressed = false;
            for (i of 0..n) {
                if (!visited.items[i] && in_degree.items[i] == 0) {
                    visited.items[i] = true;
                    progressed = true;
                    const svc_name = _.services.items[i].name;
                    order.push(svc_name)?;
                    // Decrement in-degree of services depending on `svc_name`
                    for (j of 0..n) {
                        if (visited.items[j]) continue;
                        for (dep of _.services.items[j].depends_on.items) {
                            if (strEq(dep, svc_name) && in_degree.items[j] > 0) {
                                in_degree.items[j] -= 1;
                            }
                        }
                    }
                }
            }
        }

        if (order.items.len != n) return TcErr.ComposeFailed;
        return order;
    }

    fn indexOfService(name: []const u8): usize? {
        for (i of 0.._.services.items.len) {
            if (strEq(_.services.items[i].name, name)) return @intCast(i);
        }
        return null;
    }
}
