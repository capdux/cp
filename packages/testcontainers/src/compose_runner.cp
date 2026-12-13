// Compose environment variable template expansion (${VAR:-default}) and multi-service orchestrator.

const std = @import("std");
import { strEq } from "cap:ascii";
import { TcErr } from "./error.cp";
import { StringKV, ContainerRequest } from "./image.cp";
import { ContainerPort, PortMapping } from "./ports.cp";
import { DockerClient } from "./client.cp";
import { ComposeMode, ComposeStack } from "./compose.cp";
import { ComposeFileModel } from "./compose_ext.cp";

/// Expand `${VAR}` and `${VAR:-default}` placeholders in a Docker Compose string
/// using `env_vars` lookup pairs.
pub fn expandComposeTemplate(alloc: std.mem.Allocator, input: []const u8, env_vars: []const StringKV): ([]u8)! {
    let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '$' && i + 1 < input.len && input[i + 1] == '{') {
            if (close := std.mem.indexOfScalarPos(u8, input, i + 2, '}')) {
                const expr = input[i + 2 .. close];
                let var_name = expr;
                let default_val: []const u8 = "";
                if (def_idx := std.mem.indexOf(u8, expr, ":-")) {
                    var_name = expr[0..def_idx];
                    default_val = expr[def_idx + 2 ..];
                }
                let resolved: []const u8 = default_val;
                for (kv of env_vars) {
                    if (strEq(kv.key, var_name) && kv.value.len > 0) {
                        resolved = kv.value;
                        break;
                    }
                }
                out.appendSlice(alloc, resolved)?;
                i = close + 1;
                continue;
            }
        }
        out.append(alloc, input[i])?;
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Orchestrates launching an entire `ComposeFileModel` onto a `DockerClient`
/// in topological `depends_on` order, automatically creating a project network
/// and wiring exposed/mapped ports and environment variables.
pub struct ComposeOrchestrator {
    client: *DockerClient,

    pub static fn init(client: *DockerClient): ComposeOrchestrator {
        return ComposeOrchestrator{ client: client };
    }

    pub fn upFromYaml(
        *_,
        alloc: std.mem.Allocator,
        project_name: []const u8,
        yaml: []const u8,
        env_overrides: []const StringKV,
    ): ComposeStack! {
        let model = ComposeFileModel.parseYaml(alloc, yaml)?;
        defer model.deinit(alloc);

        let order = model.startupOrder(alloc)?;
        defer order.deinit(alloc);

        const net_name = std.fmt.allocPrint(alloc, "{s}_default", .{project_name})?;
        defer alloc.free(net_name);
        * = _.client.ensureNetwork(alloc, net_name)?;

        let stack = ComposeStack.init(alloc, project_name, .Local, _.client)?;
        errdefer stack.deinit(alloc);

        for (svc_name of order.items) {
            for (svc of model.services.items) {
                if (!strEq(svc.name, svc_name)) continue;
                const expanded_img = expandComposeTemplate(alloc, svc.image, env_overrides)?;
                defer alloc.free(expanded_img);
                let req = ContainerRequest.fromImageRef(alloc, expanded_img)?;
                defer req.deinit(alloc);

                req.setNetwork(alloc, net_name)?;
                for (kv of svc.environment.items) {
                    const exp_val = expandComposeTemplate(alloc, kv.value, env_overrides)?;
                    defer alloc.free(exp_val);
                    req.addEnvVar(alloc, kv.key, exp_val)?;
                }
                for (ps of svc.ports.items) {
                    if (colon := std.mem.indexOfScalar(u8, ps, ':')) {
                        const hp = std.fmt.parseInt(u16, ps[0..colon], 10) catch continue;
                        const cp = ContainerPort.parse(ps[colon + 1 ..]) catch continue;
                        req.addMappedPort(alloc, PortMapping.init(hp, cp))?;
                    } else {
                        const cp = ContainerPort.parse(ps) catch continue;
                        req.addExposedPort(alloc, cp)?;
                    }
                }
                * = stack.startService(alloc, svc.name, &req)?;
                break;
            }
        }
        return stack;
    }
}
