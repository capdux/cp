// Pure-CP `package.json` JSON parser, normalizer, and serializer.
// Ported from npm@12.2.3 (@npmcli/package-json, read-package-json-fast, normalize-package-data).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    DepType,
    PackageManifest,
    AccessLevel,
    accessLevelName,
    parseAccessLevel,
    trimAscii,
} from "./types.cp";
import { jsonEscapeAppend } from "./utils.cp";

pub struct ManifestParseResult {
    pub manifest: PackageManifest = PackageManifest{},
    pub ok: bool = false,
    pub error_msg: LongStr = LongStr{},
}

fn skipWs(src: []const u8, pos: *usize) {
    while (pos.* < src.len) {
        const c = src[pos.*];
        if (c == ' ' or c == '\t' or c == '\r' or c == '\n') {
            pos.* += 1;
        } else {
            break;
        }
    }
}

fn parseJsonString(src: []const u8, pos: *usize, out: *LongStr): bool {
    skipWs(src, pos);
    if (pos.* >= src.len or src[pos.*] != '"') return false;
    pos.* += 1;
    out.clear();
    while (pos.* < src.len) {
        const c = src[pos.*];
        if (c == '"') {
            pos.* += 1;
            return true;
        }
        if (c == '\\' and pos.* + 1 < src.len) {
            pos.* += 1;
            const esc = src[pos.*];
            switch (esc) {
                '"' => out.appendByte('"'),
                '\\' => out.appendByte('\\'),
                '/' => out.appendByte('/'),
                'n' => out.appendByte('\n'),
                'r' => out.appendByte('\r'),
                't' => out.appendByte('\t'),
                else => out.appendByte(esc),
            }
            pos.* += 1;
        } else {
            out.appendByte(c);
            pos.* += 1;
        }
    }
    return false;
}

fn skipJsonValue(src: []const u8, pos: *usize): bool {
    skipWs(src, pos);
    if (pos.* >= src.len) return false;
    const c = src[pos.*];
    if (c == '"') {
        let tmp = LongStr{};
        return parseJsonString(src, pos, &tmp);
    }
    if (c == '{' or c == '[') {
        const open_ch = c;
        const close_ch: u8 = if (c == '{') '}' else ']';
        let depth: usize = 1;
        pos.* += 1;
        let in_str = false;
        while (pos.* < src.len and depth > 0) {
            const ch = src[pos.*];
            if (in_str) {
                if (ch == '\\' and pos.* + 1 < src.len) {
                    pos.* += 2;
                    continue;
                }
                if (ch == '"') in_str = false;
            } else {
                if (ch == '"') in_str = true
                else if (ch == open_ch) depth += 1
                else if (ch == close_ch) depth -= 1;
            }
            pos.* += 1;
        }
        return depth == 0;
    }
    // Primitive (true, false, null, number)
    while (pos.* < src.len) {
        const ch = src[pos.*];
        if (ch == ',' or ch == '}' or ch == ']' or ch == ' ' or ch == '\t' or ch == '\r' or ch == '\n') break;
        pos.* += 1;
    }
    return true;
}

fn parseJsonBool(src: []const u8, pos: *usize): bool? {
    skipWs(src, pos);
    if (std.mem.startsWith(u8, src[pos.*..], "true")) {
        pos.* += 4;
        return true;
    }
    if (std.mem.startsWith(u8, src[pos.*..], "false")) {
        pos.* += 5;
        return false;
    }
    return null;
}

fn parseDepsObject(src: []const u8, pos: *usize, dep_type: DepType, m: *PackageManifest): bool {
    skipWs(src, pos);
    if (pos.* >= src.len or src[pos.*] != '{') return skipJsonValue(src, pos);
    pos.* += 1;
    let k = LongStr{};
    let v = LongStr{};
    while (pos.* < src.len) {
        skipWs(src, pos);
        if (pos.* < src.len and src[pos.*] == '}') {
            pos.* += 1;
            return true;
        }
        if (!parseJsonString(src, pos, &k)) return false;
        skipWs(src, pos);
        if (pos.* >= src.len or src[pos.*] != ':') return false;
        pos.* += 1;
        if (!parseJsonString(src, pos, &v)) {
            if (!skipJsonValue(src, pos)) return false;
        } else {
            * = m.addDep(k.slice(), v.slice(), dep_type);
        }
        skipWs(src, pos);
        if (pos.* < src.len and src[pos.*] == ',') pos.* += 1;
    }
    return false;
}

fn parseStringMap(src: []const u8, pos: *usize, mode: u8, m: *PackageManifest): bool {
    // mode: 0 = scripts, 1 = bin, 2 = engines
    skipWs(src, pos);
    if (pos.* >= src.len or src[pos.*] != '{') return skipJsonValue(src, pos);
    pos.* += 1;
    let k = LongStr{};
    let v = LongStr{};
    while (pos.* < src.len) {
        skipWs(src, pos);
        if (pos.* < src.len and src[pos.*] == '}') {
            pos.* += 1;
            return true;
        }
        if (!parseJsonString(src, pos, &k)) return false;
        skipWs(src, pos);
        if (pos.* >= src.len or src[pos.*] != ':') return false;
        pos.* += 1;
        if (parseJsonString(src, pos, &v)) {
            if (mode == 0) * = m.addScript(k.slice(), v.slice())
            else if (mode == 1) * = m.addBin(k.slice(), v.slice())
            else if (mode == 2) * = m.addEngine(k.slice(), v.slice());
        } else {
            if (!skipJsonValue(src, pos)) return false;
        }
        skipWs(src, pos);
        if (pos.* < src.len and src[pos.*] == ',') pos.* += 1;
    }
    return false;
}

fn parseStringArray(src: []const u8, pos: *usize, mode: u8, m: *PackageManifest): bool {
    // mode: 0 = workspaces, 1 = keywords, 2 = files, 3 = os, 4 = cpu
    skipWs(src, pos);
    if (pos.* >= src.len or src[pos.*] != '[') return skipJsonValue(src, pos);
    pos.* += 1;
    let item = LongStr{};
    while (pos.* < src.len) {
        skipWs(src, pos);
        if (pos.* < src.len and src[pos.*] == ']') {
            pos.* += 1;
            return true;
        }
        if (parseJsonString(src, pos, &item)) {
            if (mode == 0) * = m.addWorkspace(item.slice())
            else if (mode == 1) * = m.addKeyword(item.slice())
            else if (mode == 2) * = m.addFilePattern(item.slice())
            else if (mode == 3) * = m.addOs(item.slice())
            else if (mode == 4) * = m.addCpu(item.slice());
        } else {
            if (!skipJsonValue(src, pos)) return false;
        }
        skipWs(src, pos);
        if (pos.* < src.len and src[pos.*] == ',') pos.* += 1;
    }
    return false;
}

/// Parses a `package.json` JSON string into a `PackageManifest`.
pub fn parsePackageJson(json_text: []const u8): ManifestParseResult {
    let res = ManifestParseResult{};
    let pos: usize = 0;
    skipWs(json_text, &pos);
    if (pos >= json_text.len or json_text[pos] != '{') {
        res.error_msg.set("Expected JSON object at root of package.json");
        return res;
    }
    pos += 1;

    let key = LongStr{};
    let val = LongStr{};
    while (pos < json_text.len) {
        skipWs(json_text, &pos);
        if (pos < json_text.len and json_text[pos] == '}') {
            res.ok = true;
            normalizePackageManifest(&res.manifest);
            return res;
        }
        if (!parseJsonString(json_text, &pos, &key)) {
            res.error_msg.set("Expected property name string in package.json");
            return res;
        }
        skipWs(json_text, &pos);
        if (pos >= json_text.len or json_text[pos] != ':') {
            res.error_msg.set("Expected ':' after property name in package.json");
            return res;
        }
        pos += 1;
        skipWs(json_text, &pos);

        const k = key.slice();
        if (std.mem.eql(u8, k, "name")) {
            if (!parseJsonString(json_text, &pos, &val)) return res;
            res.manifest.name.set(val.slice());
        } else if (std.mem.eql(u8, k, "version")) {
            if (!parseJsonString(json_text, &pos, &val)) return res;
            res.manifest.version.set(val.slice());
        } else if (std.mem.eql(u8, k, "description")) {
            if (parseJsonString(json_text, &pos, &val)) res.manifest.description = val
            else * = skipJsonValue(json_text, &pos);
        } else if (std.mem.eql(u8, k, "main")) {
            if (parseJsonString(json_text, &pos, &val)) res.manifest.main.set(val.slice())
            else * = skipJsonValue(json_text, &pos);
        } else if (std.mem.eql(u8, k, "type")) {
            if (parseJsonString(json_text, &pos, &val)) res.manifest.module_type.set(val.slice())
            else * = skipJsonValue(json_text, &pos);
        } else if (std.mem.eql(u8, k, "license")) {
            if (parseJsonString(json_text, &pos, &val)) res.manifest.license.set(val.slice())
            else * = skipJsonValue(json_text, &pos);
        } else if (std.mem.eql(u8, k, "homepage")) {
            if (parseJsonString(json_text, &pos, &val)) res.manifest.homepage = val
            else * = skipJsonValue(json_text, &pos);
        } else if (std.mem.eql(u8, k, "private")) {
            if (b := parseJsonBool(json_text, &pos)) res.manifest.is_private = b
            else * = skipJsonValue(json_text, &pos);
        } else if (std.mem.eql(u8, k, "dependencies")) {
            if (!parseDepsObject(json_text, &pos, .prod, &res.manifest)) return res;
        } else if (std.mem.eql(u8, k, "devDependencies")) {
            if (!parseDepsObject(json_text, &pos, .dev, &res.manifest)) return res;
        } else if (std.mem.eql(u8, k, "optionalDependencies")) {
            if (!parseDepsObject(json_text, &pos, .optional, &res.manifest)) return res;
        } else if (std.mem.eql(u8, k, "peerDependencies")) {
            if (!parseDepsObject(json_text, &pos, .peer, &res.manifest)) return res;
        } else if (std.mem.eql(u8, k, "scripts")) {
            if (!parseStringMap(json_text, &pos, 0, &res.manifest)) return res;
        } else if (std.mem.eql(u8, k, "bin")) {
            if (pos < json_text.len and json_text[pos] == '"') {
                if (parseJsonString(json_text, &pos, &val)) {
                    const bname = res.manifest.unscopedName();
                    * = res.manifest.addBin(if (bname.len > 0) bname else "cli", val.slice());
                }
            } else {
                if (!parseStringMap(json_text, &pos, 1, &res.manifest)) return res;
            }
        } else if (std.mem.eql(u8, k, "engines")) {
            if (!parseStringMap(json_text, &pos, 2, &res.manifest)) return res;
        } else if (std.mem.eql(u8, k, "workspaces")) {
            if (!parseStringArray(json_text, &pos, 0, &res.manifest)) return res;
        } else if (std.mem.eql(u8, k, "keywords")) {
            if (!parseStringArray(json_text, &pos, 1, &res.manifest)) return res;
        } else if (std.mem.eql(u8, k, "files")) {
            if (!parseStringArray(json_text, &pos, 2, &res.manifest)) return res;
        } else if (std.mem.eql(u8, k, "os")) {
            if (!parseStringArray(json_text, &pos, 3, &res.manifest)) return res;
        } else if (std.mem.eql(u8, k, "cpu")) {
            if (!parseStringArray(json_text, &pos, 4, &res.manifest)) return res;
        } else {
            if (!skipJsonValue(json_text, &pos)) {
                res.error_msg.set("Malformed JSON value in package.json");
                return res;
            }
        }

        skipWs(json_text, &pos);
        if (pos < json_text.len and json_text[pos] == ',') pos += 1;
    }

    res.error_msg.set("Unterminated JSON object in package.json");
    return res;
}

/// Normalizes a `PackageManifest` (mirrors `normalize-package-data`).
pub fn normalizePackageManifest(m: *PackageManifest) {
    if (m.module_type.isEmpty()) m.module_type.set("commonjs");
    // Strip leading "./" from bin paths
    let i: usize = 0;
    while (i < m.bin_count) {
        const bp = m.bins[i].path.slice();
        if (std.mem.startsWith(u8, bp, "./")) {
            let trimmed = MedStr.from(bp[2..]);
            m.bins[i].path = trimmed;
        }
        i += 1;
    }
}

/// Serializes a `PackageManifest` back to formatted `package.json` JSON.
pub fn serializePackageJson(m: PackageManifest, out: *HugeStr) {
    out.clear();
    out.append("{\n  \"name\": \"");
    jsonEscapeAppend(m.name.slice(), out);
    out.append("\",\n  \"version\": \"");
    jsonEscapeAppend(m.version.slice(), out);
    out.appendByte('"');
    if (!m.description.isEmpty()) {
        out.append(",\n  \"description\": \"");
        jsonEscapeAppend(m.description.slice(), out);
        out.appendByte('"');
    }
    if (!m.main.isEmpty()) {
        out.append(",\n  \"main\": \"");
        jsonEscapeAppend(m.main.slice(), out);
        out.appendByte('"');
    }
    if (!m.license.isEmpty()) {
        out.append(",\n  \"license\": \"");
        jsonEscapeAppend(m.license.slice(), out);
        out.appendByte('"');
    }
    if (m.is_private) {
        out.append(",\n  \"private\": true");
    }
    if (m.script_count > 0) {
        out.append(",\n  \"scripts\": {\n");
        let i: usize = 0;
        while (i < m.script_count) {
            if (i > 0) out.append(",\n");
            out.append("    \"");
            jsonEscapeAppend(m.scripts[i].name.slice(), out);
            out.append("\": \"");
            jsonEscapeAppend(m.scripts[i].command.slice(), out);
            out.appendByte('"');
            i += 1;
        }
        out.append("\n  }");
    }
    serializeDepSection(m, .prod, "dependencies", out);
    serializeDepSection(m, .dev, "devDependencies", out);
    serializeDepSection(m, .optional, "optionalDependencies", out);
    serializeDepSection(m, .peer, "peerDependencies", out);
    out.append("\n}\n");
}

fn serializeDepSection(m: PackageManifest, dt: DepType, field_name: []const u8, out: *HugeStr) {
    if (m.countDepsByType(dt) == 0) return;
    out.append(",\n  \"");
    out.append(field_name);
    out.append("\": {\n");
    let first = true;
    let i: usize = 0;
    while (i < m.dep_count) {
        if (m.deps[i].dep_type == dt) {
            if (!first) out.append(",\n");
            first = false;
            out.append("    \"");
            jsonEscapeAppend(m.deps[i].name.slice(), out);
            out.append("\": \"");
            jsonEscapeAppend(m.deps[i].spec.slice(), out);
            out.appendByte('"');
        }
        i += 1;
    }
    out.append("\n  }");
}
