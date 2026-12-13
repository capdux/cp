// packages/utoipa-gen/src/openapi_compat.cp — OpenAPI 3.0.3 <-> 3.1.0 compatibility & YAML/PrettyJSON formatter
// Handles OpenAPI 3.0 vs 3.1 nullable/exclusiveMin/const transformations and pretty JSON/YAML output

import { Vec } from "cap:collections";
import { TextBuf, strEq, strStartsWith } from "./text_buf.cp";
import { OpenApiVersion } from "./openapi_info_server.cp";

/// Pretty-prints a compact JSON string with configurable indentation spaces into `out`.
pub fn formatPrettyJson(compact_json: string, indent_step: usize, out: *TextBuf) {
    out.clear();
    let depth: usize = 0;
    let in_str = false;
    let i: usize = 0;
    while (i < compact_json.len) {
        let c = compact_json[i];
        if (in_str) {
            out.pushByte(c);
            if (c == 92 && i + 1 < compact_json.len) {
                i += 1;
                out.pushByte(compact_json[i]);
            } else if (c == 34) {
                in_str = false;
            }
            i += 1;
            continue;
        }
        if (c == 34) {
            in_str = true;
            out.pushByte(c);
        } else if (c == 123 || c == 91) {
            out.pushByte(c);
            // Peek if immediately closed (`{}` or `[]`)
            if (i + 1 < compact_json.len && ((c == 123 && compact_json[i + 1] == 125) || (c == 91 && compact_json[i + 1] == 93))) {
                i += 1;
                out.pushByte(compact_json[i]);
            } else {
                depth += 1;
                out.pushByte(10);
                out.pushIndent(depth * indent_step);
            }
        } else if (c == 125 || c == 93) {
            if (depth > 0) {
                depth -= 1;
            }
            out.pushByte(10);
            out.pushIndent(depth * indent_step);
            out.pushByte(c);
        } else if (c == 44) {
            out.pushByte(44);
            out.pushByte(10);
            out.pushIndent(depth * indent_step);
            // Skip single trailing space after comma in compact JSON
            if (i + 1 < compact_json.len && compact_json[i + 1] == 32) {
                i += 1;
            }
        } else {
            out.pushByte(c);
        }
        i += 1;
    }
}

/// Downgrades OpenAPI 3.1 type arrays (`"type": ["string", "null"]`) into OpenAPI 3.0.3
/// (`"type": "string", "nullable": true`) into `out`.
pub fn downgradeNullableTo30(json_31: string, out: *TextBuf) {
    out.clear();
    let i: usize = 0;
    let needle = "\"type\": [";
    while (i < json_31.len) {
        if (i + needle.len <= json_31.len && strEq(json_31[i..i + needle.len], needle)) {
            // Scan to closing `]`
            let end = i + needle.len;
            while (end < json_31.len && json_31[end] != 93) {
                end += 1;
            }
            if (end < json_31.len) {
                let inner = json_31[i + needle.len..end];
                // Check for `"<prim>", "null"`
                let comma: usize? = null;
                let k: usize = 0;
                while (k < inner.len) {
                    if (inner[k] == 44) { comma = k; break; }
                    k += 1;
                }
                if (cm := comma) {
                    let first_tok = inner[0..cm];
                    let second_tok = inner[cm + 1..inner.len];
                    if (strEq(second_tok, " \"null\"") || strEq(second_tok, "\"null\"")) {
                        out.pushStr("\"type\": ");
                        out.pushStr(first_tok);
                        out.pushStr(", \"nullable\": true");
                        i = end + 1;
                        continue;
                    }
                }
            }
        }
        out.pushByte(json_31[i]);
        i += 1;
    }
}

/// Checks whether a generated JSON document is balanced (matching `{}` and `[]` and closed strings).
pub fn verifyBalancedJson(json_str: string): bool {
    let brace_depth: isize = 0;
    let bracket_depth: isize = 0;
    let in_str = false;
    let i: usize = 0;
    while (i < json_str.len) {
        let c = json_str[i];
        if (in_str) {
            if (c == 92 && i + 1 < json_str.len) {
                i += 2;
                continue;
            }
            if (c == 34) {
                in_str = false;
            }
            i += 1;
            continue;
        }
        if (c == 34) { in_str = true; }
        else if (c == 123) { brace_depth += 1; }
        else if (c == 125) { brace_depth -= 1; if (brace_depth < 0) { return false; } }
        else if (c == 91) { bracket_depth += 1; }
        else if (c == 93) { bracket_depth -= 1; if (bracket_depth < 0) { return false; } }
        i += 1;
    }
    return !in_str && brace_depth == 0 && bracket_depth == 0;
}
