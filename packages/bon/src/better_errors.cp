// packages/bon/src/better_errors.cp — Diagnostic error helpers for bon builder states
// Ported 1:1 from crates.io/bon@3.10.3 (src/__/better_errors.rs)

/// Error categories emitted when builder state transitions fail.
pub enum BuilderErrorKind {
    MemberNotSet,
    MemberAlreadySet,
    UnknownMember,
    InvalidVisibility,
    InvalidIdentifier,
}

/// Structured builder diagnostic carrying member name and guidance message.
pub struct BuilderDiagnostic {
    pub kind: BuilderErrorKind;
    pub builder_name: string;
    pub member_name: string;
    pub message: string;

    pub static fn memberNotSet(builder_name: string, member_name: string): BuilderDiagnostic {
        return BuilderDiagnostic {
            kind: BuilderErrorKind.MemberNotSet,
            builder_name: builder_name,
            member_name: member_name,
            message: "the member was not set, but this method requires it to be set",
        };
    }

    pub static fn memberAlreadySet(builder_name: string, member_name: string): BuilderDiagnostic {
        return BuilderDiagnostic {
            kind: BuilderErrorKind.MemberAlreadySet,
            builder_name: builder_name,
            member_name: member_name,
            message: "the member was already set, but this method requires it to be unset",
        };
    }

    pub static fn unknownMember(builder_name: string, member_name: string): BuilderDiagnostic {
        return BuilderDiagnostic {
            kind: BuilderErrorKind.UnknownMember,
            builder_name: builder_name,
            member_name: member_name,
            message: "unknown builder member referenced",
        };
    }

    pub fn isStateError(): bool {
        return _.kind == BuilderErrorKind.MemberNotSet || _.kind == BuilderErrorKind.MemberAlreadySet;
    }
}

/// Equivalent to upstream `better_errors::unimplemented_trait_msg` helper.
pub fn diagnosticMessageForKind(kind: BuilderErrorKind): string {
    match (kind) {
        BuilderErrorKind.MemberNotSet => return "the member was not set, but this method requires it to be set",
        BuilderErrorKind.MemberAlreadySet => return "the member was already set, but this method requires it to be unset",
        BuilderErrorKind.UnknownMember => return "the specified member does not exist on this builder",
        BuilderErrorKind.InvalidVisibility => return "invalid visibility string; expected \"\", \"pub\", or \"pub(crate)\"",
        BuilderErrorKind.InvalidIdentifier => return "invalid identifier in builder attribute",
    }
}
