// auto-bind descriptor helper for npm/d@1.0.2
pub const CtxPtr = (*anyopaque)?;
pub const ContextResolver = *const fn (CtxPtr) CtxPtr;
pub const BoundMethodFn = *const fn (CtxPtr) i64;

pub struct AutoBindOptions {
    pub overwrite_definition: bool = false,
    pub resolve_context: ContextResolver? = null,
}

pub struct BoundCall {
    pub method: *const fn (CtxPtr) i64,
    pub ctx: CtxPtr,

    pub fn invoke(): i64 {
        const f = _.method;
        return f(_.ctx);
    }
}

pub struct AutoBindDescriptor {
    pub name: []const u8,
    pub method: *const fn (CtxPtr) i64,
    pub configurable: bool,
    pub enumerable: bool,
    pub options: AutoBindOptions,
    pub is_bound: bool,
    pub bound_ctx: CtxPtr,

    /// Lazily binds `method` to `target_ctx` (or `resolve_context(target_ctx)`).
    pub fn get(*_, target_ctx: CtxPtr): BoundCall {
        if (!_.options.overwrite_definition && _.is_bound) {
            return BoundCall { method: _.method, ctx: _.bound_ctx };
        }
        let resolved = target_ctx;
        if (resolver := _.options.resolve_context) {
            resolved = resolver(target_ctx);
        }
        _.bound_ctx = resolved;
        _.is_bound = true;
        return BoundCall { method: _.method, ctx: resolved };
    }
}

pub fn autoBind(name: []const u8, method: *const fn (CtxPtr) i64, configurable: bool, enumerable: bool, options: AutoBindOptions): AutoBindDescriptor {
    return AutoBindDescriptor {
        name: name,
        method: method,
        configurable: configurable,
        enumerable: enumerable,
        options: options,
        is_bound: false,
        bound_ctx: null,
    };
}
