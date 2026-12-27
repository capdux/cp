// Origin: https://github.com/a2ui-project/a2ui (Apache-2.0, commit dcc9f18) — blueprints/modules/a2ui_core.blueprint.md (a2ui.core.state)
// Pure Safe CP Strict-RAII Surface, Component, and SurfaceGroup reactive state models.

import std from "std";
import { OwnedStr, OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { DataModel, DataModelError, StrSpan } from "./dataModel.cp";

pub err StateError {
    OutOfMemory,
    DuplicateComponentId,
    DuplicateSurfaceId,
    SurfaceNotFound,
    ComponentNotFound,
    DataError,
}

/// RAII list of owned strings stored in a flat byte buffer + span table.
pub struct StringList {
    buf: OwnedBytes;
    spans: ManagedVec<StrSpan>;

    static fn init(alloc: std.mem.Allocator): StringList {
        return StringList{
            buf: OwnedBytes.init(alloc),
            spans: ManagedVec<StrSpan>.init(alloc),
        };
    }

    fn count(): usize {
        return _.spans.length();
    }

    fn isEmpty(): bool {
        return _.spans.isEmpty();
    }

    fn get(idx: usize): string? {
        if (sp := _.spans.get(idx)) {
            const raw = _.buf.asSlice();
            if (sp.start + sp.len <= raw.len) {
                return raw[sp.start .. sp.start + sp.len];
            }
        }
        return null;
    }

    fn contains(val: string): bool {
        const raw = _.buf.asSlice();
        let i: usize = 0;
        while (i < _.spans.length()) : (i += 1) {
            if (sp := _.spans.get(i)) {
                if (sp.start + sp.len <= raw.len && std.mem.eql(u8, raw[sp.start .. sp.start + sp.len], val)) {
                    return true;
                }
            }
        }
        return false;
    }

    fn push(*_, val: string): void ! StateError {
        const start = _.buf.length();
        _.buf.appendSlice(val) catch return StateError.OutOfMemory;
        _.spans.push(StrSpan{ start: start, len: val.len }) catch return StateError.OutOfMemory;
    }

    fn pushUnique(*_, val: string): void ! StateError {
        if (_.contains(val)) return;
        _.push(val)?;
    }

    fn clear(*_) {
        _.buf.clear();
        _.spans.clear();
    }

    fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.spans.deinit();
        _.buf.deinit();
    }
}

/// Single component instance on a surface.
pub struct ComponentModel {
    id: OwnedStr;
    component_type: OwnedStr;
    catalog_id: OwnedStr;
    props_json: OwnedStr;
    accessibility_json: OwnedStr;
    revision: u64 = 1;

    static fn init(
        alloc: std.mem.Allocator,
        id: string,
        component_type: string,
        catalog_id: string,
        props_json: string,
        accessibility_json: string,
    ): ComponentModel ! StateError {
        let id_s = OwnedStr.fromSlice(alloc, id) catch return StateError.OutOfMemory;
        errdefer id_s.deinit();
        let type_s = OwnedStr.fromSlice(alloc, component_type) catch return StateError.OutOfMemory;
        errdefer type_s.deinit();
        let cat_s = OwnedStr.fromSlice(alloc, catalog_id) catch return StateError.OutOfMemory;
        errdefer cat_s.deinit();
        let props_s = OwnedStr.fromSlice(alloc, if (props_json.len == 0) "{}" else props_json) catch return StateError.OutOfMemory;
        errdefer props_s.deinit();
        let acc_s = OwnedStr.fromSlice(alloc, accessibility_json) catch return StateError.OutOfMemory;
        errdefer acc_s.deinit();

        return ComponentModel{
            id: move id_s,
            component_type: move type_s,
            catalog_id: move cat_s,
            props_json: move props_s,
            accessibility_json: move acc_s,
            revision: 1,
        };
    }

    fn getId(): string {
        return _.id.asSlice();
    }

    fn getType(): string {
        return _.component_type.asSlice();
    }

    fn getCatalogId(): string {
        return _.catalog_id.asSlice();
    }

    fn getPropsJson(): string {
        return _.props_json.asSlice();
    }

    fn getAccessibilityJson(): string {
        return _.accessibility_json.asSlice();
    }

    fn getRevision(): u64 {
        return _.revision;
    }

    fn updateProps(*_, props_json: string, accessibility_json: string): void ! StateError {
        _.props_json.clear();
        _.props_json.appendSlice(if (props_json.len == 0) "{}" else props_json) catch return StateError.OutOfMemory;
        _.accessibility_json.clear();
        _.accessibility_json.appendSlice(accessibility_json) catch return StateError.OutOfMemory;
        _.revision += 1;
    }

    fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.accessibility_json.deinit();
        _.props_json.deinit();
        _.catalog_id.deinit();
        _.component_type.deinit();
        _.id.deinit();
    }
}

/// Manages the flat component registry of a single surface.
pub struct SurfaceComponentsModel {
    alloc: std.mem.Allocator;
    items: ManagedVec<ComponentModel>;
    index_map: ManagedStringMap<usize>;

    static fn init(alloc: std.mem.Allocator): SurfaceComponentsModel {
        return SurfaceComponentsModel{
            alloc: alloc,
            items: ManagedVec<ComponentModel>.init(alloc),
            index_map: ManagedStringMap<usize>.init(alloc),
        };
    }

    fn count(): usize {
        return _.items.length();
    }

    fn isEmpty(): bool {
        return _.items.isEmpty();
    }

    fn contains(id: string): bool {
        return _.index_map.contains(id);
    }

    fn hasRoot(): bool {
        return _.index_map.contains("root");
    }

    fn hasRootId(root_id: string): bool {
        return _.index_map.contains(root_id);
    }

    fn getIndex(id: string): usize? {
        return _.index_map.get(id);
    }

    fn get(*_, id: string): (*const ComponentModel)? {
        if (idx := _.index_map.get(id)) {
            if (idx < _.items.length()) {
                return &_.items.buf[idx];
            }
        }
        return null;
    }

    fn getMut(*_, id: string): (*ComponentModel)? {
        if (idx := _.index_map.get(id)) {
            return _.items.atMut(idx);
        }
        return null;
    }

    /// Adds a new component; rejects duplicate IDs with `StateError.DuplicateComponentId`.
    fn addComponent(
        *_,
        id: string,
        component_type: string,
        catalog_id: string,
        props_json: string,
        accessibility_json: string,
    ): void ! StateError {
        if (_.index_map.contains(id)) return StateError.DuplicateComponentId;
        let comp = ComponentModel.init(_.alloc, id, component_type, catalog_id, props_json, accessibility_json)?;
        const idx = _.items.length();
        _.items.push(move comp) catch return StateError.OutOfMemory;
        _.index_map.put(id, idx) catch return StateError.OutOfMemory;
    }

    /// Inserts or updates a component.
    /// Returns `true` when newly inserted or replaced (type/catalogId changed), `false` on in-place update.
    fn upsertComponent(
        *_,
        id: string,
        component_type: string,
        catalog_id: string,
        props_json: string,
        accessibility_json: string,
    ): bool ! StateError {
        if (idx := _.index_map.get(id)) {
            if (existing := _.items.atMut(idx)) {
                const same_type = std.mem.eql(u8, existing.getType(), component_type);
                const same_cat = std.mem.eql(u8, existing.getCatalogId(), catalog_id);
                if (same_type && same_cat) {
                    existing.updateProps(props_json, accessibility_json)?;
                    return false;
                }
                let replacement = ComponentModel.init(
                    _.alloc,
                    id,
                    component_type,
                    catalog_id,
                    props_json,
                    accessibility_json,
                )?;
                existing.deinit();
                existing.* = move replacement;
                return true;
            }
        }
        _.addComponent(id, component_type, catalog_id, props_json, accessibility_json)?;
        return true;
    }

    /// Removes a component by ID. Returns `true` if removed, `false` if not found.
    fn removeComponent(*_, id: string): bool {
        const idx = _.index_map.fetchRemove(id) orelse return false;
        if (idx >= _.items.length()) return false;
        const last_idx = _.items.length() - 1;
        if (target := _.items.atMut(idx)) {
            target.deinit();
        }
        if (idx != last_idx) {
            if (last_comp := _.items.atMut(last_idx)) {
                if (dst := _.items.atMut(idx)) {
                    dst.* = last_comp.*;
                }
                if (moved_slot := _.items.atMut(idx)) {
                    _.index_map.put(moved_slot.getId(), idx) catch {};
                }
            }
        }
        _.items.len = last_idx;
        _.items.items = _.items.buf[0..last_idx];
        return true;
    }

    fn allIds(): StringList ! StateError {
        let out = StringList.init(_.alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.items.length()) : (i += 1) {
            out.push(_.items.buf[i].getId())?;
        }
        return out;
    }

    fn clear(*_) {
        let i: usize = 0;
        while (i < _.items.length()) : (i += 1) {
            if (comp := _.items.atMut(i)) {
                comp.deinit();
            }
        }
        _.items.clear();
        _.index_map.clearRetainingCapacity();
    }

    fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.items.length()) : (i += 1) {
            if (comp := _.items.atMut(i)) {
                comp.deinit();
            }
        }
        _.index_map.deinit();
        _.items.deinit();
    }
}

/// Container for a single active A2UI surface: components, data model, and dirty tracking.
pub struct SurfaceModel {
    alloc: std.mem.Allocator;
    surface_id: OwnedStr;
    catalog_id: OwnedStr;
    root_id: OwnedStr;
    send_data_model: bool = false;
    components: SurfaceComponentsModel;
    data_model: DataModel;
    dirty_components: StringList;

    static fn init(
        alloc: std.mem.Allocator,
        surface_id: string,
        catalog_id: string,
        send_data_model: bool,
    ): SurfaceModel ! StateError {
        let sid = OwnedStr.fromSlice(alloc, surface_id) catch return StateError.OutOfMemory;
        errdefer sid.deinit();
        let cid = OwnedStr.fromSlice(alloc, catalog_id) catch return StateError.OutOfMemory;
        errdefer cid.deinit();
        let rid = OwnedStr.fromSlice(alloc, "root") catch return StateError.OutOfMemory;
        errdefer rid.deinit();
        let dm = DataModel.init(alloc) catch return StateError.DataError;
        errdefer dm.deinit();

        return SurfaceModel{
            alloc: alloc,
            surface_id: move sid,
            catalog_id: move cid,
            root_id: move rid,
            send_data_model: send_data_model,
            components: SurfaceComponentsModel.init(alloc),
            data_model: move dm,
            dirty_components: StringList.init(alloc),
        };
    }

    fn getSurfaceId(): string {
        return _.surface_id.asSlice();
    }

    fn getCatalogId(): string {
        return _.catalog_id.asSlice();
    }

    fn getRootId(): string {
        return _.root_id.asSlice();
    }

    fn isSendDataModel(): bool {
        return _.send_data_model;
    }

    fn setRootId(*_, root_id: string): void ! StateError {
        _.root_id.clear();
        _.root_id.appendSlice(root_id) catch return StateError.OutOfMemory;
    }

    fn markComponentDirty(*_, comp_id: string): void ! StateError {
        _.dirty_components.pushUnique(comp_id)?;
    }

    fn dirtyComponentCount(): usize {
        return _.dirty_components.count();
    }

    fn takeDirtyComponents(*_): StringList ! StateError {
        let out = StringList.init(_.alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.dirty_components.count()) : (i += 1) {
            if (cid := _.dirty_components.get(i)) {
                out.push(cid)?;
            }
        }
        _.dirty_components.clear();
        return out;
    }

    fn upsertComponent(
        *_,
        id: string,
        component_type: string,
        catalog_id: string,
        props_json: string,
        accessibility_json: string,
    ): bool ! StateError {
        const eff_cat = if (catalog_id.len == 0) _.catalog_id.asSlice() else catalog_id;
        const created_or_replaced = _.components.upsertComponent(
            id,
            component_type,
            eff_cat,
            props_json,
            accessibility_json,
        )?;
        _.dirty_components.pushUnique(id)?;
        return created_or_replaced;
    }

    fn removeComponent(*_, id: string): bool {
        const removed = _.components.removeComponent(id);
        if (removed) {
            _.dirty_components.pushUnique(id) catch {};
        }
        return removed;
    }

    fn updateData(*_, path: string, json_val: string): void ! StateError {
        _.data_model.updateFromJson(path, json_val) catch return StateError.DataError;
    }

    fn deleteData(*_, path: string): void ! StateError {
        _.data_model.deletePath(path) catch return StateError.DataError;
    }

    fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.dirty_components.deinit();
        _.data_model.deinit();
        _.components.deinit();
        _.root_id.deinit();
        _.catalog_id.deinit();
        _.surface_id.deinit();
    }
}

/// Manages the lifecycle of all active surfaces.
/// - `createSurface` rejects duplicate active IDs (`StateError.DuplicateSurfaceId`)
/// - `deleteSurface` is idempotent and releases the ID for subsequent reuse
pub struct SurfaceGroupModel {
    alloc: std.mem.Allocator;
    surfaces: ManagedVec<SurfaceModel>;
    index_map: ManagedStringMap<usize>;

    static fn init(alloc: std.mem.Allocator): SurfaceGroupModel {
        return SurfaceGroupModel{
            alloc: alloc,
            surfaces: ManagedVec<SurfaceModel>.init(alloc),
            index_map: ManagedStringMap<usize>.init(alloc),
        };
    }

    fn activeCount(): usize {
        return _.surfaces.length();
    }

    fn hasSurface(surface_id: string): bool {
        return _.index_map.contains(surface_id);
    }

    fn createSurface(
        *_,
        surface_id: string,
        catalog_id: string,
        send_data_model: bool,
    ): void ! StateError {
        if (_.index_map.contains(surface_id)) return StateError.DuplicateSurfaceId;
        let surf = SurfaceModel.init(_.alloc, surface_id, catalog_id, send_data_model)?;
        const idx = _.surfaces.length();
        _.surfaces.push(move surf) catch return StateError.OutOfMemory;
        _.index_map.put(surface_id, idx) catch return StateError.OutOfMemory;
    }

    fn deleteSurface(*_, surface_id: string): bool {
        const idx = _.index_map.fetchRemove(surface_id) orelse return false;
        if (idx >= _.surfaces.length()) return false;
        const last_idx = _.surfaces.length() - 1;
        if (target := _.surfaces.atMut(idx)) {
            target.deinit();
        }
        if (idx != last_idx) {
            if (last_surf := _.surfaces.atMut(last_idx)) {
                if (dst := _.surfaces.atMut(idx)) {
                    dst.* = last_surf.*;
                }
                if (moved_slot := _.surfaces.atMut(idx)) {
                    _.index_map.put(moved_slot.getSurfaceId(), idx) catch {};
                }
            }
        }
        _.surfaces.len = last_idx;
        _.surfaces.items = _.surfaces.buf[0..last_idx];
        return true;
    }

    fn getSurface(*_, surface_id: string): (*const SurfaceModel)? {
        if (idx := _.index_map.get(surface_id)) {
            if (idx < _.surfaces.length()) {
                return &_.surfaces.buf[idx];
            }
        }
        return null;
    }

    fn getSurfaceMut(*_, surface_id: string): (*SurfaceModel)? {
        if (idx := _.index_map.get(surface_id)) {
            return _.surfaces.atMut(idx);
        }
        return null;
    }

    fn activeIds(): StringList ! StateError {
        let out = StringList.init(_.alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.surfaces.length()) : (i += 1) {
            out.push(_.surfaces.buf[i].getSurfaceId())?;
        }
        return out;
    }

    fn clear(*_) {
        let i: usize = 0;
        while (i < _.surfaces.length()) : (i += 1) {
            if (surf := _.surfaces.atMut(i)) {
                surf.deinit();
            }
        }
        _.surfaces.clear();
        _.index_map.clearRetainingCapacity();
    }

    fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.surfaces.length()) : (i += 1) {
            if (surf := _.surfaces.atMut(i)) {
                surf.deinit();
            }
        }
        _.index_map.deinit();
        _.surfaces.deinit();
    }
}
