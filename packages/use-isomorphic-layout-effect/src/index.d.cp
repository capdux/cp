// Type definitions for CP

export class DomEnvironment {
    has_window: bool,
    has_document: bool,
    has_create_element: bool,
    fn browser(): DomEnvironment;
    fn server(): DomEnvironment;
    fn isBrowser(): bool;
}

export enum EffectKind {
    use_layout_effect,
    use_effect
}

export fn selectIsomorphicLayoutEffect(env: DomEnvironment): EffectKind;
export fn runIsomorphicLayoutEffect(env: DomEnvironment, cb: &(usize) => bool, dep_hash: usize): EffectKind;
