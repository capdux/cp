// Containerised/Auto Compose options, lightweight docker-compose YAML parser, and depends_on topological sorter (src/compose/*).

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import { TcErr } from "./error.cp";
import { StringKV } from "./image.cp";
import { ComposeMode } from "./compose.cp";

/// Options for running Docker Compose inside a `docker:cli` container (src/compose/mod.rs).
pub struct ContainerisedComposeOptions {
    docker_cli_tag: []u8 = [],
    project_directory: ([]u8)? = null,
    docker_socket_path: []u8 = [],
    compose_files: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    env_vars: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,

    pub static fn init(alloc: std.mem.Allocator): ContainerisedComposeOptions! {
        const tag = alloc.dupe(u8, "27-cli")?;
        errdefer alloc.free(tag);
        return ContainerisedComposeOptions{
            docker_cli_tag: tag,
            docker_socket_path: alloc.dupe(u8, "/var/run/docker.sock")?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.docker_cli_tag.len > 0) alloc.free(_.docker_cli_tag);
        if (pd := _.project_directory) alloc.free(pd);
        if (_.docker_socket_path.len > 0) alloc.free(_.docker_socket_path);
        for (f of _.compose_files.items) alloc.free(f);
        _.compose_files.deinit(alloc);
        for (*kv of _.env_vars.items) kv.deinit(alloc);
        _.env_vars.deinit(alloc);
    }

    pub fn setProjectDirectory(*_, alloc: std.mem.Allocator, dir: []const u8): !void {
        if (old := _.project_directory) alloc.free(old);
        _.project_directory = alloc.dupe(u8, dir)?;
    }

    pub fn addFile(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        _.compose_files.append(alloc, alloc.dupe(u8, path)?)?;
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
        if (pn := _.project_name) { alloc.free(pn); _.project_name = null; }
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
    ports: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    environment: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,
    depends_on: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) alloc.free(_.name);
        if (_.image.len > 0) alloc.free(_.image);
        for (p of _.ports.items) alloc.free(p);
        _.ports.deinit(alloc);
        for (*kv of _.environment.items) kv.deinit(alloc);
        _.environment.deinit(alloc);
        for (d of _.depends_on.items) alloc.free(d);
        _.depends_on.deinit(alloc);
    }
}

/// Parsed `docker-compose.yml` service graph with topological startup ordering.
pub struct ComposeFileModel {
    services: std.ArrayList(ComposeServiceSpec) = std.ArrayList(ComposeServiceSpec).empty,

    pub static fn init(): ComposeFileModel { return ComposeFileModel{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*s of _.services.items) s.deinit(alloc);
        _.services.deinit(alloc);
    }

    /// Parse a standard `docker-compose.yml` subset (`services:`, `image:`, `ports:`,
    /// `environment:`, `depends_on:`) into `ComposeFileModel`.
    pub static fn parseYaml(alloc: std.mem.Allocator, yaml: []const u8): ComposeFileModel! {
        let model = ComposeFileModel.init();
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
                model.services.append(alloc, ComposeServiceSpec{
                    name: alloc.dupe(u8, svc_name)?,
                })?;
                current_section = 0;
                continue;
            }

            if (model.services.items.len == 0) continue;
            let svc = &model.services.items[model.services.items.len - 1];

            if (indent == 4) {
                if (startsWith(line, "image:")) {
                    const val = std.mem.trim(u8, line[6..], " \t\"'");
                    if (svc.image.len > 0) alloc.free(svc.image);
                    svc.image = alloc.dupe(u8, val)?;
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
                        svc.ports.append(alloc, alloc.dupe(u8, item)?)?;
                    } else if (current_section == 2) {
                        if (eq := std.mem.indexOfScalar(u8, item, '=')) {
                            svc.environment.append(alloc, StringKV.init(alloc, item[0..eq], item[eq + 1 ..])?)?;
                        }
                    } else if (current_section == 3) {
                        svc.depends_on.append(alloc, alloc.dupe(u8, item)?)?;
                    }
                } else if (current_section == 2) {
                    if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                        const k = std.mem.trim(u8, line[0..colon], " \t");
                        const v = std.mem.trim(u8, line[colon + 1 ..], " \t\"'");
                        if (k.len > 0) svc.environment.append(alloc, StringKV.init(alloc, k, v)?)?;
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
    pub fn startupOrder(alloc: std.mem.Allocator): std.ArrayList([]const u8)! {
        const n = _.services.items.len;
        let in_degree = alloc.alloc(usize, n)?;
        defer alloc.free(in_degree);
        let visited = alloc.alloc(bool, n)?;
        defer alloc.free(visited);
        for (i of 0..n) {
            in_degree[i] = 0;
            visited[i] = false;
        }

        // Count dependencies that exist within this compose file
        for (i of 0..n) {
            for (dep of _.services.items[i].depends_on.items) {
                if (_.indexOfService(dep) != null) {
                    in_degree[i] += 1;
                }
            }
        }

        let order: std.ArrayList([]const u8) = std.ArrayList([]const u8).empty;
        errdefer order.deinit(alloc);

        let progressed = true;
        while (order.items.len < n && progressed) {
            progressed = false;
            for (i of 0..n) {
                if (!visited[i] && in_degree[i] == 0) {
                    visited[i] = true;
                    progressed = true;
                    const svc_name = _.services.items[i].name;
                    order.append(alloc, svc_name)?;
                    // Decrement in-degree of services depending on `svc_name`
                    for (j of 0..n) {
                        if (visited[j]) continue;
                        for (dep of _.services.items[j].depends_on.items) {
                            if (strEq(dep, svc_name) && in_degree[j] > 0) {
                                in_degree[j] -= 1;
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
