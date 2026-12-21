// ObjectWriter and MapWriter matching xmlbuilder2 `ObjectWriter.js` & `MapWriter.js`.

const std = @import("std");
import { XmlBuilderError, WriterOptions } from "./constants.cp";
import { XmlDom, DomNode, NodeId, NodeKind } from "./dom.cp";
import { ObjValue, ObjKind } from "./json_yaml_reader.cp";

/// Converts an `XmlDom` tree into a structured `ObjValue` matching xmlbuilder2's object format.
pub struct ObjectWriter {
    alloc: std.mem.Allocator,
    opts: WriterOptions,

    pub static fn serialize(alloc: std.mem.Allocator, dom: *const XmlDom, opts: WriterOptions): ObjValue ! XmlBuilderError {
        let w = ObjectWriter{ .alloc = alloc, .opts = opts };
        return w.convertDocument(dom);
    }

    pub static fn serializeNode(alloc: std.mem.Allocator, dom: *const XmlDom, node_id: NodeId, opts: WriterOptions): ObjValue ! XmlBuilderError {
        let w = ObjectWriter{ .alloc = alloc, .opts = opts };
        return w.convertNodeValue(dom, node_id);
    }

    fn convertDocument(*_, dom: *const XmlDom): ObjValue ! XmlBuilderError {
        let root_obj = ObjValue.makeObject();
        errdefer root_obj.deinit(_.alloc);

        const root = dom.getNode(dom.root_id);
        let i: usize = 0;
        while (i < root.children.items.len) {
            const cid = root.children.items[i];
            const child = dom.getNode(cid);
            if (child.kind == NodeKind.Element) {
                const val = try _.convertElement(dom, child);
                try putGrouped(_.alloc, &root_obj, child.name, val, _.opts.group);
            } else if (child.kind == NodeKind.Comment) {
                const val = try ObjValue.makeString(_.alloc, child.data);
                try putGrouped(_.alloc, &root_obj, _.opts.convert.comment, val, _.opts.group);
            } else if (child.kind == NodeKind.ProcessingInstruction) {
                const pi_str = if (child.data.len > 0)
                    (std.fmt.allocPrint(_.alloc, "{s} {s}", .{ child.name, child.data }) catch return XmlBuilderError.OutOfMemory)
                else
                    (unsafe { _.alloc.dupe(u8, child.name) } catch return XmlBuilderError.OutOfMemory);
                try putGrouped(_.alloc, &root_obj, _.opts.convert.ins, ObjValue{ .kind = ObjKind.String, .str = pi_str }, _.opts.group);
            }
            i += 1;
        }
        return root_obj;
    }

    fn convertNodeValue(*_, dom: *const XmlDom, node_id: NodeId): ObjValue ! XmlBuilderError {
        const n = dom.getNode(node_id);
        if (n.kind == NodeKind.Document or n.kind == NodeKind.DocumentFragment) {
            return _.convertDocument(dom);
        }
        if (n.kind == NodeKind.Element) {
            let wrap = ObjValue.makeObject();
            errdefer wrap.deinit(_.alloc);
            const val = try _.convertElement(dom, n);
            try wrap.put(_.alloc, n.name, val);
            return wrap;
        }
        return ObjValue.makeString(_.alloc, n.data);
    }

    fn convertElement(*_, dom: *const XmlDom, n: *const DomNode): ObjValue ! XmlBuilderError {
        // Simple text-only element without attributes -> compact string unless verbose
        if (!_.opts.verbose and n.attrs.items.len == 0 and n.children.items.len == 1) {
            const only = dom.getNode(n.children.items[0]);
            if (only.kind == NodeKind.Text) {
                return ObjValue.makeString(_.alloc, only.data);
            }
        }
        if (!_.opts.verbose and n.attrs.items.len == 0 and n.children.items.len == 0) {
            return ObjValue.makeObject();
        }

        let obj = ObjValue.makeObject();
        errdefer obj.deinit(_.alloc);

        // Attributes with `@` prefix
        let a: usize = 0;
        while (a < n.attrs.items.len) {
            const attr = n.attrs.items[a];
            const key = std.fmt.allocPrint(_.alloc, "{s}{s}", .{ _.opts.convert.att, attr.name }) catch return XmlBuilderError.OutOfMemory;
            defer { unsafe { _.alloc.free(key); } }
            const val = try ObjValue.makeString(_.alloc, attr.value);
            try obj.put(_.alloc, key, val);
            a += 1;
        }

        // Children
        let c: usize = 0;
        while (c < n.children.items.len) {
            const cid = n.children.items[c];
            const child = dom.getNode(cid);
            if (child.kind == NodeKind.Element) {
                const val = try _.convertElement(dom, child);
                try putGrouped(_.alloc, &obj, child.name, val, _.opts.group);
            } else if (child.kind == NodeKind.Text) {
                const val = try ObjValue.makeString(_.alloc, child.data);
                try putGrouped(_.alloc, &obj, _.opts.convert.text, val, _.opts.group);
            } else if (child.kind == NodeKind.CData) {
                const val = try ObjValue.makeString(_.alloc, child.data);
                try putGrouped(_.alloc, &obj, _.opts.convert.cdata, val, _.opts.group);
            } else if (child.kind == NodeKind.Comment) {
                const val = try ObjValue.makeString(_.alloc, child.data);
                try putGrouped(_.alloc, &obj, _.opts.convert.comment, val, _.opts.group);
            } else if (child.kind == NodeKind.ProcessingInstruction) {
                const pi_str = if (child.data.len > 0)
                    (std.fmt.allocPrint(_.alloc, "{s} {s}", .{ child.name, child.data }) catch return XmlBuilderError.OutOfMemory)
                else
                    (unsafe { _.alloc.dupe(u8, child.name) } catch return XmlBuilderError.OutOfMemory);
                try putGrouped(_.alloc, &obj, _.opts.convert.ins, ObjValue{ .kind = ObjKind.String, .str = pi_str }, _.opts.group);
            }
            c += 1;
        }

        return obj;
    }
}

fn putGrouped(alloc: std.mem.Allocator, obj: *ObjValue, key: []const u8, val: ObjValue, group: bool): void ! XmlBuilderError {
    if (group) {
        let i: usize = 0;
        while (i < obj.entries.items.len) {
            if (std.mem.eql(u8, obj.entries.items[i].key, key)) {
                if (obj.entries.items[i].val.kind == ObjKind.Array) {
                    try obj.entries.items[i].val.push(alloc, val);
                } else {
                    const prev = obj.entries.items[i].val;
                    let arr = ObjValue.makeArray();
                    try arr.push(alloc, prev);
                    try arr.push(alloc, val);
                    obj.entries.items[i].val = arr;
                }
                return;
            }
            i += 1;
        }
    }
    try obj.put(alloc, key, val);
}

pub struct MapEntry {
    path: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.value); }
    }
}

/// Flat key-path map representation matching xmlbuilder2 `MapWriter`.
pub struct XmlMap {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(MapEntry) = std.ArrayList(MapEntry).empty,

    pub static fn init(alloc: std.mem.Allocator): XmlMap {
        return XmlMap{ .alloc = alloc };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.alloc);
            i += 1;
        }
        _.entries.deinit(_.alloc);
    }

    pub fn get(path: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].path, path)) {
                return _.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}

pub struct MapWriter {
    pub static fn serialize(alloc: std.mem.Allocator, dom: *const XmlDom, opts: WriterOptions): XmlMap ! XmlBuilderError {
        let map = XmlMap.init(alloc);
        errdefer map.deinit();
        const root = dom.getNode(dom.root_id);
        let i: usize = 0;
        while (i < root.children.items.len) {
            try flattenNode(alloc, dom, root.children.items[i], "", opts, &map);
            i += 1;
        }
        return map;
    }
}

fn flattenNode(
    alloc: std.mem.Allocator,
    dom: *const XmlDom,
    node_id: NodeId,
    prefix: []const u8,
    opts: WriterOptions,
    out: *XmlMap,
): void ! XmlBuilderError {
    const n = dom.getNode(node_id);
    if (n.kind == NodeKind.Element) {
        const cur_path = if (prefix.len == 0)
            (unsafe { alloc.dupe(u8, n.name) } catch return XmlBuilderError.OutOfMemory)
        else
            (std.fmt.allocPrint(alloc, "{s}/{s}", .{ prefix, n.name }) catch return XmlBuilderError.OutOfMemory);
        defer { unsafe { alloc.free(cur_path); } }

        let a: usize = 0;
        while (a < n.attrs.items.len) {
            const attr = n.attrs.items[a];
            const ap = std.fmt.allocPrint(alloc, "{s}/{s}{s}", .{ cur_path, opts.convert.att, attr.name }) catch return XmlBuilderError.OutOfMemory;
            const av = unsafe { alloc.dupe(u8, attr.value) } catch { unsafe { alloc.free(ap); } return XmlBuilderError.OutOfMemory; };
            out.entries.append(alloc, MapEntry{ .path = ap, .value = av }) catch {
                unsafe { alloc.free(ap); }
                unsafe { alloc.free(av); }
                return XmlBuilderError.OutOfMemory;
            };
            a += 1;
        }

        if (n.children.items.len == 1 and dom.getNode(n.children.items[0]).kind == NodeKind.Text) {
            const tp = unsafe { alloc.dupe(u8, cur_path) } catch return XmlBuilderError.OutOfMemory;
            const tv = unsafe { alloc.dupe(u8, dom.getNode(n.children.items[0]).data) } catch { unsafe { alloc.free(tp); } return XmlBuilderError.OutOfMemory; };
            out.entries.append(alloc, MapEntry{ .path = tp, .value = tv }) catch {
                unsafe { alloc.free(tp); }
                unsafe { alloc.free(tv); }
                return XmlBuilderError.OutOfMemory;
            };
            return;
        }

        let c: usize = 0;
        while (c < n.children.items.len) {
            try flattenNode(alloc, dom, n.children.items[c], cur_path, opts, out);
            c += 1;
        }
    } else if (n.kind == NodeKind.Text or n.kind == NodeKind.CData) {
        const marker = if (n.kind == NodeKind.CData) opts.convert.cdata else opts.convert.text;
        const tp = if (prefix.len == 0)
            (unsafe { alloc.dupe(u8, marker) } catch return XmlBuilderError.OutOfMemory)
        else
            (std.fmt.allocPrint(alloc, "{s}/{s}", .{ prefix, marker }) catch return XmlBuilderError.OutOfMemory);
        const tv = unsafe { alloc.dupe(u8, n.data) } catch { unsafe { alloc.free(tp); } return XmlBuilderError.OutOfMemory; };
        out.entries.append(alloc, MapEntry{ .path = tp, .value = tv }) catch {
            unsafe { alloc.free(tp); }
            unsafe { alloc.free(tv); }
            return XmlBuilderError.OutOfMemory;
        };
    }
}
