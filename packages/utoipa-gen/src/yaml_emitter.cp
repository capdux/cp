// packages/utoipa-gen/src/yaml_emitter.cp — OpenAPI YAML 1.2 serializer from JsonDoc
// Emits clean, readable OpenAPI 3.1 YAML directly from parsed/generated JSON AST

import { TextBuf, strEq } from "./text_buf.cp";
import { JsonDoc, JsonKind } from "./json_ast.cp";

/// Returns true if a YAML scalar string must be double-quoted to avoid YAML 1.2 ambiguity.
pub fn yamlNeedsQuoting(s: string): bool {
    if (s.len == 0) { return true; }
    if (strEq(s, "true") || strEq(s, "false") || strEq(s, "null") || strEq(s, "~")
        || strEq(s, "yes") || strEq(s, "no") || strEq(s, "on") || strEq(s, "off")) {
        return true;
    }
    let first = s[0];
    if (first == 32 || first == 45 || first == 58 || first == 63 || first == 91 || first == 123
        || first == 35 || first == 38 || first == 42 || first == 33 || first == 124 || first == 62
        || first == 39 || first == 34 || first == 37 || first == 64 || first == 96) {
        return true;
    }
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c == 10 || c == 13 || c == 58 || c == 35 || c == 9) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Writes a YAML scalar string (bare or double-quoted) into `out`.
pub fn pushYamlScalar(s: string, out: *TextBuf) {
    if (yamlNeedsQuoting(s)) {
        out.pushJsonString(s);
    } else {
        out.pushStr(s);
    }
}

/// Recursively emits a `JsonDoc` node as YAML 1.2 into `out`.
pub fn emitJsonNodeAsYaml(doc: JsonDoc, idx: usize, indent: usize, out: *TextBuf) {
    if (idx >= doc.nodes.len) {
        out.pushLine("null");
        return;
    }
    let node = doc.nodes.data[idx];
    match (node.kind) {
        JsonKind.Null => out.pushLine("null"),
        JsonKind.Bool => {
            out.pushBool(node.bool_val);
            out.pushByte(10);
        },
        JsonKind.Int => {
            out.pushI64(node.int_val);
            out.pushByte(10);
        },
        JsonKind.String => {
            pushYamlScalar(node.str_val, out);
            out.pushByte(10);
        },
        JsonKind.Array => {
            if (node.array_items.len == 0) {
                out.pushLine("[]");
                return;
            }
            let i: usize = 0;
            while (i < node.array_items.len) {
                let item_idx = node.array_items.data[i];
                let item_kind = doc.nodes.data[item_idx].kind;
                out.pushIndent(indent);
                if (item_kind == JsonKind.Object || item_kind == JsonKind.Array) {
                    out.pushLine("-");
                    emitJsonNodeAsYaml(doc, item_idx, indent + 2, out);
                } else {
                    out.pushStr("- ");
                    emitJsonNodeAsYaml(doc, item_idx, indent + 2, out);
                }
                i += 1;
            }
        },
        JsonKind.Object => {
            if (node.object_members.len == 0) {
                out.pushLine("{}");
                return;
            }
            let i: usize = 0;
            while (i < node.object_members.len) {
                let mem = node.object_members.data[i];
                let val_kind = doc.nodes.data[mem.value_idx].kind;
                out.pushIndent(indent);
                pushYamlScalar(mem.key, out);
                if (val_kind == JsonKind.Object) {
                    if (doc.nodes.data[mem.value_idx].object_members.len == 0) {
                        out.pushLine(": {}");
                    } else {
                        out.pushLine(":");
                        emitJsonNodeAsYaml(doc, mem.value_idx, indent + 2, out);
                    }
                } else if (val_kind == JsonKind.Array) {
                    if (doc.nodes.data[mem.value_idx].array_items.len == 0) {
                        out.pushLine(": []");
                    } else {
                        out.pushLine(":");
                        emitJsonNodeAsYaml(doc, mem.value_idx, indent + 2, out);
                    }
                } else {
                    out.pushStr(": ");
                    emitJsonNodeAsYaml(doc, mem.value_idx, indent + 2, out);
                }
                i += 1;
            }
        },
    }
}

/// Converts a valid OpenAPI JSON document string directly into YAML 1.2 into `out`.
/// Returns true on success, false if JSON parsing failed.
pub fn convertJsonToYaml(json_str: string, out: *TextBuf): bool {
    out.clear();
    let doc = JsonDoc.parse(json_str);
    defer doc.deinit();
    if (!doc.valid) {
        return false;
    }
    emitJsonNodeAsYaml(doc, doc.root, 0, out);
    return true;
}
