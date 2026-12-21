// Pure-CP In-Memory Relational Engine for executing Kysely AST OperationNodes directly.
// Supports CREATE TABLE, DROP TABLE, INSERT (with RETURNING), SELECT (with projections,
// aliases, DISTINCT, INNER/LEFT JOIN, full WHERE predicate evaluation, ORDER BY, LIMIT,
// OFFSET), UPDATE (with WHERE & RETURNING), and DELETE (with WHERE & RETURNING).

import { strEq, eqIgnoreCase, toLowerByte } from "cap:ascii";
import {
    SqlValue,
    SqlValueKind,
    SqlField,
    SqlRow,
    QueryResult,
    OperationNodeKind,
    SelectionNode,
    JoinNode,
    JoinType,
    OrderByNode,
    OrderByDirection,
    CoreNode,
    CoreNodePtr,
} from "./operation_nodes_core.cp";
import {
    SelectQueryNode,
    InsertQueryNode,
    UpdateQueryNode,
    DeleteQueryNode,
} from "./operation_nodes_dml.cp";
import {
    CreateTableNode,
    DropTableNode,
} from "./operation_nodes_ddl.cp";
import { OperationNode } from "./node_visitor.cp";
import { SelectQueryBuilder } from "./select_builder.cp";
import { InsertQueryBuilder, UpdateQueryBuilder, DeleteQueryBuilder } from "./dml_builder.cp";
import { CreateTableBuilder, DropTableBuilder } from "./schema_builder.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

// ============================================================================
// Errors
// ============================================================================

pub err InMemoryDbError {
    TableAlreadyExists,
    TableNotFound,
    UnsupportedQuery,
    InvalidPredicate,
}

// ============================================================================
// Value Comparison & LIKE Pattern Matching
// ============================================================================

fn compareSqlValues(a: SqlValue, b: SqlValue): i32 {
    if (a.isNull() && b.isNull()) return 0;
    if (a.isNull()) return -1;
    if (b.isNull()) return 1;

    if (a.isNumber() && b.isNumber()) {
        const fa = a.asFloat() ?? 0.0;
        const fb = b.asFloat() ?? 0.0;
        if (fa < fb) return -1;
        if (fa > fb) return 1;
        return 0;
    }

    if (a.isBool() && b.isBool()) {
        if (a.bool_val == b.bool_val) return 0;
        return if (!a.bool_val) -1 else 1;
    }

    if (sa := a.asString()) {
        if (sb := b.asString()) {
            const min_len = if (sa.len < sb.len) sa.len else sb.len;
            let i: usize = 0;
            while (i < min_len) : (i += 1) {
                if (sa[i] < sb[i]) return -1;
                if (sa[i] > sb[i]) return 1;
            }
            if (sa.len < sb.len) return -1;
            if (sa.len > sb.len) return 1;
            return 0;
        }
    }

    return 0;
}

/// SQL LIKE / ILIKE matcher supporting `%` (0+ chars) and `_` (single char).
pub fn sqlLikeMatch(text: string, pattern: string, case_insensitive: bool): bool {
    let ti: usize = 0;
    let pi: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len && pattern[pi] == '%') {
            star_pi = pi;
            star_ti = ti;
            pi += 1;
        } else if (pi < pattern.len && (pattern[pi] == '_' ||
            (if (case_insensitive) toLowerByte(text[ti]) == toLowerByte(pattern[pi]) else text[ti] == pattern[pi])))
        {
            ti += 1;
            pi += 1;
        } else if (sp := star_pi) {
            pi = sp + 1;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }

    while (pi < pattern.len && pattern[pi] == '%') : (pi += 1) {}
    return pi == pattern.len;
}

// ============================================================================
// AST Expression Evaluator against a SqlRow
// ============================================================================

fn lookupColumnInRow(row: SqlRow, col_name: string, table_qualifier: string?): SqlValue {
    if (tq := table_qualifier) {
        // First try qualified `"table.col"`
        let i: usize = 0;
        while (i < row.fields.len) : (i += 1) {
            const k = row.fields[i].key;
            if (k.len == tq.len + 1 + col_name.len &&
                strEq(k[0..tq.len], tq) &&
                k[tq.len] == '.' &&
                strEq(k[tq.len + 1 .. k.len], col_name))
            {
                return row.fields[i].value;
            }
        }
    }
    if (v := row.get(col_name)) return v;
    // Fallback: match suffix `.col_name`
    let j: usize = 0;
    while (j < row.fields.len) : (j += 1) {
        const k = row.fields[j].key;
        if (k.len > col_name.len + 1 && k[k.len - col_name.len - 1] == '.' &&
            strEq(k[k.len - col_name.len .. k.len], col_name))
        {
            return row.fields[j].value;
        }
    }
    return SqlValue.nil();
}

pub fn evalExprValue(node: CoreNodePtr, row: SqlRow): SqlValue {
    switch (node.kind) {
        .ValueNode => return node.value_node.value,
        .ColumnNode => return lookupColumnInRow(row, node.column.column.name, null),
        .IdentifierNode => return lookupColumnInRow(row, node.identifier.name, null),
        .ReferenceNode => {
            if (c := node.reference.column) {
                const tq: string? = if (t := node.reference.table) t.table.name.name else null;
                return lookupColumnInRow(row, c.column.name, tq);
            }
            return SqlValue.nil();
        },
        .ParensNode => {
            if (p := node.parens) return evalExprValue(p.node, row);
            return SqlValue.nil();
        },
        .AliasNode => {
            if (a := node.alias_node) return evalExprValue(a.node, row);
            return SqlValue.nil();
        },
        .UnaryOperationNode => {
            if (u := node.unary_op) {
                if (u.operator.kind == .OperatorNode) {
                    const op = u.operator.operator_node.operator;
                    if (strEq(op, "-")) {
                        const v = evalExprValue(u.operand, row);
                        if (v.isInt()) return SqlValue.fromInt(-v.int_val);
                        if (v.isFloat()) return SqlValue.fromFloat(-v.float_val);
                    } else if (eqIgnoreCase(op, "not")) {
                        return SqlValue.fromBool(!evalPredicate(u.operand, row));
                    }
                }
            }
            return SqlValue.nil();
        },
        .BinaryOperationNode => {
            if (b := node.binary_op) {
                if (b.operator.kind == .OperatorNode) {
                    const op = b.operator.operator_node.operator;
                    if (strEq(op, "+") || strEq(op, "-") || strEq(op, "*") || strEq(op, "/")) {
                        const lv = evalExprValue(b.left_operand, row);
                        const rv = evalExprValue(b.right_operand, row);
                        if (lv.isInt() && rv.isInt()) {
                            if (strEq(op, "+")) return SqlValue.fromInt(lv.int_val + rv.int_val);
                            if (strEq(op, "-")) return SqlValue.fromInt(lv.int_val - rv.int_val);
                            if (strEq(op, "*")) return SqlValue.fromInt(lv.int_val * rv.int_val);
                            if (strEq(op, "/") && rv.int_val != 0) return SqlValue.fromInt(@divTrunc(lv.int_val, rv.int_val));
                        } else if (lv.isNumber() && rv.isNumber()) {
                            const lf = lv.asFloat() ?? 0.0;
                            const rf = rv.asFloat() ?? 0.0;
                            if (strEq(op, "+")) return SqlValue.fromFloat(lf + rf);
                            if (strEq(op, "-")) return SqlValue.fromFloat(lf - rf);
                            if (strEq(op, "*")) return SqlValue.fromFloat(lf * rf);
                            if (strEq(op, "/") && rf != 0.0) return SqlValue.fromFloat(lf / rf);
                        }
                        return SqlValue.nil();
                    }
                }
            }
            return SqlValue.fromBool(evalPredicate(node, row));
        },
        else => return SqlValue.nil(),
    }
}

pub fn evalPredicate(node: CoreNodePtr, row: SqlRow): bool {
    switch (node.kind) {
        .ParensNode => {
            if (p := node.parens) return evalPredicate(p.node, row);
            return false;
        },
        .AndNode => {
            if (a := node.and_node) {
                return evalPredicate(a.left, row) && evalPredicate(a.right, row);
            }
            return false;
        },
        .OrNode => {
            if (o := node.or_node) {
                return evalPredicate(o.left, row) || evalPredicate(o.right, row);
            }
            return false;
        },
        .UnaryOperationNode => {
            if (u := node.unary_op) {
                if (u.operator.kind == .OperatorNode && eqIgnoreCase(u.operator.operator_node.operator, "not")) {
                    return !evalPredicate(u.operand, row);
                }
            }
            return false;
        },
        .BinaryOperationNode => {
            if (b := node.binary_op) {
                if (b.operator.kind != .OperatorNode) return false;
                const op = b.operator.operator_node.operator;
                const lhs = evalExprValue(b.left_operand, row);

                if (eqIgnoreCase(op, "is")) {
                    const rhs = evalExprValue(b.right_operand, row);
                    if (rhs.isNull()) return lhs.isNull();
                    return lhs.equals(rhs);
                }
                if (eqIgnoreCase(op, "is not")) {
                    const rhs = evalExprValue(b.right_operand, row);
                    if (rhs.isNull()) return !lhs.isNull();
                    return !lhs.equals(rhs);
                }
                if (eqIgnoreCase(op, "in") || eqIgnoreCase(op, "not in")) {
                    const negate = eqIgnoreCase(op, "not in");
                    let matched = false;
                    if (b.right_operand.kind == .PrimitiveValueListNode) {
                        const vals = b.right_operand.primitive_value_list.values;
                        let i: usize = 0;
                        while (i < vals.len) : (i += 1) {
                            if (compareSqlValues(lhs, vals[i]) == 0) {
                                matched = true;
                                break;
                            }
                        }
                    } else if (b.right_operand.kind == .ValueListNode) {
                        const vals = b.right_operand.value_list.values;
                        let i: usize = 0;
                        while (i < vals.len) : (i += 1) {
                            const rv = evalExprValue(vals[i], row);
                            if (compareSqlValues(lhs, rv) == 0) {
                                matched = true;
                                break;
                            }
                        }
                    }
                    return if (negate) !matched else matched;
                }
                if (eqIgnoreCase(op, "between")) {
                    if (b.right_operand.kind == .AndNode) {
                        if (an := b.right_operand.and_node) {
                            const lo = evalExprValue(an.left, row);
                            const hi = evalExprValue(an.right, row);
                            return compareSqlValues(lhs, lo) >= 0 && compareSqlValues(lhs, hi) <= 0;
                        }
                    }
                    return false;
                }

                const rhs = evalExprValue(b.right_operand, row);
                if (lhs.isNull() || rhs.isNull()) return false;

                if (strEq(op, "=")) return compareSqlValues(lhs, rhs) == 0;
                if (strEq(op, "!=") || strEq(op, "<>")) return compareSqlValues(lhs, rhs) != 0;
                if (strEq(op, "<")) return compareSqlValues(lhs, rhs) < 0;
                if (strEq(op, "<=")) return compareSqlValues(lhs, rhs) <= 0;
                if (strEq(op, ">")) return compareSqlValues(lhs, rhs) > 0;
                if (strEq(op, ">=")) return compareSqlValues(lhs, rhs) >= 0;
                if (eqIgnoreCase(op, "like")) {
                    if (ls := lhs.asString()) {
                        if (rs := rhs.asString()) return sqlLikeMatch(ls, rs, false);
                    }
                    return false;
                }
                if (eqIgnoreCase(op, "ilike")) {
                    if (ls := lhs.asString()) {
                        if (rs := rhs.asString()) return sqlLikeMatch(ls, rs, true);
                    }
                    return false;
                }
            }
            return false;
        },
        .ValueNode => {
            if (b := node.value_node.value.asBool()) return b;
            if (i := node.value_node.value.asInt()) return i != 0;
            return false;
        },
        .RawNode => {
            if (node.raw_node.sql_fragments.len == 1) {
                const s = node.raw_node.sql_fragments[0];
                if (eqIgnoreCase(s, "true") || strEq(s, "1 = 1")) return true;
                if (eqIgnoreCase(s, "false") || strEq(s, "1 = 0")) return false;
            }
            return true;
        },
        else => return false,
    }
}

// ============================================================================
// InMemoryTable & InMemoryDatabase
// ============================================================================

pub struct InMemoryTable {
    allocator: std.mem.Allocator,
    name: string,
    columns: []const string = [],
    rows: std.ArrayListUnmanaged(SqlRow) = .empty,
    next_auto_id: i64 = 1,

    static fn init(allocator: std.mem.Allocator, name: string, columns: []const string): InMemoryTable! {
        let cols_copy = try unsafe { allocator.alloc(string, columns.len) };
        let i: usize = 0;
        while (i < columns.len) : (i += 1) {
            cols_copy[i] = try unsafe { allocator.dupe(u8, columns[i]) };
        }
        return InMemoryTable{
            allocator: allocator,
            name: try unsafe { allocator.dupe(u8, name) },
            columns: cols_copy,
        };
    }

    fn deinit(*_) {
        _.rows.deinit(_.allocator);
    }

    fn insertRow(*_, row: SqlRow)! {
        try _.rows.append(_.allocator, try row.clone(_.allocator));
        _.next_auto_id += 1;
    }

    fn rowCount(): usize {
        return _.rows.items.len;
    }
}

pub struct InMemoryDatabase {
    allocator: std.mem.Allocator,
    tables: std.ArrayListUnmanaged(InMemoryTable) = .empty,

    static fn init(allocator: std.mem.Allocator): InMemoryDatabase {
        return InMemoryDatabase{ allocator: allocator };
    }

    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.tables.items.len) : (i += 1) {
            _.tables.items[i].deinit();
        }
        _.tables.deinit(_.allocator);
    }

    fn findTableIndex(name: string): usize? {
        let i: usize = 0;
        while (i < _.tables.items.len) : (i += 1) {
            if (strEq(_.tables.items[i].name, name)) return i;
        }
        return null;
    }

    fn tableCount(): usize {
        return _.tables.items.len;
    }

    fn hasTable(name: string): bool {
        return _.findTableIndex(name) != null;
    }

    fn extractTableName(node: CoreNodePtr): string {
        if (node.kind == .TableNode) return node.table.table.name.name;
        if (node.kind == .AliasNode) {
            if (a := node.alias_node) return _.extractTableName(a.node);
        }
        return "";
    }

    fn extractTableAlias(node: CoreNodePtr): string {
        if (node.kind == .AliasNode) {
            if (a := node.alias_node) {
                if (a.alias.kind == .IdentifierNode) return a.alias.identifier.name;
            }
        }
        return _.extractTableName(node);
    }

    fn executeCreateTable(*_, ct: CreateTableNode): QueryResult! {
        const tname = ct.table.table.name.name;
        if (_.hasTable(tname)) {
            if (ct.if_not_exists) return QueryResult.empty();
            return err.TableAlreadyExists;
        }
        let col_names = try unsafe { _.allocator.alloc(string, ct.columns.len) };
        let i: usize = 0;
        while (i < ct.columns.len) : (i += 1) {
            col_names[i] = ct.columns[i].column.column.name;
        }
        try _.tables.append(_.allocator, try InMemoryTable.init(_.allocator, tname, col_names));
        return QueryResult.empty();
    }

    fn executeDropTable(*_, dt: DropTableNode): QueryResult! {
        const tname = dt.table.table.name.name;
        if (idx := _.findTableIndex(tname)) {
            _.tables.items[idx].deinit();
            * = _.tables.orderedRemove(idx);
            return QueryResult.empty();
        }
        if (dt.if_exists) return QueryResult.empty();
        return err.TableNotFound;
    }

    fn projectRow(row: SqlRow, selections: []const SelectionNode): SqlRow! {
        if (selections.len == 0) return try row.clone(_.allocator);
        let fields: std.ArrayListUnmanaged(SqlField) = .empty;
        let i: usize = 0;
        while (i < selections.len) : (i += 1) {
            const sel_node = selections[i].selection;
            if (sel_node.kind == .SelectAllNode) {
                let f: usize = 0;
                while (f < row.fields.len) : (f += 1) {
                    try fields.append(_.allocator, SqlField{
                        key: try unsafe { _.allocator.dupe(u8, row.fields[f].key) },
                        value: try row.fields[f].value.clone(_.allocator),
                    });
                }
            } else if (sel_node.kind == .ReferenceNode && sel_node.reference.is_select_all) {
                let f: usize = 0;
                while (f < row.fields.len) : (f += 1) {
                    try fields.append(_.allocator, SqlField{
                        key: try unsafe { _.allocator.dupe(u8, row.fields[f].key) },
                        value: try row.fields[f].value.clone(_.allocator),
                    });
                }
            } else if (sel_node.kind == .AliasNode) {
                if (a := sel_node.alias_node) {
                    const out_key = if (a.alias.kind == .IdentifierNode) a.alias.identifier.name else "col";
                    const val = evalExprValue(a.node, row);
                    try fields.append(_.allocator, SqlField{
                        key: try unsafe { _.allocator.dupe(u8, out_key) },
                        value: try val.clone(_.allocator),
                    });
                }
            } else if (sel_node.kind == .ReferenceNode) {
                const out_key = if (c := sel_node.reference.column) c.column.name else "col";
                const val = evalExprValue(sel_node, row);
                try fields.append(_.allocator, SqlField{
                    key: try unsafe { _.allocator.dupe(u8, out_key) },
                    value: try val.clone(_.allocator),
                });
            } else {
                const val = evalExprValue(sel_node, row);
                const out_key = try std.fmt.allocPrint(_.allocator, "col_{d}", .{i});
                try fields.append(_.allocator, SqlField{
                    key: out_key,
                    value: try val.clone(_.allocator),
                });
            }
        }
        return SqlRow.fromFields(try fields.toOwnedSlice(_.allocator));
    }

    fn executeInsert(*_, q: InsertQueryNode): QueryResult! {
        const into = q.into ?? return err.TableNotFound;
        const tidx = _.findTableIndex(into.table.name.name) ?? return err.TableNotFound;
        let inserted_rows: std.ArrayListUnmanaged(SqlRow) = .empty;
        let count: u64 = 0;
        let last_id: i64? = null;

        if (vn := q.values_node) {
            let r: usize = 0;
            while (r < vn.rows.len) : (r += 1) {
                const row_expr = vn.rows[r];
                let fields: std.ArrayListUnmanaged(SqlField) = .empty;
                if (row_expr.kind == .PrimitiveValueListNode) {
                    const vals = row_expr.primitive_value_list.values;
                    let c: usize = 0;
                    while (c < q.columns.len && c < vals.len) : (c += 1) {
                        try fields.append(_.allocator, SqlField{
                            key: try unsafe { _.allocator.dupe(u8, q.columns[c].column.name) },
                            value: try vals[c].clone(_.allocator),
                        });
                    }
                } else if (row_expr.kind == .ValueListNode) {
                    const vals = row_expr.value_list.values;
                    let c: usize = 0;
                    while (c < q.columns.len && c < vals.len) : (c += 1) {
                        const ev = evalExprValue(vals[c], SqlRow.empty());
                        try fields.append(_.allocator, SqlField{
                            key: try unsafe { _.allocator.dupe(u8, q.columns[c].column.name) },
                            value: try ev.clone(_.allocator),
                        });
                    }
                }
                const new_row = SqlRow.fromFields(try fields.toOwnedSlice(_.allocator));
                last_id = _.tables.items[tidx].next_auto_id;
                try _.tables.items[tidx].insertRow(new_row);
                count += 1;
                if (ret := q.returning) {
                    try inserted_rows.append(_.allocator, try _.projectRow(new_row, ret.selections));
                }
            }
        }

        return QueryResult{
            rows: try inserted_rows.toOwnedSlice(_.allocator),
            insert_id: last_id,
            num_affected_rows: count,
        };
    }

    fn executeSelect(*_, q: SelectQueryNode): QueryResult! {
        let working_rows = ManagedVec<SqlRow>.init(_.allocator);

        if (f := q.from) {
            if (f.froms.len > 0) {
                const base_name = _.extractTableName(f.froms[0]);
                const base_alias = _.extractTableAlias(f.froms[0]);
                const tidx = _.findTableIndex(base_name) ?? return err.TableNotFound;
                let r: usize = 0;
                while (r < _.tables.items[tidx].rows.items.len) : (r += 1) {
                    const src = _.tables.items[tidx].rows.items[r];
                    let fields: std.ArrayListUnmanaged(SqlField) = .empty;
                    let fi: usize = 0;
                    while (fi < src.fields.len) : (fi += 1) {
                        try fields.append(_.allocator, SqlField{
                            key: try std.fmt.allocPrint(_.allocator, "{s}.{s}", .{ base_alias, src.fields[fi].key }),
                            value: try src.fields[fi].value.clone(_.allocator),
                        });
                        try fields.append(_.allocator, SqlField{
                            key: try unsafe { _.allocator.dupe(u8, src.fields[fi].key) },
                            value: try src.fields[fi].value.clone(_.allocator),
                        });
                    }
                    try working_rows.push(SqlRow.fromFields(try fields.toOwnedSlice(_.allocator)));
                }
            }
        } else {
            // SELECT without FROM -> single empty row
            try working_rows.push(SqlRow.empty());
        }

        // Apply JOINs (InnerJoin / LeftJoin / CrossJoin)
        let ji: usize = 0;
        while (ji < q.joins.len) : (ji += 1) {
            const jn = q.joins[ji];
            const j_name = _.extractTableName(jn.table);
            const j_alias = _.extractTableAlias(jn.table);
            const jtidx = _.findTableIndex(j_name) ?? return err.TableNotFound;
            let joined = ManagedVec<SqlRow>.init(_.allocator);

            let li: usize = 0;
            while (li < working_rows.items.len) : (li += 1) {
                const lrow = working_rows.items[li];
                let matched_any = false;
                let ri: usize = 0;
                while (ri < _.tables.items[jtidx].rows.items.len) : (ri += 1) {
                    const rrow = _.tables.items[jtidx].rows.items[ri];
                    let merged: std.ArrayListUnmanaged(SqlField) = .empty;
                    let lf: usize = 0;
                    while (lf < lrow.fields.len) : (lf += 1) {
                        try merged.append(_.allocator, lrow.fields[lf]);
                    }
                    let rf: usize = 0;
                    while (rf < rrow.fields.len) : (rf += 1) {
                        try merged.append(_.allocator, SqlField{
                            key: try std.fmt.allocPrint(_.allocator, "{s}.{s}", .{ j_alias, rrow.fields[rf].key }),
                            value: try rrow.fields[rf].value.clone(_.allocator),
                        });
                    }
                    const cand = SqlRow.fromFields(try merged.toOwnedSlice(_.allocator));
                    const ok = if (on_n := jn.on) evalPredicate(on_n.on, cand) else true;
                    if (ok) {
                        matched_any = true;
                        try joined.push(cand);
                    }
                }
                if (!matched_any && jn.join_type == .LeftJoin) {
                    try joined.push(lrow);
                }
            }
            working_rows = joined;
        }

        // Apply WHERE filter
        let filtered = ManagedVec<SqlRow>.init(_.allocator);
        let wi: usize = 0;
        while (wi < working_rows.items.len) : (wi += 1) {
            if (wh := q.where) {
                if (!evalPredicate(wh.where, working_rows.items[wi])) continue;
            }
            try filtered.push(working_rows.items[wi]);
        }

        // Apply ORDER BY (insertion sort)
        if (ob := q.order_by) {
            if (ob.items.len > 0) {
                let si: usize = 1;
                while (si < filtered.items.len) : (si += 1) {
                    const key_row = filtered.items[si];
                    let sj: usize = si;
                    while (sj > 0 && compareRowsByOrderBy(filtered.items[sj - 1], key_row, ob) > 0) {
                        filtered.items[sj] = filtered.items[sj - 1];
                        sj -= 1;
                    }
                    filtered.items[sj] = key_row;
                }
            }
        }

        // Apply OFFSET & LIMIT
        let start_idx: usize = 0;
        if (off := q.offset) {
            if (off.offset.kind == .ValueNode) {
                if (iv := off.offset.value_node.value.asInt()) {
                    if (iv > 0) start_idx = usize(iv);
                }
            }
        }
        if (start_idx > filtered.items.len) start_idx = filtered.items.len;

        let end_idx: usize = filtered.items.len;
        if (lim := q.limit) {
            if (lim.limit.kind == .ValueNode) {
                if (iv := lim.limit.value_node.value.asInt()) {
                    if (iv >= 0) {
                        const cap_end = start_idx + usize(iv);
                        if (cap_end < end_idx) end_idx = cap_end;
                    }
                }
            }
        }

        // Project final rows
        let out_rows: std.ArrayListUnmanaged(SqlRow) = .empty;
        let pi: usize = start_idx;
        while (pi < end_idx) : (pi += 1) {
            try out_rows.append(_.allocator, try _.projectRow(filtered.items[pi], q.selections));
        }

        return QueryResult.withRows(try out_rows.toOwnedSlice(_.allocator));
    }

    fn executeUpdate(*_, q: UpdateQueryNode): QueryResult! {
        const tbl_node = q.table ?? return err.TableNotFound;
        const tname = _.extractTableName(tbl_node);
        const tidx = _.findTableIndex(tname) ?? return err.TableNotFound;
        let updated_count: u64 = 0;
        let ret_rows: std.ArrayListUnmanaged(SqlRow) = .empty;

        let r: usize = 0;
        while (r < _.tables.items[tidx].rows.items.len) : (r += 1) {
            const cur_row = _.tables.items[tidx].rows.items[r];
            if (wh := q.where) {
                if (!evalPredicate(wh.where, cur_row)) continue;
            }
            let new_fields = try unsafe { _.allocator.alloc(SqlField, cur_row.fields.len) };
            let fi: usize = 0;
            while (fi < cur_row.fields.len) : (fi += 1) {
                new_fields[fi] = SqlField{
                    key: cur_row.fields[fi].key,
                    value: cur_row.fields[fi].value,
                };
            }
            let ui: usize = 0;
            while (ui < q.updates.len) : (ui += 1) {
                const col_name = if (q.updates[ui].column.kind == .ColumnNode) q.updates[ui].column.column.column.name else "";
                const new_val = evalExprValue(q.updates[ui].value, cur_row);
                let k: usize = 0;
                while (k < new_fields.len) : (k += 1) {
                    if (strEq(new_fields[k].key, col_name)) {
                        new_fields[k].value = try new_val.clone(_.allocator);
                    }
                }
            }
            const next_row = SqlRow.fromFields(new_fields);
            _.tables.items[tidx].rows.items[r] = next_row;
            updated_count += 1;
            if (ret := q.returning) {
                try ret_rows.append(_.allocator, try _.projectRow(next_row, ret.selections));
            }
        }

        return QueryResult{
            rows: try ret_rows.toOwnedSlice(_.allocator),
            num_affected_rows: updated_count,
        };
    }

    fn executeDelete(*_, q: DeleteQueryNode): QueryResult! {
        if (q.from.froms.len == 0) return err.TableNotFound;
        const tname = _.extractTableName(q.from.froms[0]);
        const tidx = _.findTableIndex(tname) ?? return err.TableNotFound;
        let deleted_count: u64 = 0;
        let ret_rows: std.ArrayListUnmanaged(SqlRow) = .empty;
        let kept = ManagedVec<SqlRow>.init(_.allocator);

        let r: usize = 0;
        while (r < _.tables.items[tidx].rows.items.len) : (r += 1) {
            const cur_row = _.tables.items[tidx].rows.items[r];
            const should_delete = if (wh := q.where) evalPredicate(wh.where, cur_row) else true;
            if (should_delete) {
                deleted_count += 1;
                if (ret := q.returning) {
                    try ret_rows.append(_.allocator, try _.projectRow(cur_row, ret.selections));
                }
            } else {
                try kept.push(cur_row);
            }
        }

        _.tables.items[tidx].rows.deinit(_.allocator);
        _.tables.items[tidx].rows = kept;

        return QueryResult{
            rows: try ret_rows.toOwnedSlice(_.allocator),
            num_affected_rows: deleted_count,
        };
    }

    fn executeNode(*_, node: OperationNode): QueryResult! {
        switch (node.category) {
            .Dml => {
                if (d := node.dml) {
                    switch (d.kind) {
                        .SelectQueryNode => {
                            if (q := d.select_query) return try _.executeSelect(q);
                        },
                        .InsertQueryNode => {
                            if (q := d.insert_query) return try _.executeInsert(q);
                        },
                        .UpdateQueryNode => {
                            if (q := d.update_query) return try _.executeUpdate(q);
                        },
                        .DeleteQueryNode => {
                            if (q := d.delete_query) return try _.executeDelete(q);
                        },
                        else => return err.UnsupportedQuery,
                    }
                }
            },
            .Ddl => {
                if (d := node.ddl) {
                    switch (d.kind) {
                        .CreateTableNode => {
                            if (ct := d.create_table) return try _.executeCreateTable(ct);
                        },
                        .DropTableNode => {
                            if (dt := d.drop_table) return try _.executeDropTable(dt);
                        },
                        else => return err.UnsupportedQuery,
                    }
                }
            },
            else => return err.UnsupportedQuery,
        }
        return err.UnsupportedQuery;
    }

    fn runCreateTable(*_, b: CreateTableBuilder): QueryResult! {
        return try _.executeNode(b.toOperationNode());
    }

    fn runDropTable(*_, b: DropTableBuilder): QueryResult! {
        return try _.executeNode(b.toOperationNode());
    }

    fn runInsert(*_, b: InsertQueryBuilder): QueryResult! {
        return try _.executeNode(b.toOperationNode());
    }

    fn runSelect(*_, b: SelectQueryBuilder): QueryResult! {
        return try _.executeNode(b.toOperationNode());
    }

    fn runUpdate(*_, b: UpdateQueryBuilder): QueryResult! {
        return try _.executeNode(b.toOperationNode());
    }

    fn runDelete(*_, b: DeleteQueryBuilder): QueryResult! {
        return try _.executeNode(b.toOperationNode());
    }
}

fn compareRowsByOrderBy(a: SqlRow, b: SqlRow, ob: OrderByNode): i32 {
    let i: usize = 0;
    while (i < ob.items.len) : (i += 1) {
        const item = ob.items[i];
        const va = evalExprValue(item.expr, a);
        const vb = evalExprValue(item.expr, b);
        let cmp = compareSqlValues(va, vb);
        if (cmp != 0) {
            if (dir := item.direction) {
                if (dir == .Desc) cmp = -cmp;
            }
            return cmp;
        }
    }
    return 0;
}
