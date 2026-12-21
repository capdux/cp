// Full GraphQL Executable Document Lexer & Recursive-Descent Parser
// Supports Query/Mutation/Subscription, Aliases, Arguments, Variables, Directives, Inline & Named Fragments
const std = @import("std");
import { GqlErr, Pos, Value } from "./value.cp";

pub enum OperationType {
    Query,
    Mutation,
    Subscription,

    pub fn asStr(): string {
        return switch (_) {
            .Query => "query",
            .Mutation => "mutation",
            .Subscription => "subscription",
        };
    }
}

pub enum SelectionKind {
    Field,
    FragmentSpread,
    InlineFragment,
}

pub struct ArgNode {
    pub name: []u8;
    pub value: Value;
    pub var_name: ([]u8)? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        _.value.deinit(alloc);
        if (v := _.var_name) { unsafe { alloc.free(v); } }
    }
}

pub struct DirectiveNode {
    pub name: []u8;
    pub arguments: std.ArrayListUnmanaged(ArgNode);

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        let i: usize = 0;
        while (i < _.arguments.items.len) {
            _.arguments.items[i].deinit(alloc);
            i += 1;
        }
        _.arguments.deinit(alloc);
    }
}

pub struct Selection {
    pub kind: SelectionKind;
    pub pos: Pos = Pos{},
    pub alias: ([]u8)? = null;
    pub name: []u8 = &.{}, // field name, fragment name, or inline type condition
    pub arguments: std.ArrayListUnmanaged(ArgNode) = std.ArrayListUnmanaged(ArgNode).empty,
    pub directives: std.ArrayListUnmanaged(DirectiveNode) = std.ArrayListUnmanaged(DirectiveNode).empty,
    pub selection_set: std.ArrayListUnmanaged(Selection) = std.ArrayListUnmanaged(Selection).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (a := _.alias) { unsafe { alloc.free(a); } }
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } }
        let i: usize = 0;
        while (i < _.arguments.items.len) { _.arguments.items[i].deinit(alloc); i += 1; }
        _.arguments.deinit(alloc);
        i = 0;
        while (i < _.directives.items.len) { _.directives.items[i].deinit(alloc); i += 1; }
        _.directives.deinit(alloc);
        i = 0;
        while (i < _.selection_set.items.len) { _.selection_set.items[i].deinit(alloc); i += 1; }
        _.selection_set.deinit(alloc);
    }

    pub fn responseKey(): string {
        if (a := _.alias) { return a; }
        return _.name;
    }
}

pub struct VariableDef {
    pub name: []u8;
    pub type_name: []u8;
    pub default_value: Value? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.type_name); }
        if (dv := _.default_value) {
            let dvm = dv;
            dvm.deinit(alloc);
        }
    }
}

pub struct OperationDef {
    pub op_type: OperationType = .Query;
    pub name: ([]u8)? = null;
    pub pos: Pos = Pos{},
    pub variables: std.ArrayListUnmanaged(VariableDef) = std.ArrayListUnmanaged(VariableDef).empty,
    pub directives: std.ArrayListUnmanaged(DirectiveNode) = std.ArrayListUnmanaged(DirectiveNode).empty,
    pub selection_set: std.ArrayListUnmanaged(Selection) = std.ArrayListUnmanaged(Selection).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (n := _.name) { unsafe { alloc.free(n); } }
        let i: usize = 0;
        while (i < _.variables.items.len) { _.variables.items[i].deinit(alloc); i += 1; }
        _.variables.deinit(alloc);
        i = 0;
        while (i < _.directives.items.len) { _.directives.items[i].deinit(alloc); i += 1; }
        _.directives.deinit(alloc);
        i = 0;
        while (i < _.selection_set.items.len) { _.selection_set.items[i].deinit(alloc); i += 1; }
        _.selection_set.deinit(alloc);
    }
}

pub struct FragmentDef {
    pub name: []u8;
    pub type_condition: []u8;
    pub pos: Pos = Pos{},
    pub selection_set: std.ArrayListUnmanaged(Selection) = std.ArrayListUnmanaged(Selection).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.type_condition); }
        let i: usize = 0;
        while (i < _.selection_set.items.len) { _.selection_set.items[i].deinit(alloc); i += 1; }
        _.selection_set.deinit(alloc);
    }
}

pub struct ExecutableDocument {
    pub alloc: std.mem.Allocator;
    pub operations: std.ArrayListUnmanaged(OperationDef);
    pub fragments: std.ArrayListUnmanaged(FragmentDef);

    pub static fn init(alloc: std.mem.Allocator): ExecutableDocument {
        return ExecutableDocument{
            alloc: alloc,
            operations: std.ArrayListUnmanaged(OperationDef).empty,
            fragments: std.ArrayListUnmanaged(FragmentDef).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.operations.items.len) { _.operations.items[i].deinit(_.alloc); i += 1; }
        _.operations.deinit(_.alloc);
        i = 0;
        while (i < _.fragments.items.len) { _.fragments.items[i].deinit(_.alloc); i += 1; }
        _.fragments.deinit(_.alloc);
    }

    pub fn findFragment(name: string): (*const FragmentDef)? {
        let i: usize = 0;
        while (i < _.fragments.items.len) {
            if (std.mem.eql(u8, _.fragments.items[i].name, name)) {
                const ptr = &_.fragments.items[i];
                return ptr;
            }
            i += 1;
        }
        return null;
    }
}

pub struct GqlParser {
    pub alloc: std.mem.Allocator;
    pub src: string;
    pub pos: usize = 0;
    pub line: usize = 1;
    pub col: usize = 1;

    pub static fn init(alloc: std.mem.Allocator, src: string): GqlParser {
        return GqlParser{ alloc: alloc, src: src, pos: 0, line: 1, col: 1 };
    }

    fn curPos(): Pos { return Pos.init(_.line, _.col); }

    fn advance(*_) {
        if (_.pos < _.src.len) {
            if (_.src[_.pos] == '\n') {
                _.line += 1;
                _.col = 1;
            } else {
                _.col += 1;
            }
            _.pos += 1;
        }
    }

    fn skipIgnored(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ',') {
                _.advance();
            } else if (c == '#') {
                while (_.pos < _.src.len && _.src[_.pos] != '\n') { _.advance(); }
            } else {
                break;
            }
        }
    }

    fn peek(*_): u8 {
        _.skipIgnored();
        if (_.pos >= _.src.len) { return 0; }
        return _.src[_.pos];
    }

    fn expectChar(*_, expected: u8): !void {
        _.skipIgnored();
        if (_.pos >= _.src.len || _.src[_.pos] != expected) {
            return GqlErr.UnexpectedToken;
        }
        _.advance();
    }

    fn readName(*_): ![]const u8 {
        _.skipIgnored();
        const start = _.pos;
        if (_.pos >= _.src.len) { return GqlErr.UnexpectedEof; }
        const c0 = _.src[_.pos];
        if (!((c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || c0 == '_')) {
            return GqlErr.UnexpectedToken;
        }
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') {
                _.advance();
            } else {
                break;
            }
        }
        return _.src[start.._.pos];
    }

    fn parseStringLiteral(*_): ![]u8 {
        _.expectChar('"')?;
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(_.alloc);
        while (_.pos < _.src.len && _.src[_.pos] != '"') {
            const c = _.src[_.pos];
            _.advance();
            if (c == '\\' && _.pos < _.src.len) {
                const esc = _.src[_.pos];
                _.advance();
                switch (esc) {
                    'n' => out.append(_.alloc, '\n')?,
                    'r' => out.append(_.alloc, '\r')?,
                    't' => out.append(_.alloc, '\t')?,
                    '"', '\\', '/' => out.append(_.alloc, esc)?,
                    else => out.append(_.alloc, esc)?,
                }
            } else {
                out.append(_.alloc, c)?;
            }
        }
        _.expectChar('"')?;
        return out.toOwnedSlice(_.alloc);
    }

    fn parseValue(*_): !Value {
        const c = _.peek();
        if (c == '"') {
            const s = _.parseStringLiteral()?;
            return Value{ kind: .String, str_val: s };
        }
        if (c == '[') {
            _.advance();
            let list = Value.listVal();
            errdefer list.deinit(_.alloc);
            while (_.peek() != ']') {
                if (_.pos >= _.src.len) { return GqlErr.UnexpectedEof; }
                list.listPush(_.alloc, _.parseValue()?)?;
            }
            _.advance();
            return list;
        }
        if (c == '{') {
            _.advance();
            let obj = Value.objectVal();
            errdefer obj.deinit(_.alloc);
            while (_.peek() != '}') {
                if (_.pos >= _.src.len) { return GqlErr.UnexpectedEof; }
                const k = _.readName()?;
                _.expectChar(':')?;
                const v = _.parseValue()?;
                obj.objectSet(_.alloc, k, v)?;
            }
            _.advance();
            return obj;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            const start = _.pos;
            let is_float = false;
            if (c == '-') { _.advance(); }
            while (_.pos < _.src.len) {
                const ch = _.src[_.pos];
                if (ch >= '0' && ch <= '9') {
                    _.advance();
                } else if (ch == '.' || ch == 'e' || ch == 'E') {
                    is_float = true;
                    _.advance();
                    if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) { _.advance(); }
                } else {
                    break;
                }
            }
            const num_s = _.src[start.._.pos];
            if (is_float) {
                const fv = std.fmt.parseFloat(f64, num_s) catch return GqlErr.SyntaxError;
                return Value.floatVal(fv);
            }
            const iv = std.fmt.parseInt(i64, num_s, 10) catch return GqlErr.SyntaxError;
            return Value.intVal(iv);
        }
        const ident = _.readName()?;
        if (std.mem.eql(u8, ident, "true")) { return Value.boolean(true); }
        if (std.mem.eql(u8, ident, "false")) { return Value.boolean(false); }
        if (std.mem.eql(u8, ident, "null")) { return Value.nullVal(); }
        return Value.enumVal(_.alloc, ident);
    }

    fn parseArguments(*_): !std.ArrayListUnmanaged(ArgNode) {
        let args = std.ArrayListUnmanaged(ArgNode).empty;
        if (_.peek() != '(') { return args; }
        _.advance();
        errdefer {
            let k: usize = 0;
            while (k < args.items.len) { args.items[k].deinit(_.alloc); k += 1; }
            args.deinit(_.alloc);
        }
        while (_.peek() != ')') {
            if (_.pos >= _.src.len) { return GqlErr.UnexpectedEof; }
            const aname = _.readName()?;
            _.expectChar(':')?;
            if (_.peek() == '$') {
                _.advance();
                const vname = _.readName()?;
                args.append(_.alloc, ArgNode{
                    name: unsafe { _.alloc.dupe(u8, aname) }?,
                    value: Value.nullVal(),
                    var_name: unsafe { _.alloc.dupe(u8, vname) }?,
                })?;
            } else {
                const val = _.parseValue()?;
                args.append(_.alloc, ArgNode{
                    name: unsafe { _.alloc.dupe(u8, aname) }?,
                    value: val,
                    var_name: null,
                })?;
            }
        }
        _.advance();
        return args;
    }

    fn parseDirectives(*_): !std.ArrayListUnmanaged(DirectiveNode) {
        let dirs = std.ArrayListUnmanaged(DirectiveNode).empty;
        errdefer {
            let k: usize = 0;
            while (k < dirs.items.len) { dirs.items[k].deinit(_.alloc); k += 1; }
            dirs.deinit(_.alloc);
        }
        while (_.peek() == '@') {
            _.advance();
            const dname = _.readName()?;
            const dargs = _.parseArguments()?;
            dirs.append(_.alloc, DirectiveNode{
                name: unsafe { _.alloc.dupe(u8, dname) }?,
                arguments: dargs,
            })?;
        }
        return dirs;
    }

    fn parseSelectionSet(*_): !std.ArrayListUnmanaged(Selection) {
        _.expectChar('{')?;
        let sels = std.ArrayListUnmanaged(Selection).empty;
        errdefer {
            let k: usize = 0;
            while (k < sels.items.len) { sels.items[k].deinit(_.alloc); k += 1; }
            sels.deinit(_.alloc);
        }
        while (_.peek() != '}') {
            if (_.pos >= _.src.len) { return GqlErr.UnexpectedEof; }
            const p = _.curPos();
            if (_.pos + 3 <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + 3)], "...")) {
                _.advance(); _.advance(); _.advance();
                if (_.peek() == '{' || _.peek() == '@') {
                    const dirs = _.parseDirectives()?;
                    const sub = _.parseSelectionSet()?;
                    sels.append(_.alloc, Selection{
                        kind: .InlineFragment,
                        pos: p,
                        directives: dirs,
                        selection_set: sub,
                    })?;
                } else {
                    const word = _.readName()?;
                    if (std.mem.eql(u8, word, "on")) {
                        const tcond = _.readName()?;
                        const dirs = _.parseDirectives()?;
                        const sub = _.parseSelectionSet()?;
                        sels.append(_.alloc, Selection{
                            kind: .InlineFragment,
                            pos: p,
                            name: unsafe { _.alloc.dupe(u8, tcond) }?,
                            directives: dirs,
                            selection_set: sub,
                        })?;
                    } else {
                        const dirs = _.parseDirectives()?;
                        sels.append(_.alloc, Selection{
                            kind: .FragmentSpread,
                            pos: p,
                            name: unsafe { _.alloc.dupe(u8, word) }?,
                            directives: dirs,
                        })?;
                    }
                }
            } else {
                const first_name = _.readName()?;
                let alias: ([]u8)? = null;
                let field_name = first_name;
                if (_.peek() == ':') {
                    _.advance();
                    alias = unsafe { _.alloc.dupe(u8, first_name) }?;
                    field_name = _.readName()?;
                }
                const args = _.parseArguments()?;
                const dirs = _.parseDirectives()?;
                let sub = std.ArrayListUnmanaged(Selection).empty;
                if (_.peek() == '{') {
                    sub = _.parseSelectionSet()?;
                }
                sels.append(_.alloc, Selection{
                    kind: .Field,
                    pos: p,
                    alias: alias,
                    name: unsafe { _.alloc.dupe(u8, field_name) }?,
                    arguments: args,
                    directives: dirs,
                    selection_set: sub,
                })?;
            }
        }
        _.advance();
        return sels;
    }

    fn readTypeRef(*_): ![]u8 {
        _.skipIgnored();
        const start = _.pos;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '[' || c == ']' || c == '!') {
                _.advance();
            } else {
                break;
            }
        }
        return unsafe { _.alloc.dupe(u8, _.src[start.._.pos]) };
    }

    fn parseVariableDefs(*_): !std.ArrayListUnmanaged(VariableDef) {
        let vars = std.ArrayListUnmanaged(VariableDef).empty;
        if (_.peek() != '(') { return vars; }
        _.advance();
        errdefer {
            let k: usize = 0;
            while (k < vars.items.len) { vars.items[k].deinit(_.alloc); k += 1; }
            vars.deinit(_.alloc);
        }
        while (_.peek() != ')') {
            _.expectChar('$')?;
            const vname = _.readName()?;
            _.expectChar(':')?;
            const tname = _.readTypeRef()?;
            let def_val: Value? = null;
            if (_.peek() == '=') {
                _.advance();
                def_val = _.parseValue()?;
            }
            vars.append(_.alloc, VariableDef{
                name: unsafe { _.alloc.dupe(u8, vname) }?,
                type_name: tname,
                default_value: def_val,
            })?;
        }
        _.advance();
        return vars;
    }

    pub static fn parseDocument(alloc: std.mem.Allocator, src: string): !ExecutableDocument {
        let parser = GqlParser.init(alloc, src);
        let doc = ExecutableDocument.init(alloc);
        errdefer doc.deinit();

        while (true) {
            const c = parser.peek();
            if (c == 0) { break; }
            const p = parser.curPos();
            if (c == '{') {
                const sels = parser.parseSelectionSet()?;
                doc.operations.append(alloc, OperationDef{
                    op_type: .Query,
                    name: null,
                    pos: p,
                    selection_set: sels,
                })?;
            } else {
                const kw = parser.readName()?;
                if (std.mem.eql(u8, kw, "fragment")) {
                    const fname = parser.readName()?;
                    const on_kw = parser.readName()?;
                    if (!std.mem.eql(u8, on_kw, "on")) { return GqlErr.UnexpectedToken; }
                    const tcond = parser.readName()?;
                    const sels = parser.parseSelectionSet()?;
                    doc.fragments.append(alloc, FragmentDef{
                        name: unsafe { alloc.dupe(u8, fname) }?,
                        type_condition: unsafe { alloc.dupe(u8, tcond) }?,
                        pos: p,
                        selection_set: sels,
                    })?;
                } else {
                    let otype = OperationType.Query;
                    if (std.mem.eql(u8, kw, "query")) { otype = .Query; }
                    else if (std.mem.eql(u8, kw, "mutation")) { otype = .Mutation; }
                    else if (std.mem.eql(u8, kw, "subscription")) { otype = .Subscription; }
                    else { return GqlErr.UnexpectedToken; }

                    let oname: ([]u8)? = null;
                    const nxt = parser.peek();
                    if (nxt != '{' && nxt != '(' && nxt != '@') {
                        oname = unsafe { alloc.dupe(u8, parser.readName()?) }?;
                    }
                    const vars = parser.parseVariableDefs()?;
                    const dirs = parser.parseDirectives()?;
                    const sels = parser.parseSelectionSet()?;
                    doc.operations.append(alloc, OperationDef{
                        op_type: otype,
                        name: oname,
                        pos: p,
                        variables: vars,
                        directives: dirs,
                        selection_set: sels,
                    })?;
                }
            }
        }
        return doc;
    }
}
