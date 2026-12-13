// Source: npm/use-isomorphic-layout-effect@1.2.1 (https://github.com/Andarist/use-isomorphic-layout-effect, MIT) | Upstream LOC: 47 -> CP LOC: 42 (89.4%)

/// Runtime environment probe mirroring `typeof document !== 'undefined'`.
pub struct DomEnvironment {
    pub has_window: bool,
    pub has_document: bool,
    pub has_create_element: bool,

    pub static fn browser(): DomEnvironment {
        return DomEnvironment{ has_window: true, has_document: true, has_create_element: true };
    }

    pub static fn server(): DomEnvironment {
        return DomEnvironment{ has_window: false, has_document: false, has_create_element: false };
    }

    pub fn isBrowser(): bool {
        return _.has_window and _.has_document and _.has_create_element;
    }
}

/// Selected React effect hook strategy.
pub enum EffectKind {
    use_layout_effect,
    use_effect,
}

/// Effect callback signature returning optional cleanup flag.
pub const EffectCallback = *const fn (usize) bool;

/// Choose `useLayoutEffect` in browser environments and `useEffect` on SSR.
pub fn selectIsomorphicLayoutEffect(env: DomEnvironment): EffectKind {
    if (env.isBrowser()) return .use_layout_effect;
    return .use_effect;
}

/// Execute an isomorphic layout effect and report which hook ran.
pub fn runIsomorphicLayoutEffect(env: DomEnvironment, cb: *const fn (usize) bool, dep_hash: usize): EffectKind {
    let kind = selectIsomorphicLayoutEffect(env);
    let _cleaned = cb(dep_hash);
    return kind;
}
