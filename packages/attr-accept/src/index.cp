// Source: npm/attr-accept@4.0.1 (https://github.com/react-dropzone/attr-accept, MIT) | Upstream LOC: 50 -> CP LOC: 57 (114.0%)
import { trim, endsWith, findByte, eqIgnoreCase } from "cap:ascii";

pub struct FileWithType {
    name: string = "";
    type: string = "";
}

fn baseMime(mime: string): string {
    if (slash := findByte(mime, '/', 0)) return mime[0..slash];
    return mime;
}

fn matchType(file_name: string, mime_type: string, base_mime: string, raw_type: string): bool {
    const valid = trim(raw_type);
    if (valid.len == 0) return false;
    if (valid[0] == '.') {
        return valid.len <= file_name.len && eqIgnoreCase(file_name[file_name.len - valid.len ..], valid);
    }
    if (endsWith(valid, "/*")) {
        return eqIgnoreCase(base_mime, baseMime(valid));
    }
    return eqIgnoreCase(mime_type, valid);
}

pub fn accept(file: FileWithType?, accepted_files: string?): bool {
    const f = file orelse return true;
    const raw = accepted_files orelse return true;
    const base_mime = baseMime(f.type);
    let has_any = false;
    let start: usize = 0;
    while (start <= raw.len) {
        const comma = findByte(raw, ',', start) orelse raw.len;
        const token = trim(raw[start..comma]);
        if (token.len > 0) {
            has_any = true;
            if (matchType(f.name, f.type, base_mime, token)) return true;
        }
        if (comma == raw.len) break;
        start = comma + 1;
    }
    return !has_any;
}

pub fn acceptList(file: FileWithType?, accepted_files: []const string): bool {
    const f = file orelse return true;
    const base_mime = baseMime(f.type);
    let has_any = false;
    for (entry of accepted_files) {
        const token = trim(entry);
        if (token.len > 0) {
            has_any = true;
            if (matchType(f.name, f.type, base_mime, token)) return true;
        }
    }
    return !has_any;
}
