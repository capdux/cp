// Tests for is-reference (npm/is-reference@3.0.3)
import { test, expect } from "cap:test";
import { Node, NodeType, isReference, is_reference } from "is-reference";

test("is-reference: standalone identifier is a reference", () => {
    const id = Node{ node_type: .Identifier, name: "foo" };
    expect(isReference(&id, null)).toBe(true);
    const parent = Node{ node_type: .Other };
    expect(is_reference(&id, &parent)).toBe(true);
});

test("is-reference: MemberExpression object vs property", () => {
    const obj = Node{ node_type: .Identifier, name: "foo" };
    const prop = Node{ node_type: .Identifier, name: "bar" };
    const mem = Node{ node_type: .MemberExpression, computed: false, object: &obj, property: &prop };
    expect(isReference(&obj, &mem)).toBe(true);
    expect(isReference(&prop, &mem)).toBe(false);
    expect(isReference(&mem, null)).toBe(true);

    const computed_mem = Node{ node_type: .MemberExpression, computed: true, object: &obj, property: &prop };
    expect(isReference(&prop, &computed_mem)).toBe(true);
    expect(isReference(&computed_mem, null)).toBe(false);
});

test("is-reference: Property, PropertyDefinition, MethodDefinition, MetaProperty", () => {
    const key = Node{ node_type: .Identifier, name: "bar" };
    const val = Node{ node_type: .Identifier, name: "foo" };
    const prop = Node{ node_type: .Property, computed: false, value: &val };
    expect(isReference(&key, &prop)).toBe(false);
    expect(isReference(&val, &prop)).toBe(true);

    const computed_prop = Node{ node_type: .Property, computed: true, value: &val };
    expect(isReference(&key, &computed_prop)).toBe(true);

    const prop_def = Node{ node_type: .PropertyDefinition, computed: false, value: &val };
    expect(isReference(&key, &prop_def)).toBe(false);
    expect(isReference(&val, &prop_def)).toBe(true);

    const method_def = Node{ node_type: .MethodDefinition, computed: false };
    expect(isReference(&key, &method_def)).toBe(false);
    const comp_method = Node{ node_type: .MethodDefinition, computed: true };
    expect(isReference(&key, &comp_method)).toBe(true);

    const meta = Node{ node_type: .Identifier, name: "import" };
    const meta_prop = Node{ node_type: .MetaProperty, meta: &meta };
    expect(isReference(&meta, &meta_prop)).toBe(true);
    expect(isReference(&key, &meta_prop)).toBe(false);
});

test("is-reference: ExportSpecifier, ImportSpecifier, Labels", () => {
    const local = Node{ node_type: .Identifier, name: "foo" };
    const exported = Node{ node_type: .Identifier, name: "bar" };
    const exp = Node{ node_type: .ExportSpecifier, local: &local };
    expect(isReference(&local, &exp)).toBe(true);
    expect(isReference(&exported, &exp)).toBe(false);

    const imp = Node{ node_type: .ImportSpecifier, local: &local };
    expect(isReference(&local, &imp)).toBe(true);
    expect(isReference(&exported, &imp)).toBe(false);

    const label = Node{ node_type: .LabeledStatement };
    const brk = Node{ node_type: .BreakStatement };
    const cont = Node{ node_type: .ContinueStatement };
    expect(isReference(&local, &label)).toBe(false);
    expect(isReference(&local, &brk)).toBe(false);
    expect(isReference(&local, &cont)).toBe(false);
});
