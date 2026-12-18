// packages/utoipa-gen/src/json_ast.cp — Full JSON AST, Lexer, Parser, Serializer, and RFC 6901 JSON Pointer
// Supports OpenAPI example = json!({...}) validation, $ref resolution, and Modify transforms

import { CpVec } from "cap:col";
import { TextBuf, trimAscii, strEq, isAsciiSpace, isAsciiDigit, parseI64 } from "./text_buf.cp";

/// JSON value discriminator.
pub enum JsonKind {
    Null,
    Bool,
    Int,
    String,
    Array,
    Object,
}

/// Key-value pair stored inside a `JsonDoc` object node.
pub struct JsonMember {
    pub key: string;
    pub value_idx: usize;
}

/// Arena-allocated JSON value node inside a `JsonDoc`.
pub struct JsonNode {
    pub kind: JsonKind;
    pub bool_val: bool;
    pub int_val: i64;
    pub str_val: string;
    pub array_items: CpVec<usize>;
    pub object_members: CpVec<JsonMember>;

    pub static fn nullNode(): JsonNode {
        return JsonNode {
            kind: JsonKind.Null,
            bool_val: false,
            int_val: 0,
            str_val: "",
            array_items: CpVec<usize>.new(),
            object_members: CpVec<JsonMember>.new(),
        };
    }

    pub static fn boolNode(v: bool): JsonNode {
        return JsonNode {
            kind: JsonKind.Bool,
            bool_val: v,
            int_val: 0,
            str_val: "",
            array_items: CpVec<usize>.new(),
            object_members: CpVec<JsonMember>.new(),
        };
    }

    pub static fn intNode(v: i64): JsonNode {
        return JsonNode {
            kind: JsonKind.Int,
            bool_val: false,
            int_val: v,
            str_val: "",
            array_items: CpVec<usize>.new(),
            object_members: CpVec<JsonMember>.new(),
        };
    }

    pub static fn strNode(v: string): JsonNode {
        return JsonNode {
            kind: JsonKind.String,
            bool_val: false,
            int_val: 0,
            str_val: v,
            array_items: CpVec<usize>.new(),
            object_members: CpVec<JsonMember>.new(),
        };
    }

    pub static fn arrayNode(): JsonNode {
        return JsonNode {
            kind: JsonKind.Array,
            bool_val: false,
            int_val: 0,
            str_val: "",
            array_items: CpVec<usize>.new(),
            object_members: CpVec<JsonMember>.new(),
        };
    }

    pub static fn objectNode(): JsonNode {
        return JsonNode {
            kind: JsonKind.Object,
            bool_val: false,
            int_val: 0,
            str_val: "",
            array_items: CpVec<usize>.new(),
            object_members: CpVec<JsonMember>.new(),
        };
    }

    pub fn deinit(*_) {
        _.array_items.deinit();
        _.object_members.deinit();
    }
}

/// Arena-backed JSON document supporting recursive descent parsing, RFC 6901 JSON Pointer lookup,
/// and deterministic serialization.
pub struct JsonDoc {
    pub nodes: CpVec<JsonNode>;
    pub root: usize;
    pub valid: bool;
    pub error_pos: usize;

    pub static fn new(): JsonDoc {
        return JsonDoc {
            nodes: CpVec<JsonNode>.new(),
            root: 0,
            valid: true,
            error_pos: 0,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.len) {
            _.nodes.data[i].deinit();
            i += 1;
        }
        _.nodes.deinit();
    }

    pub fn allocNode(*_, node: JsonNode): usize {
        let idx = _.nodes.len;
        _.nodes.push(node);
        return idx;
    }

    pub fn objectGet(obj_idx: usize, key: string): usize? {
        if (obj_idx >= _.nodes.len || _.nodes.data[obj_idx].kind != JsonKind.Object) {
            return null;
        }
        let i: usize = 0;
        while (i < _.nodes.data[obj_idx].object_members.len) {
            if (strEq(_.nodes.data[obj_idx].object_members.data[i].key, key)) {
                return _.nodes.data[obj_idx].object_members.data[i].value_idx;
            }
            i += 1;
        }
        return null;
    }

    pub fn objectSet(*_, obj_idx: usize, key: string, val_idx: usize) {
        if (obj_idx >= _.nodes.len || _.nodes.data[obj_idx].kind != JsonKind.Object) {
            return;
        }
        let i: usize = 0;
        while (i < _.nodes.data[obj_idx].object_members.len) {
            if (strEq(_.nodes.data[obj_idx].object_members.data[i].key, key)) {
                _.nodes.data[obj_idx].object_members.data[i].value_idx = val_idx;
                return;
            }
            i += 1;
        }
        _.nodes.data[obj_idx].object_members.push(JsonMember { key: key, value_idx: val_idx });
    }

    pub fn arrayPush(*_, arr_idx: usize, val_idx: usize) {
        if (arr_idx < _.nodes.len && _.nodes.data[arr_idx].kind == JsonKind.Array) {
            _.nodes.data[arr_idx].array_items.push(val_idx);
        }
    }

    /// Resolves an RFC 6901 JSON Pointer (e.g. `"/components/schemas/User"` or `"#/info/title"`).
    pub fn resolvePointer(pointer: string): usize? {
        if (!_.valid || _.nodes.len == 0) {
            return null;
        }
        let p = pointer;
        if (p.len > 0 && p[0] == 35) {
            p = p[1..p.len];
        }
        if (p.len == 0) {
            return _.root;
        }
        if (p[0] != 47) {
            return null;
        }
        let cur = _.root;
        let i: usize = 1;
        while (i <= p.len) {
            let start = i;
            while (i < p.len && p[i] != 47) {
                i += 1;
            }
            let seg = p[start..i];
            if (cur >= _.nodes.len) {
                return null;
            }
            if (_.nodes.data[cur].kind == JsonKind.Object) {
                if (next_idx := _.objectGet(cur, seg)) {
                    cur = next_idx;
                } else {
                    return null;
                }
            } else if (_.nodes.data[cur].kind == JsonKind.Array) {
                if (arr_i := parseI64(seg)) {
                    if (arr_i < 0 || (arr_i as usize) >= _.nodes.data[cur].array_items.len) {
                        return null;
                    }
                    cur = _.nodes.data[cur].array_items.data[arr_i as usize];
                } else {
                    return null;
                }
            } else {
                return null;
            }
            if (i >= p.len) {
                break;
            }
            i += 1;
        }
        return cur;
    }

    /// Serializes a node subtree into `out`.
    pub fn serializeNode(idx: usize, out: *TextBuf) {
        if (idx >= _.nodes.len) {
            out.pushStr("null");
            return;
        }
        let node = _.nodes.data[idx];
        match (node.kind) {
            JsonKind.Null => out.pushStr("null"),
            JsonKind.Bool => out.pushBool(node.bool_val),
            JsonKind.Int => out.pushI64(node.int_val),
            JsonKind.String => out.pushJsonString(node.str_val),
            JsonKind.Array => {
                out.pushByte(91);
                let i: usize = 0;
                while (i < node.array_items.len) {
                    if (i > 0) { out.pushStr(", "); }
                    _.serializeNode(node.array_items.data[i], out);
                    i += 1;
                }
                out.pushByte(93);
            },
            JsonKind.Object => {
                out.pushByte(123);
                let i: usize = 0;
                while (i < node.object_members.len) {
                    if (i > 0) { out.pushStr(", "); }
                    out.pushJsonString(node.object_members.data[i].key);
                    out.pushStr(": ");
                    _.serializeNode(node.object_members.data[i].value_idx, out);
                    i += 1;
                }
                out.pushByte(125);
            },
        }
    }

    /// Parses a JSON string into a `JsonDoc`.
    pub static fn parse(src: string): JsonDoc {
        let doc = JsonDoc.new();
        let pos: usize = 0;
        let root_opt = parseJsonValue(src, &pos, *doc, 0);
        if (r := root_opt) {
            doc.root = r;
            skipJsonWs(src, &pos);
            if (pos != src.len) {
                doc.valid = false;
                doc.error_pos = pos;
            }
        } else {
            doc.valid = false;
            doc.error_pos = pos;
        }
        return doc;
    }
}

pub fn skipJsonWs(src: string, pos: *usize) {
    while (pos.* < src.len && isAsciiSpace(src[pos.*])) {
        pos.* += 1;
    }
}

pub fn parseJsonStringSlice(src: string, pos: *usize): string? {
    if (pos.* >= src.len || src[pos.*] != 34) {
        return null;
    }
    pos.* += 1;
    let start = pos.*;
    while (pos.* < src.len) {
        let c = src[pos.*];
        if (c == 92 && pos.* + 1 < src.len) {
            pos.* += 2;
            continue;
        }
        if (c == 34) {
            let res = src[start..pos.*];
            pos.* += 1;
            return res;
        }
        pos.* += 1;
    }
    return null;
}

pub fn parseJsonValue(src: string, pos: *usize, doc: *JsonDoc, depth: usize): usize? {
    if (depth > 64) {
        return null;
    }
    skipJsonWs(src, pos);
    if (pos.* >= src.len) {
        return null;
    }
    let c = src[pos.*];

    // Object
    if (c == 123) {
        pos.* += 1;
        let obj_idx = doc.allocNode(JsonNode.objectNode());
        skipJsonWs(src, pos);
        if (pos.* < src.len && src[pos.*] == 125) {
            pos.* += 1;
            return obj_idx;
        }
        while (pos.* < src.len) {
            skipJsonWs(src, pos);
            if (key := parseJsonStringSlice(src, pos)) {
                skipJsonWs(src, pos);
                if (pos.* >= src.len || src[pos.*] != 58) { return null; }
                pos.* += 1;
                if (val_idx := parseJsonValue(src, pos, doc, depth + 1)) {
                    doc.objectSet(obj_idx, key, val_idx);
                } else {
                    return null;
                }
                skipJsonWs(src, pos);
                if (pos.* < src.len && src[pos.*] == 44) {
                    pos.* += 1;
                    continue;
                }
                if (pos.* < src.len && src[pos.*] == 125) {
                    pos.* += 1;
                    return obj_idx;
                }
                return null;
            } else {
                return null;
            }
        }
        return null;
    }

    // Array
    if (c == 91) {
        pos.* += 1;
        let arr_idx = doc.allocNode(JsonNode.arrayNode());
        skipJsonWs(src, pos);
        if (pos.* < src.len && src[pos.*] == 93) {
            pos.* += 1;
            return arr_idx;
        }
        while (pos.* < src.len) {
            if (val_idx := parseJsonValue(src, pos, doc, depth + 1)) {
                doc.arrayPush(arr_idx, val_idx);
            } else {
                return null;
            }
            skipJsonWs(src, pos);
            if (pos.* < src.len && src[pos.*] == 44) {
                pos.* += 1;
                continue;
            }
            if (pos.* < src.len && src[pos.*] == 93) {
                pos.* += 1;
                return arr_idx;
            }
            return null;
        }
        return null;
    }

    // String
    if (c == 34) {
        if (s := parseJsonStringSlice(src, pos)) {
            return doc.allocNode(JsonNode.strNode(s));
        }
        return null;
    }

    // true / false / null
    if (pos.* + 4 <= src.len && strEq(src[pos.*..pos.* + 4], "true")) {
        pos.* += 4;
        return doc.allocNode(JsonNode.boolNode(true));
    }
    if (pos.* + 5 <= src.len && strEq(src[pos.*..pos.* + 5], "false")) {
        pos.* += 5;
        return doc.allocNode(JsonNode.boolNode(false));
    }
    if (pos.* + 4 <= src.len && strEq(src[pos.*..pos.* + 4], "null")) {
        pos.* += 4;
        return doc.allocNode(JsonNode.nullNode());
    }

    // Number (integer or float parsed as string/int)
    if (c == 45 || isAsciiDigit(c)) {
        let start = pos.*;
        if (src[pos.*] == 45) { pos.* += 1; }
        let is_float = false;
        while (pos.* < src.len) {
            let ch = src[pos.*];
            if (isAsciiDigit(ch)) {
                pos.* += 1;
            } else if (ch == 46 || ch == 101 || ch == 69 || ch == 43 || ch == 45) {
                is_float = true;
                pos.* += 1;
            } else {
                break;
            }
        }
        let num_str = src[start..pos.*];
        if (!is_float) {
            if (iv := parseI64(num_str)) {
                return doc.allocNode(JsonNode.intNode(iv));
            }
        }
        return doc.allocNode(JsonNode.strNode(num_str));
    }

    return null;
}
