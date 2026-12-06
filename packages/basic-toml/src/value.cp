// Arena-backed TOML document model (`TomlDoc`, `TomlNode`, `TomlValueKind`) for `basic-toml`.
// Zero-GC, fixed-capacity deterministic storage for strings, integers, floats, booleans,
// arrays, inline tables, standard tables, and arrays of tables.

pub const MAX_TOML_NODES: usize = 512;
pub const MAX_TOML_ENTRIES: usize = 512;
pub const MAX_TOML_ELEMS: usize = 512;
pub const MAX_TOML_STR_BYTES: usize = 8192;
pub const INVALID_NODE: i32 = -1;

/// Discriminant for TOML values stored in a `TomlDoc`.
pub enum TomlValueKind {
    String,
    Integer,
    Float,
    Boolean,
    Array,
    Table,
}

/// A single value node inside `TomlDoc`.
pub struct TomlNode {
    pub kind: TomlValueKind;
    pub int_val: i64;
    pub float_val: f64;
    pub bool_val: bool;
    /// Byte slice `[str_off, str_off + str_len)` inside `TomlDoc.str_pool` for `String`.
    pub str_off: usize;
    pub str_len: usize;
    /// Linked list head of `TomlEntry` indices for `Table` (`-1` if empty).
    pub first_entry: i32;
    pub last_entry: i32;
    pub entry_count: usize;
    /// Linked list head of `TomlElem` indices for `Array` (`-1` if empty).
    pub first_elem: i32;
    pub last_elem: i32;
    pub elem_count: usize;
    /// True if this table was explicitly defined via `[table]` or `= { ... }`.
    pub is_explicit: bool;
    /// True if this table was written as an inline table `{ ... }`.
    pub is_inline: bool;
    /// True if this array is an array of tables (`[[...]]`).
    pub is_array_of_tables: bool;

    pub static fn empty(kind: TomlValueKind): TomlNode {
        return TomlNode {
            kind: kind,
            int_val: 0,
            float_val: 0.0,
            bool_val: false,
            str_off: 0,
            str_len: 0,
            first_entry: INVALID_NODE,
            last_entry: INVALID_NODE,
            entry_count: 0,
            first_elem: INVALID_NODE,
            last_elem: INVALID_NODE,
            elem_count: 0,
            is_explicit: false,
            is_inline: false,
            is_array_of_tables: false,
        };
    }
}

/// Key-value entry inside a TOML table node.
pub struct TomlEntry {
    pub key_off: usize;
    pub key_len: usize;
    pub val_node: i32;
    pub next_entry: i32;

    pub static fn empty(): TomlEntry {
        return TomlEntry {
            key_off: 0,
            key_len: 0,
            val_node: INVALID_NODE,
            next_entry: INVALID_NODE,
        };
    }
}

/// Element link inside a TOML array node.
pub struct TomlElem {
    pub val_node: i32;
    pub next_elem: i32;

    pub static fn empty(): TomlElem {
        return TomlElem {
            val_node: INVALID_NODE,
            next_elem: INVALID_NODE,
        };
    }
}

/// Byte-slice equality helper.
pub fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Self-contained parsed/constructed TOML document.
/// Root node is always node `0` (a `TomlValueKind.Table`).
pub struct TomlDoc {
    pub nodes: [512]TomlNode;
    pub node_count: usize;
    pub entries: [512]TomlEntry;
    pub entry_count: usize;
    pub elems: [512]TomlElem;
    pub elem_count: usize;
    pub str_pool: [8192]u8;
    pub str_len: usize;

    pub static fn init(): TomlDoc {
        let doc = TomlDoc {
            nodes: [TomlNode.empty(TomlValueKind.Table); 512],
            node_count: 1,
            entries: [TomlEntry.empty(); 512],
            entry_count: 0,
            elems: [TomlElem.empty(); 512],
            elem_count: 0,
            str_pool: [0; 8192],
            str_len: 0,
        };
        doc.nodes[0].is_explicit = true;
        return doc;
    }

    /// Returns the root table node index (always `0`).
    pub fn root(): i32 {
        return 0;
    }

    /// Interns a byte slice into `str_pool`, returning its starting offset, or `-1` on overflow.
    pub fn internBytes(*_, s: []const u8): i32 {
        if (_.str_len + s.len > MAX_TOML_STR_BYTES) {
            return -1;
        }
        let off = _.str_len;
        let i: usize = 0;
        while (i < s.len) {
            _.str_pool[off + i] = s[i];
            i += 1;
        }
        _.str_len = off + s.len;
        return off as i32;
    }

    /// Allocates a new node of `kind`, returning its index or `INVALID_NODE` on overflow.
    pub fn allocNode(*_, kind: TomlValueKind): i32 {
        if (_.node_count >= MAX_TOML_NODES) {
            return INVALID_NODE;
        }
        let idx = _.node_count;
        _.nodes[idx] = TomlNode.empty(kind);
        _.node_count += 1;
        return idx as i32;
    }

    /// Creates a `String` node.
    pub fn newString(*_, s: []const u8): i32 {
        let off = _.internBytes(s);
        if (off < 0) {
            return INVALID_NODE;
        }
        let idx = _.allocNode(TomlValueKind.String);
        if (idx < 0) {
            return INVALID_NODE;
        }
        let u = idx as usize;
        _.nodes[u].str_off = off as usize;
        _.nodes[u].str_len = s.len;
        return idx;
    }

    /// Creates an `Integer` node.
    pub fn newInt(*_, v: i64): i32 {
        let idx = _.allocNode(TomlValueKind.Integer);
        if (idx < 0) {
            return INVALID_NODE;
        }
        _.nodes[idx as usize].int_val = v;
        return idx;
    }

    /// Creates a `Float` node.
    pub fn newFloat(*_, v: f64): i32 {
        let idx = _.allocNode(TomlValueKind.Float);
        if (idx < 0) {
            return INVALID_NODE;
        }
        _.nodes[idx as usize].float_val = v;
        return idx;
    }

    /// Creates a `Boolean` node.
    pub fn newBool(*_, v: bool): i32 {
        let idx = _.allocNode(TomlValueKind.Boolean);
        if (idx < 0) {
            return INVALID_NODE;
        }
        _.nodes[idx as usize].bool_val = v;
        return idx;
    }

    /// Creates an empty `Array` node.
    pub fn newArray(*_, is_aot: bool): i32 {
        let idx = _.allocNode(TomlValueKind.Array);
        if (idx < 0) {
            return INVALID_NODE;
        }
        _.nodes[idx as usize].is_array_of_tables = is_aot;
        return idx;
    }

    /// Creates an empty `Table` node.
    pub fn newTable(*_, is_explicit: bool, is_inline: bool): i32 {
        let idx = _.allocNode(TomlValueKind.Table);
        if (idx < 0) {
            return INVALID_NODE;
        }
        let u = idx as usize;
        _.nodes[u].is_explicit = is_explicit;
        _.nodes[u].is_inline = is_inline;
        return idx;
    }

    /// Looks up a direct key in table `table_node`, returning the value node index or `INVALID_NODE`.
    pub fn tableGet(table_node: i32, key: []const u8): i32 {
        if (table_node < 0 || (table_node as usize) >= _.node_count) {
            return INVALID_NODE;
        }
        let t = _.nodes[table_node as usize];
        if (t.kind != TomlValueKind.Table) {
            return INVALID_NODE;
        }
        let cur = t.first_entry;
        while (cur >= 0) {
            let e = _.entries[cur as usize];
            let kslice = _.str_pool[e.key_off..(e.key_off + e.key_len)];
            if (bytesEqual(kslice, key)) {
                return e.val_node;
            }
            cur = e.next_entry;
        }
        return INVALID_NODE;
    }

    /// Inserts `(key, val_node)` into `table_node`. Returns false on duplicate key or overflow.
    pub fn tableInsert(*_, table_node: i32, key: []const u8, val_node: i32): bool {
        if (table_node < 0 || (table_node as usize) >= _.node_count) {
            return false;
        }
        let tu = table_node as usize;
        if (_.nodes[tu].kind != TomlValueKind.Table) {
            return false;
        }
        if (_.tableGet(table_node, key) >= 0) {
            return false;
        }
        if (_.entry_count >= MAX_TOML_ENTRIES) {
            return false;
        }
        let koff = _.internBytes(key);
        if (koff < 0) {
            return false;
        }
        let eidx = _.entry_count;
        _.entries[eidx] = TomlEntry {
            key_off: koff as usize,
            key_len: key.len,
            val_node: val_node,
            next_entry: INVALID_NODE,
        };
        _.entry_count += 1;
        if (_.nodes[tu].first_entry < 0) {
            _.nodes[tu].first_entry = eidx as i32;
            _.nodes[tu].last_entry = eidx as i32;
        } else {
            let last_u = _.nodes[tu].last_entry as usize;
            _.entries[last_u].next_entry = eidx as i32;
            _.nodes[tu].last_entry = eidx as i32;
        }
        _.nodes[tu].entry_count += 1;
        return true;
    }

    /// Appends `val_node` to array `arr_node`. Returns false on overflow or wrong kind.
    pub fn arrayPush(*_, arr_node: i32, val_node: i32): bool {
        if (arr_node < 0 || (arr_node as usize) >= _.node_count) {
            return false;
        }
        let au = arr_node as usize;
        if (_.nodes[au].kind != TomlValueKind.Array) {
            return false;
        }
        if (_.elem_count >= MAX_TOML_ELEMS) {
            return false;
        }
        let idx = _.elem_count;
        _.elems[idx] = TomlElem {
            val_node: val_node,
            next_elem: INVALID_NODE,
        };
        _.elem_count += 1;
        if (_.nodes[au].first_elem < 0) {
            _.nodes[au].first_elem = idx as i32;
            _.nodes[au].last_elem = idx as i32;
        } else {
            let last_u = _.nodes[au].last_elem as usize;
            _.elems[last_u].next_elem = idx as i32;
            _.nodes[au].last_elem = idx as i32;
        }
        _.nodes[au].elem_count += 1;
        return true;
    }

    /// Returns the number of elements in array `arr_node`.
    pub fn arrayLen(arr_node: i32): usize {
        if (arr_node < 0 || (arr_node as usize) >= _.node_count) {
            return 0;
        }
        return _.nodes[arr_node as usize].elem_count;
    }

    /// Returns the `index`-th element node of array `arr_node`, or `INVALID_NODE`.
    pub fn arrayGet(arr_node: i32, index: usize): i32 {
        if (arr_node < 0 || (arr_node as usize) >= _.node_count) {
            return INVALID_NODE;
        }
        let cur = _.nodes[arr_node as usize].first_elem;
        let i: usize = 0;
        while (cur >= 0) {
            if (i == index) {
                return _.elems[cur as usize].val_node;
            }
            cur = _.elems[cur as usize].next_elem;
            i += 1;
        }
        return INVALID_NODE;
    }

    /// Returns the last element node of array `arr_node`, or `INVALID_NODE`.
    pub fn arrayLast(arr_node: i32): i32 {
        if (arr_node < 0 || (arr_node as usize) >= _.node_count) {
            return INVALID_NODE;
        }
        let last = _.nodes[arr_node as usize].last_elem;
        if (last < 0) {
            return INVALID_NODE;
        }
        return _.elems[last as usize].val_node;
    }

    /// Resolves a dot-separated path (e.g. `"package.name"`) starting from root.
    pub fn getPath(path: []const u8): i32 {
        let cur: i32 = 0;
        let start: usize = 0;
        let i: usize = 0;
        while (i <= path.len) {
            if (i == path.len || path[i] == '.') {
                let seg = path[start..i];
                cur = _.tableGet(cur, seg);
                if (cur < 0) {
                    return INVALID_NODE;
                }
                start = i + 1;
            }
            i += 1;
        }
        return cur;
    }

    /// Returns the string slice of `node`, or `""` if not a String node.
    pub fn asString(node: i32): []const u8 {
        if (node < 0 || (node as usize) >= _.node_count) {
            return "";
        }
        let n = _.nodes[node as usize];
        if (n.kind != TomlValueKind.String) {
            return "";
        }
        return _.str_pool[n.str_off..(n.str_off + n.str_len)];
    }

    /// Returns the `i64` value of `node`, or `0` if not an Integer node.
    pub fn asInt(node: i32): i64 {
        if (node < 0 || (node as usize) >= _.node_count) {
            return 0;
        }
        return _.nodes[node as usize].int_val;
    }

    /// Returns the `f64` value of `node`, or `0.0` if not a Float node.
    pub fn asFloat(node: i32): f64 {
        if (node < 0 || (node as usize) >= _.node_count) {
            return 0.0;
        }
        return _.nodes[node as usize].float_val;
    }

    /// Returns the `bool` value of `node`, or `false` if not a Boolean node.
    pub fn asBool(node: i32): bool {
        if (node < 0 || (node as usize) >= _.node_count) {
            return false;
        }
        return _.nodes[node as usize].bool_val;
    }

    /// Returns the key string of `entry_idx`.
    pub fn entryKey(entry_idx: i32): []const u8 {
        if (entry_idx < 0 || (entry_idx as usize) >= _.entry_count) {
            return "";
        }
        let e = _.entries[entry_idx as usize];
        return _.str_pool[e.key_off..(e.key_off + e.key_len)];
    }

    /// Convenience helper: sets a string value on `table_node`.
    pub fn setString(*_, table_node: i32, key: []const u8, val: []const u8): bool {
        let n = _.newString(val);
        if (n < 0) { return false; }
        return _.tableInsert(table_node, key, n);
    }

    /// Convenience helper: sets an integer value on `table_node`.
    pub fn setInt(*_, table_node: i32, key: []const u8, val: i64): bool {
        let n = _.newInt(val);
        if (n < 0) { return false; }
        return _.tableInsert(table_node, key, n);
    }

    /// Convenience helper: sets a float value on `table_node`.
    pub fn setFloat(*_, table_node: i32, key: []const u8, val: f64): bool {
        let n = _.newFloat(val);
        if (n < 0) { return false; }
        return _.tableInsert(table_node, key, n);
    }

    /// Convenience helper: sets a boolean value on `table_node`.
    pub fn setBool(*_, table_node: i32, key: []const u8, val: bool): bool {
        let n = _.newBool(val);
        if (n < 0) { return false; }
        return _.tableInsert(table_node, key, n);
    }

    /// Convenience helper: creates and inserts a sub-table under `table_node`, returning its node id.
    pub fn addTable(*_, table_node: i32, key: []const u8): i32 {
        let t = _.newTable(true, false);
        if (t < 0) { return INVALID_NODE; }
        if (!_.tableInsert(table_node, key, t)) { return INVALID_NODE; }
        return t;
    }

    /// Convenience helper: creates and inserts an array under `table_node`, returning its node id.
    pub fn addArray(*_, table_node: i32, key: []const u8): i32 {
        let a = _.newArray(false);
        if (a < 0) { return INVALID_NODE; }
        if (!_.tableInsert(table_node, key, a)) { return INVALID_NODE; }
        return a;
    }
}
