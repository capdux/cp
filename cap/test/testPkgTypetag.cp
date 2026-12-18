// cap/test/testPkgTypetag.cp — Comprehensive unit tests for typetag package
import { test, expect } from "cap:test";
import {
    ContentKind,
    ContentStore,
    ContentDeserializer,
    ContentSerializer,
    DeserResult,
    ErasedValue,
    Registry,
    TagConfig,
    TagFormatKind,
    InternallyTaggedSerializer,
    expectStr,
    parseJson,
    toJsonString,
    serializeTagged,
    deserializeTagged,
    serializeTaggedToJson,
    deserializeTaggedFromJson,
    bytesEq,
} from "typetag";

fn deserPageLoad(store: *ContentStore, content_id: usize): DeserResult<ErasedValue> {
    const u_res = ContentDeserializer.new(content_id).deserializeUnit(store);
    if (!u_res.ok) {
        return DeserResult<ErasedValue>.fail(u_res.err);
    }
    return DeserResult<ErasedValue>.success(ErasedValue.new(1, "PageLoad", content_id, "PageLoad()"));
}

fn deserClick(store: *ContentStore, content_id: usize): DeserResult<ErasedValue> {
    const x_opt = store.mapGetByStr(content_id, "x");
    const y_opt = store.mapGetByStr(content_id, "y");
    if (x_id := x_opt) {
        if (y_id := y_opt) {
            const x_res = ContentDeserializer.new(x_id).deserializeI32(store);
            const y_res = ContentDeserializer.new(y_id).deserializeI32(store);
            if (x_res.ok && y_res.ok) {
                return DeserResult<ErasedValue>.success(ErasedValue.new(2, "Click", content_id, "Click(x,y)"));
            }
        }
    }
    return DeserResult<ErasedValue>.fail(ContentDeserializer.new(content_id).deserializeI32(store).err);
}

fn makeWebEventRegistry(): Registry {
    let reg = Registry.new("WebEvent");
    reg.register("PageLoad", deserPageLoad);
    reg.register("Click", deserClick);
    return reg;
}

test("typetag: externally tagged serialize & deserialize roundtrip", () => {
    let store = ContentStore.new();
    const reg = makeWebEventRegistry();
    const cfg = TagConfig.externallyTagged("WebEvent");

    let s = ContentSerializer.new().serializeStruct("Click");
    s.serializeField(*store, "x", store.addI32(10));
    s.serializeField(*store, "y", store.addI32(20));
    const payload = s.end(*store);
    expect(payload.ok).toBe(true);

    const json_res = serializeTaggedToJson(*store, cfg, "Click", payload.value);
    expect(json_res.ok).toBe(true);
    expect(bytesEq(json_res.value.asSlice(), "{\"Click\":{\"x\":10,\"y\":20}}")).toBe(true);

    const deser_res = deserializeTaggedFromJson(*store, cfg, json_res.value.asSlice(), reg);
    expect(deser_res.ok).toBe(true);
    expect(deser_res.value.type_id == 2).toBe(true);
    expect(bytesEq(deser_res.value.tag_name, "Click")).toBe(true);
});

test("typetag: internally tagged serialize, deserialize, default variant, and tag collision", () => {
    let store = ContentStore.new();
    const reg = makeWebEventRegistry();
    const cfg = TagConfig.internallyTagged("WebEvent", "type");

    let s = ContentSerializer.new().serializeStruct("Click");
    s.serializeField(*store, "x", store.addI32(7));
    s.serializeField(*store, "y", store.addI32(9));
    const payload = s.end(*store);
    expect(payload.ok).toBe(true);

    const json_res = serializeTaggedToJson(*store, cfg, "Click", payload.value);
    expect(json_res.ok).toBe(true);
    expect(bytesEq(json_res.value.asSlice(), "{\"type\":\"Click\",\"x\":7,\"y\":9}")).toBe(true);

    const deser_res = deserializeTaggedFromJson(*store, cfg, "{\"x\":7,\"type\":\"Click\",\"y\":9}", reg);
    expect(deser_res.ok).toBe(true);
    expect(deser_res.value.type_id == 2).toBe(true);

    // Default variant fallback when tag is absent
    const cfg_def = TagConfig.internallyTaggedWithDefault("WebEvent", "type", "PageLoad");
    const def_res = deserializeTaggedFromJson(*store, cfg_def, "{}", reg);
    expect(def_res.ok).toBe(true);
    expect(def_res.value.type_id == 1).toBe(true);

    // expectStr check for tag collision detection
    const str_id = store.addStr("Click");
    expect(expectStr(&store, str_id, "Click").isOk()).toBe(true);
    expect(expectStr(&store, str_id, "Other").isErr()).toBe(true);
    const num_id = store.addI32(42);
    expect(expectStr(&store, num_id, "42").unexpected.isNonStr()).toBe(true);
});

test("typetag: adjacently tagged serialize & deserialize (out-of-order + seq + duplicate tag)", () => {
    let store = ContentStore.new();
    let reg = makeWebEventRegistry();
    const cfg = TagConfig.adjacentlyTagged("WebEvent", "t", "c");

    let s = ContentSerializer.new().serializeStruct("Click");
    s.serializeField(*store, "x", store.addI32(3));
    s.serializeField(*store, "y", store.addI32(4));
    const payload = s.end(*store);
    expect(payload.ok).toBe(true);

    const json_res = serializeTaggedToJson(*store, cfg, "Click", payload.value);
    expect(json_res.ok).toBe(true);
    expect(bytesEq(json_res.value.asSlice(), "{\"t\":\"Click\",\"c\":{\"x\":3,\"y\":4}}")).toBe(true);

    // Content before tag
    const deser_rev = deserializeTaggedFromJson(*store, cfg, "{\"c\":{\"x\":3,\"y\":4},\"t\":\"Click\"}", reg);
    expect(deser_rev.ok).toBe(true);
    expect(deser_rev.value.type_id == 2).toBe(true);

    // Sequence form ["PageLoad", null]
    const deser_seq = deserializeTaggedFromJson(*store, cfg, "[\"PageLoad\", null]", reg);
    expect(deser_seq.ok).toBe(true);
    expect(deser_seq.value.type_id == 1).toBe(true);

    // Duplicate tag registration becomes non-unique error
    reg.register("Click", deserClick);
    expect(reg.isDuplicate("Click")).toBe(true);
    const dup_res = deserializeTaggedFromJson(*store, cfg, "{\"t\":\"Click\",\"c\":{\"x\":1,\"y\":2}}", reg);
    expect(dup_res.isErr()).toBe(true);
    expect(dup_res.err.isDuplicateTag()).toBe(true);

    // Unknown variant error
    const unk_res = deserializeTaggedFromJson(*store, cfg, "{\"t\":\"Missing\",\"c\":null}", reg);
    expect(unk_res.isErr()).toBe(true);
    expect(unk_res.err.isUnknownVariant()).toBe(true);
});
