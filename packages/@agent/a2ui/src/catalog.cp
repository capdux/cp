// Origin: https://github.com/a2ui-project/a2ui (Apache-2.0, commit dcc9f18) — catalogs/basic/v1/catalog.json & catalogs/mcp/v1/catalog.json
// @agent/a2ui/catalog — Pure-CP, Zero-FFI, Strict-RAII A2UI v1.0 catalog & mixed-catalog registry with basic/v1 and mcp/v1 built-ins.

const std = @import("std");
import { OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";
import { BASIC_V1_CATALOG_ID, MCP_V1_CATALOG_ID } from "./protocol.cp";

pub err CatalogError {
    OutOfMemory,
    CatalogNotFound,
    ComponentNotFound,
    FunctionNotFound,
    InvalidUrlContext,
}

// ============================================================================
// 1. URL Context Annotation (x-a2ui-url-context)
// ============================================================================

pub enum UrlContext: u8 {
    None = 0,
    Media = 1,
    Navigation = 2,
    Embed = 3,

    fn asString(): []const u8 {
        return switch (_) {
            .None => "none",
            .Media => "media",
            .Navigation => "navigation",
            .Embed => "embed",
        };
    }

    static fn fromString(raw: []const u8): UrlContext? {
        if (std.mem.eql(u8, raw, "none")) return .None;
        if (std.mem.eql(u8, raw, "media")) return .Media;
        if (std.mem.eql(u8, raw, "navigation")) return .Navigation;
        if (std.mem.eql(u8, raw, "embed")) return .Embed;
        return null;
    }

    /// Deterministic tie-break order: embed > navigation > media > none.
    fn merge(other: UrlContext): UrlContext {
        if (_ == .Embed || other == .Embed) return .Embed;
        if (_ == .Navigation || other == .Navigation) return .Navigation;
        if (_ == .Media || other == .Media) return .Media;
        return .None;
    }
}

pub struct UrlPropRule {
    pub prop_name: OwnedStr,
    pub context: UrlContext = .None,

    pub static fn init(alloc: std.mem.Allocator, prop_name: []const u8, ctx: UrlContext): CatalogError!UrlPropRule {
        let s = OwnedStr.fromSlice(alloc, prop_name) catch return CatalogError.OutOfMemory;
        return UrlPropRule{
            prop_name: move s,
            context: ctx,
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.prop_name.~init();
    }
}

// ============================================================================
// 2. ComponentApi & FunctionApi Definitions
// ============================================================================

pub struct ComponentApi {
    pub alloc: std.mem.Allocator,
    pub name: OwnedStr,
    pub description: OwnedStr,
    pub required_props: ManagedVec<OwnedStr>,
    pub allowed_parents: ManagedVec<OwnedStr>,
    pub has_parent_restriction: bool = false,
    pub allowed_children: ManagedVec<OwnedStr>,
    pub has_child_restriction: bool = false,
    pub url_props: ManagedVec<UrlPropRule>,
    pub supports_checks: bool = false,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, description: []const u8): CatalogError!ComponentApi {
        let n = OwnedStr.fromSlice(alloc, name) catch return CatalogError.OutOfMemory;
        let d = OwnedStr.fromSlice(alloc, description) catch return CatalogError.OutOfMemory;
        return ComponentApi{
            alloc: alloc,
            name: move n,
            description: move d,
            required_props: ManagedVec<OwnedStr>.init(alloc),
            allowed_parents: ManagedVec<OwnedStr>.init(alloc),
            has_parent_restriction: false,
            allowed_children: ManagedVec<OwnedStr>.init(alloc),
            has_child_restriction: false,
            url_props: ManagedVec<UrlPropRule>.init(alloc),
            supports_checks: false,
        };
    }

    pub fn addRequiredProp(*_, prop: []const u8): CatalogError!void {
        let s = OwnedStr.fromSlice(_.alloc, prop) catch return CatalogError.OutOfMemory;
        _.required_props.push(move s) catch return CatalogError.OutOfMemory;
    }

    pub fn addAllowedParent(*_, parent_name: []const u8): CatalogError!void {
        _.has_parent_restriction = true;
        let s = OwnedStr.fromSlice(_.alloc, parent_name) catch return CatalogError.OutOfMemory;
        _.allowed_parents.push(move s) catch return CatalogError.OutOfMemory;
    }

    pub fn addAllowedChild(*_, child_name: []const u8): CatalogError!void {
        _.has_child_restriction = true;
        let s = OwnedStr.fromSlice(_.alloc, child_name) catch return CatalogError.OutOfMemory;
        _.allowed_children.push(move s) catch return CatalogError.OutOfMemory;
    }

    pub fn addUrlProp(*_, prop_name: []const u8, ctx: UrlContext): CatalogError!void {
        let rule = UrlPropRule.init(_.alloc, prop_name, ctx)?;
        _.url_props.push(move rule) catch return CatalogError.OutOfMemory;
    }

    pub fn getUrlContext(prop_name: []const u8): UrlContext? {
        let i: usize = 0;
        while (i < _.url_props.len) : (i += 1) {
            if (std.mem.eql(u8, _.url_props.items[i].prop_name.asSlice(), prop_name)) {
                return _.url_props.items[i].context;
            }
        }
        return null;
    }

    pub fn isParentAllowed(parent_component: []const u8): bool {
        if (!_.has_parent_restriction) return true;
        let i: usize = 0;
        while (i < _.allowed_parents.len) : (i += 1) {
            if (std.mem.eql(u8, _.allowed_parents.items[i].asSlice(), parent_component)) return true;
        }
        return false;
    }

    pub fn isChildAllowed(child_component: []const u8): bool {
        if (!_.has_child_restriction) return true;
        let i: usize = 0;
        while (i < _.allowed_children.len) : (i += 1) {
            if (std.mem.eql(u8, _.allowed_children.items[i].asSlice(), child_component)) return true;
        }
        return false;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.required_props.len) : (i += 1) {
            _.required_props.items[i].~init();
        }
        _.required_props.~init();

        let j: usize = 0;
        while (j < _.allowed_parents.len) : (j += 1) {
            _.allowed_parents.items[j].~init();
        }
        _.allowed_parents.~init();

        let k: usize = 0;
        while (k < _.allowed_children.len) : (k += 1) {
            _.allowed_children.items[k].~init();
        }
        _.allowed_children.~init();

        let m: usize = 0;
        while (m < _.url_props.len) : (m += 1) {
            _.url_props.items[m].~init();
        }
        _.url_props.~init();

        _.name.~init();
        _.description.~init();
    }
}

pub struct FunctionApi {
    pub alloc: std.mem.Allocator,
    pub name: OwnedStr,
    pub description: OwnedStr,
    pub return_type: OwnedStr,
    pub required_args: ManagedVec<OwnedStr>,
    pub optional_args: ManagedVec<OwnedStr>,
    pub is_system: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: []const u8,
        return_type: []const u8,
        description: []const u8,
        is_system: bool,
    ): CatalogError!FunctionApi {
        let n = OwnedStr.fromSlice(alloc, name) catch return CatalogError.OutOfMemory;
        let rt = OwnedStr.fromSlice(alloc, return_type) catch return CatalogError.OutOfMemory;
        let d = OwnedStr.fromSlice(alloc, description) catch return CatalogError.OutOfMemory;
        return FunctionApi{
            alloc: alloc,
            name: move n,
            description: move d,
            return_type: move rt,
            required_args: ManagedVec<OwnedStr>.init(alloc),
            optional_args: ManagedVec<OwnedStr>.init(alloc),
            is_system: is_system,
        };
    }

    pub fn addRequiredArg(*_, arg_name: []const u8): CatalogError!void {
        let s = OwnedStr.fromSlice(_.alloc, arg_name) catch return CatalogError.OutOfMemory;
        _.required_args.push(move s) catch return CatalogError.OutOfMemory;
    }

    pub fn addOptionalArg(*_, arg_name: []const u8): CatalogError!void {
        let s = OwnedStr.fromSlice(_.alloc, arg_name) catch return CatalogError.OutOfMemory;
        _.optional_args.push(move s) catch return CatalogError.OutOfMemory;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.required_args.len) : (i += 1) {
            _.required_args.items[i].~init();
        }
        _.required_args.~init();

        let j: usize = 0;
        while (j < _.optional_args.len) : (j += 1) {
            _.optional_args.items[j].~init();
        }
        _.optional_args.~init();

        _.name.~init();
        _.description.~init();
        _.return_type.~init();
    }
}

// ============================================================================
// 3. Catalog & Mixed-Catalog Registry
// ============================================================================

pub struct Catalog {
    pub alloc: std.mem.Allocator,
    pub catalog_id: OwnedStr,
    pub protocol_version: OwnedStr,
    pub title: OwnedStr,
    pub components: ManagedVec<ComponentApi>,
    pub component_index: ManagedStringMap<usize>,
    pub functions: ManagedVec<FunctionApi>,
    pub function_index: ManagedStringMap<usize>,

    pub static fn init(alloc: std.mem.Allocator, catalog_id: []const u8, protocol_version: []const u8, title: []const u8): CatalogError!Catalog {
        let cid = OwnedStr.fromSlice(alloc, catalog_id) catch return CatalogError.OutOfMemory;
        let pv = OwnedStr.fromSlice(alloc, protocol_version) catch return CatalogError.OutOfMemory;
        let t = OwnedStr.fromSlice(alloc, title) catch return CatalogError.OutOfMemory;
        return Catalog{
            alloc: alloc,
            catalog_id: move cid,
            protocol_version: move pv,
            title: move t,
            components: ManagedVec<ComponentApi>.init(alloc),
            component_index: ManagedStringMap<usize>.init(alloc),
            functions: ManagedVec<FunctionApi>.init(alloc),
            function_index: ManagedStringMap<usize>.init(alloc),
        };
    }

    pub fn registerComponent(*_, move comp: ComponentApi): CatalogError!void {
        const idx = _.components.len;
        _.component_index.put(comp.name.asSlice(), idx) catch return CatalogError.OutOfMemory;
        _.components.push(move comp) catch return CatalogError.OutOfMemory;
    }

    pub fn registerFunction(*_, move func: FunctionApi): CatalogError!void {
        const idx = _.functions.len;
        _.function_index.put(func.name.asSlice(), idx) catch return CatalogError.OutOfMemory;
        _.functions.push(move func) catch return CatalogError.OutOfMemory;
    }

    pub fn getComponent(name: []const u8): (*const ComponentApi)? {
        if (idx := _.component_index.get(name)) {
            const items = _.components.asSlice();
            if (idx < items.len) return &items[idx];
        }
        return null;
    }

    pub fn getFunction(name: []const u8): (*const FunctionApi)? {
        if (idx := _.function_index.get(name)) {
            const items = _.functions.asSlice();
            if (idx < items.len) return &items[idx];
        }
        return null;
    }

    pub fn hasComponent(name: []const u8): bool {
        return _.component_index.contains(name);
    }

    pub fn hasFunction(name: []const u8): bool {
        return _.function_index.contains(name);
    }

    pub fn componentCount(): usize {
        return _.components.len;
    }

    pub fn functionCount(): usize {
        return _.functions.len;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.components.len) : (i += 1) {
            _.components.items[i].~init();
        }
        _.components.~init();
        _.component_index.~init();

        let j: usize = 0;
        while (j < _.functions.len) : (j += 1) {
            _.functions.items[j].~init();
        }
        _.functions.~init();
        _.function_index.~init();

        _.catalog_id.~init();
        _.protocol_version.~init();
        _.title.~init();
    }
}

pub struct ResolvedComponent {
    pub catalog_id: []const u8,
    pub api: *const ComponentApi,
}

pub struct ResolvedFunction {
    pub catalog_id: []const u8,
    pub api: *const FunctionApi,
}

pub struct CatalogRegistry {
    pub alloc: std.mem.Allocator,
    pub catalogs: ManagedVec<Catalog>,
    pub catalog_index: ManagedStringMap<usize>,
    pub default_catalog_id: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator): CatalogRegistry {
        return CatalogRegistry{
            alloc: alloc,
            catalogs: ManagedVec<Catalog>.init(alloc),
            catalog_index: ManagedStringMap<usize>.init(alloc),
            default_catalog_id: OwnedStr.init(alloc),
        };
    }

    pub fn registerCatalog(*_, move cat: Catalog): CatalogError!void {
        const idx = _.catalogs.len;
        if (_.default_catalog_id.isEmpty()) {
            _.default_catalog_id.appendSlice(cat.catalog_id.asSlice()) catch return CatalogError.OutOfMemory;
        }
        _.catalog_index.put(cat.catalog_id.asSlice(), idx) catch return CatalogError.OutOfMemory;
        _.catalogs.push(move cat) catch return CatalogError.OutOfMemory;
    }

    pub fn setDefaultCatalog(*_, catalog_id: []const u8): CatalogError!void {
        _.default_catalog_id.clear();
        _.default_catalog_id.appendSlice(catalog_id) catch return CatalogError.OutOfMemory;
    }

    pub fn getCatalog(catalog_id: []const u8): (*const Catalog)? {
        if (idx := _.catalog_index.get(catalog_id)) {
            const items = _.catalogs.asSlice();
            if (idx < items.len) return &items[idx];
        }
        return null;
    }

    pub fn hasCatalog(catalog_id: []const u8): bool {
        return _.catalog_index.contains(catalog_id);
    }

    pub fn catalogCount(): usize {
        return _.catalogs.len;
    }

    /// Resolves a component across mixed catalogs:
    /// 1) Component `@catalogId` override -> 2) Surface default `catalogId` -> 3) Registry default.
    pub fn resolveComponent(
        component_name: []const u8,
        override_catalog_id: []const u8,
        surface_catalog_id: []const u8,
    ): ResolvedComponent? {
        const target_id = if (override_catalog_id.len > 0)
            override_catalog_id
        else if (surface_catalog_id.len > 0)
            surface_catalog_id
        else
            _.default_catalog_id.asSlice();

        if (cat := _.getCatalog(target_id)) {
            if (api := cat.getComponent(component_name)) {
                return ResolvedComponent{
                    catalog_id: cat.catalog_id.asSlice(),
                    api: api,
                };
            }
        }
        return null;
    }

    /// Resolves a function across mixed catalogs:
    /// 1) Function `catalogId` override -> 2) Surface default `catalogId` -> 3) Registry default.
    pub fn resolveFunction(
        function_name: []const u8,
        override_catalog_id: []const u8,
        surface_catalog_id: []const u8,
    ): ResolvedFunction? {
        const target_id = if (override_catalog_id.len > 0)
            override_catalog_id
        else if (surface_catalog_id.len > 0)
            surface_catalog_id
        else
            _.default_catalog_id.asSlice();

        if (cat := _.getCatalog(target_id)) {
            if (api := cat.getFunction(function_name)) {
                return ResolvedFunction{
                    catalog_id: cat.catalog_id.asSlice(),
                    api: api,
                };
            }
        }
        return null;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.catalogs.len) : (i += 1) {
            _.catalogs.items[i].~init();
        }
        _.catalogs.~init();
        _.catalog_index.~init();
        _.default_catalog_id.~init();
    }
}

// ============================================================================
// 4. Built-in Catalogs: basic/v1 (18 components + 15 functions) & mcp/v1
// ============================================================================

fn regComp(
    cat: *Catalog,
    name: []const u8,
    desc: []const u8,
    req1: []const u8,
    req2: []const u8,
    url1: []const u8,
    url2: []const u8,
    checks: bool,
): CatalogError!void {
    let c = ComponentApi.init(cat.alloc, name, desc)?;
    c.supports_checks = checks;
    if (req1.len > 0) c.addRequiredProp(req1)?;
    if (req2.len > 0) c.addRequiredProp(req2)?;
    if (url1.len > 0) c.addUrlProp(url1, .Media)?;
    if (url2.len > 0) c.addUrlProp(url2, .Media)?;
    cat.registerComponent(move c)?;
}

fn regFunc(
    cat: *Catalog,
    name: []const u8,
    ret_type: []const u8,
    desc: []const u8,
    is_sys: bool,
    req1: []const u8,
    req2: []const u8,
): CatalogError!void {
    let f = FunctionApi.init(cat.alloc, name, ret_type, desc, is_sys)?;
    if (req1.len > 0) f.addRequiredArg(req1)?;
    if (req2.len > 0) f.addRequiredArg(req2)?;
    cat.registerFunction(move f)?;
}

pub fn createBasicV1Catalog(alloc: std.mem.Allocator): CatalogError!Catalog {
    let cat = Catalog.init(alloc, BASIC_V1_CATALOG_ID, "1.0", "A2UI Basic Catalog")?;

    // 18 standard basic/v1 components
    regComp(*cat, "Text", "Displays text content with optional semantic variant.", "text", "", "", "", false)?;
    regComp(*cat, "Image", "Displays an image from a URL.", "url", "", "url", "", false)?;
    regComp(*cat, "Icon", "Displays a standard icon or custom SVG path.", "name", "", "", "", false)?;
    regComp(*cat, "Video", "Plays video content with optional poster image.", "url", "", "url", "posterUrl", false)?;
    regComp(*cat, "AudioPlayer", "Plays audio content from a URL.", "url", "", "url", "", false)?;
    regComp(*cat, "Row", "Arranges child components horizontally.", "children", "", "", "", false)?;
    regComp(*cat, "Column", "Arranges child components vertically.", "children", "", "", "", false)?;
    regComp(*cat, "List", "Displays a scrollable list of child components.", "children", "", "", "", false)?;
    regComp(*cat, "Card", "Visual container card wrapping a single child component.", "child", "", "", "", false)?;
    regComp(*cat, "Tabs", "Tabbed container switching between child views.", "tabs", "", "", "", false)?;
    regComp(*cat, "Modal", "Modal dialog with trigger and content child components.", "trigger", "content", "", "", false)?;
    regComp(*cat, "Divider", "Visual separator line.", "", "", "", "", false)?;
    regComp(*cat, "Button", "Interactive button triggering an action.", "", "", "", "", true)?;
    regComp(*cat, "TextField", "Text input field supporting validation checks.", "", "", "", "", true)?;
    regComp(*cat, "CheckBox", "Boolean checkbox input.", "", "", "", "", true)?;
    regComp(*cat, "ChoicePicker", "Single or multi-select choice picker.", "", "", "", "", true)?;
    regComp(*cat, "Slider", "Numeric range slider input.", "", "", "", "", true)?;
    regComp(*cat, "DateTimeInput", "Date and/or time picker input.", "", "", "", "", true)?;

    // 14 standard basic/v1 catalog functions + @index system function
    regFunc(*cat, "required", "validationResult", "Checks that a value is present and non-empty.", false, "value", "")?;
    regFunc(*cat, "regex", "validationResult", "Checks that a string matches a regular expression.", false, "value", "pattern")?;
    regFunc(*cat, "length", "validationResult", "Checks string length against min/max bounds.", false, "value", "")?;
    regFunc(*cat, "numeric", "validationResult", "Checks numeric value against min/max bounds.", false, "value", "")?;
    regFunc(*cat, "email", "validationResult", "Checks that a string is a valid email address.", false, "value", "")?;
    regFunc(*cat, "formatString", "string", "Interpolates data bindings and functions into a string.", false, "value", "")?;
    regFunc(*cat, "formatNumber", "string", "Formats a number with locale decimals and grouping.", false, "value", "")?;
    regFunc(*cat, "formatCurrency", "string", "Formats a numeric amount with ISO currency code.", false, "value", "currency")?;
    regFunc(*cat, "formatDate", "string", "Formats a date/time value according to format string.", false, "value", "format")?;
    regFunc(*cat, "pluralize", "string", "Selects pluralized text variant based on numeric count.", false, "value", "other")?;
    regFunc(*cat, "openUrl", "void", "Opens a navigation URL after user activation and policy check.", false, "url", "")?;
    regFunc(*cat, "and", "boolean", "Logical AND over boolean values.", false, "values", "")?;
    regFunc(*cat, "or", "boolean", "Logical OR over boolean values.", false, "values", "")?;
    regFunc(*cat, "not", "boolean", "Logical NOT over a boolean value.", false, "value", "")?;
    regFunc(*cat, "@index", "number", "Returns 0-based index of current item in a template list.", true, "", "")?;

    return cat;
}

pub fn createMcpV1Catalog(alloc: std.mem.Allocator): CatalogError!Catalog {
    let cat = Catalog.init(alloc, MCP_V1_CATALOG_ID, "1.0", "A2UI MCP Catalog")?;

    regComp(*cat, "McpApp", "Renders a sandboxed MCP App via double-iframe isolation.", "htmlContent", "", "", "", false)?;

    regFunc(*cat, "callMcpTool", "any", "Invokes a tool on a connected MCP server.", false, "name", "")?;
    regFunc(*cat, "transformData", "any", "Evaluates a JMESPath expression against input data.", false, "jmespath", "data")?;
    regFunc(*cat, "updateDataModel", "any", "Writes key-value pairs to the surface data model.", false, "updates", "")?;
    regFunc(*cat, "split", "any", "Splits a string into an array of substrings.", false, "value", "separator")?;
    regFunc(*cat, "regexCapture", "any", "Extracts capture groups from the first regex match.", false, "value", "pattern")?;

    return cat;
}

pub fn createDefaultRegistry(alloc: std.mem.Allocator): CatalogError!CatalogRegistry {
    let reg = CatalogRegistry.init(alloc);
    let basic = createBasicV1Catalog(alloc)?;
    let mcp = createMcpV1Catalog(alloc)?;
    reg.registerCatalog(move basic)?;
    reg.registerCatalog(move mcp)?;
    reg.setDefaultCatalog(BASIC_V1_CATALOG_ID)?;
    return reg;
}
