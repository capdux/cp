// packages/bon/src/ide.cp — Builder attribute configuration and IDE completion metadata
// Ported 1:1 from crates.io/bon@3.10.3 (src/__/ide.rs)

/// Visibility string used in `#[builder(builder_type(vis = "..."))]`.
pub struct VisibilityString {
    pub raw: string;

    pub static fn privateVis(): VisibilityString {
        return VisibilityString { raw: "" };
    }

    pub static fn publicVis(): VisibilityString {
        return VisibilityString { raw: "pub" };
    }

    pub static fn crateVis(): VisibilityString {
        return VisibilityString { raw: "pub(crate)" };
    }

    pub fn isValid(): bool {
        return _.raw == "" || _.raw == "pub" || _.raw == "pub(crate)" || _.raw == "pub(super)";
    }
}

/// Configuration for a generated symbol (builder_type, finish_fn, start_fn, state_mod).
pub struct GeneratedItemConfig {
    pub name: string;
    pub vis: VisibilityString;
    pub doc: string;

    pub static fn defaults(name: string): GeneratedItemConfig {
        return GeneratedItemConfig {
            name: name,
            vis: VisibilityString.publicVis(),
            doc: "",
        };
    }
}

/// Rules configured via `#[builder(on(..., into, required, overwritable))]`.
pub struct OnRuleConfig {
    pub into_enabled: bool;
    pub required_enabled: bool;
    pub overwritable_enabled: bool;

    pub static fn defaults(): OnRuleConfig {
        return OnRuleConfig {
            into_enabled: false,
            required_enabled: false,
            overwritable_enabled: false,
        };
    }
}

/// Derive flags configured via `#[builder(derive(Debug, Clone, Into, IntoFuture))]`.
pub struct DeriveFlags {
    pub debug: bool;
    pub clone: bool;
    pub into: bool;
    pub into_future: bool;

    pub static fn none(): DeriveFlags {
        return DeriveFlags {
            debug: false,
            clone: false,
            into: false,
            into_future: false,
        };
    }
}

/// Top-level `#[builder(...)]` attribute specification matching `bon::__::ide::builder`.
pub struct BuilderAttrConfig {
    pub builder_type: GeneratedItemConfig;
    pub finish_fn: GeneratedItemConfig;
    pub start_fn: GeneratedItemConfig;
    pub state_mod: GeneratedItemConfig;
    pub on_rules: OnRuleConfig;
    pub derives: DeriveFlags;
    pub crate_path: string;

    pub static fn forStruct(struct_name: string): BuilderAttrConfig {
        return BuilderAttrConfig {
            builder_type: GeneratedItemConfig.defaults(struct_name),
            finish_fn: GeneratedItemConfig.defaults("build"),
            start_fn: GeneratedItemConfig.defaults("builder"),
            state_mod: GeneratedItemConfig.defaults("state"),
            on_rules: OnRuleConfig.defaults(),
            derives: DeriveFlags.none(),
            crate_path: "bon",
        };
    }
}
