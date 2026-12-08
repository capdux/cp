// Script execution, pkg manipulation, config, init, cache, prefix/root, completion, and help commands.
// Ported from npm@12.2.3 (run, exec, start, stop, restart, test, explore, init, pkg, config, get, set,
// edit, cache, prefix, root, completion, help, help-search).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    PackageManifest,
    CommandContext,
    CommandResult,
    indexOfIgnoreCase,
} from "./types.cp";
import { NpmConfig, serializeNpmrc, isSensitiveConfigKey, DEFAULT_CONFIG_DEFS } from "./config.cp";
import { planScriptExecution, buildScriptEnv } from "./lifecycle.cp";
import { isValidPackageName } from "./spec.cp";
import { jsonEscapeAppend } from "./utils.cp";

// ============================================================================
// npm run / start / stop / restart / test / exec / explore
// ============================================================================

pub fn cmdRun(ctx: CommandContext, manifest: PackageManifest, if_present: bool): CommandResult {
    if (ctx.arg_count == 0) {
        let res = CommandResult.success("run", "Available scripts");
        let i: usize = 0;
        while (i < manifest.script_count) {
            let line = LongStr.from("  ");
            line.append(manifest.scripts[i].name.slice());
            line.append("\n    ");
            line.append(manifest.scripts[i].command.slice());
            res.appendLine(line.slice());
            i += 1;
        }
        return res;
    }

    const script_name = ctx.getArg(0);
    const plan = planScriptExecution(manifest, script_name, ctx.local_prefix.slice(), ctx.ignore_scripts);
    if (plan.count == 0 and !ctx.ignore_scripts) {
        if (if_present) {
            return CommandResult.success("run", "Script not present (ignored via --if-present)");
        }
        let msg = LongStr.from("Missing script: \"");
        msg.append(script_name);
        msg.appendByte('"');
        return CommandResult.failure("run", "EUSAGE", msg.slice(), 1);
    }

    let summary = LongStr.from("Executed ");
    summary.appendU64(plan.count);
    summary.append(" lifecycle step(s) for ");
    summary.append(script_name);
    let res = CommandResult.success("run", summary.slice());
    let i: usize = 0;
    while (i < plan.count) {
        let line = LongStr.from("> ");
        line.append(plan.steps[i].package_name.slice());
        line.appendByte('@');
        line.append(plan.steps[i].package_version.slice());
        line.appendByte(' ');
        line.append(plan.steps[i].event.slice());
        line.append("\n> ");
        line.append(plan.steps[i].command.slice());
        res.appendLine(line.slice());
        * = buildScriptEnv(manifest, plan.steps[i].event.slice(), plan.steps[i].command.slice(), ctx.local_prefix.slice());
        i += 1;
    }
    return res;
}

pub fn cmdStart(ctx: CommandContext, manifest: PackageManifest): CommandResult {
    let c = CommandContext.init("start");
    c.local_prefix = ctx.local_prefix;
    c.ignore_scripts = ctx.ignore_scripts;
    * = c.addArg("start");
    let res = cmdRun(c, manifest, false);
    res.command.set("start");
    return res;
}

pub fn cmdStop(ctx: CommandContext, manifest: PackageManifest): CommandResult {
    let c = CommandContext.init("stop");
    c.local_prefix = ctx.local_prefix;
    c.ignore_scripts = ctx.ignore_scripts;
    * = c.addArg("stop");
    let res = cmdRun(c, manifest, false);
    res.command.set("stop");
    return res;
}

pub fn cmdRestart(ctx: CommandContext, manifest: PackageManifest): CommandResult {
    let c = CommandContext.init("restart");
    c.local_prefix = ctx.local_prefix;
    c.ignore_scripts = ctx.ignore_scripts;
    * = c.addArg("restart");
    let res = cmdRun(c, manifest, false);
    res.command.set("restart");
    return res;
}

pub fn cmdTest(ctx: CommandContext, manifest: PackageManifest): CommandResult {
    let c = CommandContext.init("test");
    c.local_prefix = ctx.local_prefix;
    c.ignore_scripts = ctx.ignore_scripts;
    * = c.addArg("test");
    let res = cmdRun(c, manifest, false);
    res.command.set("test");
    return res;
}

pub fn cmdExec(ctx: CommandContext, manifest: PackageManifest): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("exec", "EMISSINGARG", "Usage: npm exec -- <pkg>[@<version>] [args...]", 1);
    }
    const target_bin = ctx.getArg(0);
    // Check if target_bin is declared in local manifest.bins
    let bin_path: []const u8 = "";
    let i: usize = 0;
    while (i < manifest.bin_count) {
        if (manifest.bins[i].name.eql(target_bin)) {
            bin_path = manifest.bins[i].path.slice();
            break;
        }
        i += 1;
    }
    let summary = LongStr.from("exec ");
    summary.append(target_bin);
    if (bin_path.len > 0) {
        summary.append(" (local bin: ");
        summary.append(bin_path);
        summary.appendByte(')');
    }
    let res = CommandResult.success("exec", summary.slice());
    res.appendLine(summary.slice());
    return res;
}

pub fn cmdExplore(ctx: CommandContext): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("explore", "EMISSINGARG", "Usage: npm explore <pkg> [ -- <command> ]", 1);
    }
    let msg = LongStr.from("Exploring ");
    msg.append(ctx.local_prefix.slice());
    msg.append("/node_modules/");
    msg.append(ctx.getArg(0));
    let res = CommandResult.success("explore", msg.slice());
    res.appendLine(msg.slice());
    return res;
}

// ============================================================================
// npm init
// ============================================================================

/// Generates a valid `package.json` JSON document using `npm init` defaults.
pub fn generateInitPackageJson(name: []const u8, cfg: NpmConfig, out: *HugeStr) {
    out.clear();
    const ver = cfg.getOrDefault("init-version", "1.0.0");
    const lic = cfg.getOrDefault("init-license", "ISC");
    const mod_type = cfg.getOrDefault("init-type", "commonjs");
    const author = cfg.getOrDefault("init-author-name", "");

    out.append("{\n  \"name\": \"");
    jsonEscapeAppend(name, out);
    out.append("\",\n  \"version\": \"");
    jsonEscapeAppend(ver, out);
    out.append("\",\n  \"description\": \"\",\n  \"main\": \"index.js\",\n  \"type\": \"");
    jsonEscapeAppend(mod_type, out);
    out.append("\",\n  \"scripts\": {\n    \"test\": \"echo \\\"Error: no test specified\\\" && exit 1\"\n  },\n  \"keywords\": [],\n  \"author\": \"");
    jsonEscapeAppend(author, out);
    out.append("\",\n  \"license\": \"");
    jsonEscapeAppend(lic, out);
    out.append("\"\n}\n");
}

pub fn cmdInit(ctx: CommandContext, cfg: NpmConfig, dir_name: []const u8): CommandResult {
    const pkg_name = if (ctx.arg_count > 0) ctx.getArg(0) else dir_name;
    if (!isValidPackageName(pkg_name)) {
        return CommandResult.failure("init", "EINVALIDPACKAGENAME", "Invalid package name for npm init", 1);
    }
    let res = CommandResult.success("init", "Wrote package.json");
    generateInitPackageJson(pkg_name, cfg, &res.output);
    return res;
}

// ============================================================================
// npm pkg (get / set / delete / fix)
// ============================================================================

pub fn cmdPkg(ctx: CommandContext, manifest: *PackageManifest): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("pkg", "EMISSINGARG", "Usage: npm pkg <get|set|delete|fix> [args...]", 1);
    }
    const sub = ctx.getArg(0);

    if (std.mem.eql(u8, sub, "get")) {
        const key = if (ctx.arg_count >= 2) ctx.getArg(1) else "name";
        let val = LongStr{};
        if (std.mem.eql(u8, key, "name")) val.set(manifest.name.slice())
        else if (std.mem.eql(u8, key, "version")) val.set(manifest.version.slice())
        else if (std.mem.eql(u8, key, "description")) val.set(manifest.description.slice())
        else if (std.mem.eql(u8, key, "license")) val.set(manifest.license.slice())
        else if (std.mem.eql(u8, key, "main")) val.set(manifest.main.slice())
        else if (std.mem.startsWith(u8, key, "scripts.")) {
            if (sc := manifest.getScript(key[8..])) val.set(sc);
        } else if (std.mem.startsWith(u8, key, "dependencies.")) {
            if (dep := manifest.findDep(key[13..])) val.set(dep.spec.slice());
        }
        let res = CommandResult.success("pkg", val.slice());
        res.appendLine(val.slice());
        return res;
    }

    if (std.mem.eql(u8, sub, "set")) {
        if (ctx.arg_count < 2) {
            return CommandResult.failure("pkg", "EMISSINGARG", "Usage: npm pkg set <key>=<value>", 1);
        }
        const pair = ctx.getArg(1);
        const eq = std.mem.indexOfScalar(u8, pair, '=') orelse {
            return CommandResult.failure("pkg", "EUSAGE", "Expected key=value pair for npm pkg set", 1);
        };
        const key = pair[0..eq];
        const val = pair[eq + 1 ..];
        if (!ctx.dry_run) {
            if (std.mem.eql(u8, key, "name")) manifest.name.set(val)
            else if (std.mem.eql(u8, key, "version")) manifest.version.set(val)
            else if (std.mem.eql(u8, key, "description")) manifest.description.set(val)
            else if (std.mem.eql(u8, key, "license")) manifest.license.set(val)
            else if (std.mem.eql(u8, key, "main")) manifest.main.set(val)
            else if (std.mem.startsWith(u8, key, "scripts.")) * = manifest.addScript(key[8..], val)
            else if (std.mem.startsWith(u8, key, "dependencies.")) * = manifest.addDep(key[13..], val, .prod);
        }
        let res = CommandResult.success("pkg", "Updated package.json");
        res.changed_count = 1;
        res.appendLine(pair);
        return res;
    }

    if (std.mem.eql(u8, sub, "delete")) {
        if (ctx.arg_count < 2) {
            return CommandResult.failure("pkg", "EMISSINGARG", "Usage: npm pkg delete <key>", 1);
        }
        const key = ctx.getArg(1);
        if (!ctx.dry_run) {
            if (std.mem.eql(u8, key, "description")) manifest.description.clear()
            else if (std.mem.eql(u8, key, "license")) manifest.license.clear()
            else if (std.mem.startsWith(u8, key, "dependencies.")) * = manifest.removeDep(key[13..]);
        }
        let res = CommandResult.success("pkg", "Deleted field from package.json");
        res.changed_count = 1;
        res.appendLine(key);
        return res;
    }

    if (std.mem.eql(u8, sub, "fix")) {
        let fixed: usize = 0;
        if (manifest.license.isEmpty()) {
            if (!ctx.dry_run) manifest.license.set("ISC");
            fixed += 1;
        }
        let res = CommandResult.success("pkg", "Normalized package.json");
        res.changed_count = fixed;
        return res;
    }

    return CommandResult.failure("pkg", "EUSAGE", "Unknown pkg subcommand (expected get, set, delete, or fix)", 1);
}

// ============================================================================
// npm config / get / set / edit / cache / prefix / root / completion / help / help-search
// ============================================================================

pub fn cmdConfig(ctx: CommandContext, cfg: *NpmConfig): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("config", "EMISSINGARG", "Usage: npm config <set|get|delete|list|edit|fix>", 1);
    }
    const sub = ctx.getArg(0);

    if (std.mem.eql(u8, sub, "get")) {
        const key = if (ctx.arg_count >= 2) ctx.getArg(1) else "registry";
        const val = cfg.get(key) orelse "undefined";
        const display = if (isSensitiveConfigKey(key)) "(protected)" else val;
        let res = CommandResult.success("config", display);
        res.appendLine(display);
        return res;
    }

    if (std.mem.eql(u8, sub, "set")) {
        if (ctx.arg_count < 2) {
            return CommandResult.failure("config", "EMISSINGARG", "Usage: npm config set <key>=<value>", 1);
        }
        const arg1 = ctx.getArg(1);
        if (eq := std.mem.indexOfScalar(u8, arg1, '=')) {
            if (!ctx.dry_run) * = cfg.set(arg1[0..eq], arg1[eq + 1 ..]);
        } else if (ctx.arg_count >= 3) {
            if (!ctx.dry_run) * = cfg.set(arg1, ctx.getArg(2));
        } else {
            return CommandResult.failure("config", "EUSAGE", "Missing value for npm config set", 1);
        }
        let res = CommandResult.success("config", "Updated config");
        res.changed_count = 1;
        return res;
    }

    if (std.mem.eql(u8, sub, "delete") or std.mem.eql(u8, sub, "rm")) {
        if (ctx.arg_count < 2) {
            return CommandResult.failure("config", "EMISSINGARG", "Usage: npm config delete <key>", 1);
        }
        if (!ctx.dry_run) * = cfg.delete(ctx.getArg(1));
        return CommandResult.success("config", "Deleted config key");
    }

    if (std.mem.eql(u8, sub, "list") or std.mem.eql(u8, sub, "ls")) {
        let res = CommandResult.success("config", "Listed config");
        serializeNpmrc(cfg.*, false, &res.output);
        return res;
    }

    if (std.mem.eql(u8, sub, "fix") or std.mem.eql(u8, sub, "edit")) {
        return CommandResult.success("config", "Config operation completed");
    }

    return CommandResult.failure("config", "EUSAGE", "Unknown config subcommand", 1);
}

pub fn cmdGet(ctx: CommandContext, cfg: *NpmConfig): CommandResult {
    let c = CommandContext.init("get");
    const key = ctx.getArg(0);
    * = c.addArg("get");
    if (key.len > 0) * = c.addArg(key);
    let res = cmdConfig(c, cfg);
    res.command.set("get");
    return res;
}

pub fn cmdSet(ctx: CommandContext, cfg: *NpmConfig): CommandResult {
    let c = CommandContext.init("set");
    c.dry_run = ctx.dry_run;
    const k = ctx.getArg(0);
    const v = ctx.getArg(1);
    * = c.addArg("set");
    if (k.len > 0) * = c.addArg(k);
    if (v.len > 0) * = c.addArg(v);
    let res = cmdConfig(c, cfg);
    res.command.set("set");
    return res;
}

pub fn cmdEdit(ctx: CommandContext, cfg: NpmConfig): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("edit", "EMISSINGARG", "Usage: npm edit <pkg>", 1);
    }
    const editor = cfg.getOrDefault("editor", "vi");
    let msg = LongStr.from(editor);
    msg.appendByte(' ');
    msg.append(ctx.local_prefix.slice());
    msg.append("/node_modules/");
    msg.append(ctx.getArg(0));
    let res = CommandResult.success("edit", msg.slice());
    res.appendLine(msg.slice());
    return res;
}

pub fn cmdCache(ctx: CommandContext): CommandResult {
    const sub = if (ctx.arg_count > 0) ctx.getArg(0) else "verify";
    if (std.mem.eql(u8, sub, "clean")) {
        if (!ctx.force) {
            return CommandResult.failure("cache", "EUSAGE", "As of npm@5, the npm cache self-heals. Pass --force to clear cache.", 1);
        }
        return CommandResult.success("cache", "Cache cleared");
    }
    if (std.mem.eql(u8, sub, "verify") or std.mem.eql(u8, sub, "ls") or std.mem.eql(u8, sub, "add") or std.mem.eql(u8, sub, "npx")) {
        let msg = LongStr.from("Cache ");
        msg.append(sub);
        msg.append(" completed at ");
        msg.append(ctx.cache_dir.slice());
        let res = CommandResult.success("cache", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }
    return CommandResult.failure("cache", "EUSAGE", "Usage: npm cache <add|clean|ls|verify|npx>", 1);
}

pub fn cmdPrefix(ctx: CommandContext): CommandResult {
    const p = if (ctx.global_mode) ctx.global_prefix.slice() else ctx.local_prefix.slice();
    let res = CommandResult.success("prefix", p);
    res.appendLine(p);
    return res;
}

pub fn cmdRoot(ctx: CommandContext): CommandResult {
    let p = PathStr.from(if (ctx.global_mode) ctx.global_prefix.slice() else ctx.local_prefix.slice());
    if (!std.mem.endsWith(u8, p.slice(), "/")) p.appendByte('/');
    p.append("node_modules");
    let res = CommandResult.success("root", p.slice());
    res.appendLine(p.slice());
    return res;
}

pub fn cmdCompletion(ctx: CommandContext): CommandResult {
    let res = CommandResult.success("completion", "Generated shell completion script");
    res.appendLine("###-begin-npm-completion-###");
    res.appendLine("_npm_completion() {");
    res.appendLine("  local si=\"$IFS\"");
    res.appendLine("  IFS=$'\\n' COMPREPLY=($(COMP_CWORD=\"$COMP_CWORD\" COMP_LINE=\"$COMP_LINE\" COMP_POINT=\"$COMP_POINT\" npm completion -- \"${COMP_WORDS[@]}\" 2>/dev/null))");
    res.appendLine("  IFS=\"$si\"");
    res.appendLine("}");
    res.appendLine("complete -o default -F _npm_completion npm");
    res.appendLine("###-end-npm-completion-###");
    * = ctx;
    return res;
}

pub fn cmdHelpSearch(ctx: CommandContext): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("help-search", "EMISSINGARG", "Usage: npm help-search <text>", 1);
    }
    const query = ctx.getArg(0);
    let hits: usize = 0;
    let res = CommandResult.success("help-search", "Searched documentation");
    let i: usize = 0;
    while (i < DEFAULT_CONFIG_DEFS.len) {
        const def = DEFAULT_CONFIG_DEFS[i];
        if (indexOfIgnoreCase(def.key, query) != null or indexOfIgnoreCase(def.description, query) != null) {
            hits += 1;
            let line = LongStr.from(def.key);
            line.append(": ");
            line.append(def.description);
            res.appendLine(line.slice());
        }
        i += 1;
    }
    if (hits == 0) res.appendLine("No results for search query.");
    return res;
}
