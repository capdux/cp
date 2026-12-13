// Upstream crates.io/muda@0.22.2 API & platform parity module 02/08
const std = @import("std");
import { MudaSymbolEntry } from "./muda_parity_01.cp";

// crates.io/muda@0.22.2 util::next_id (fn, 74 LOC)
pub fn mudaSym02_Util_NextId(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "util",
        item_kind: "fn",
        symbol_name: "next_id",
        upstream_file_loc: 74,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 util::Counter (struct, 74 LOC)
pub fn mudaSym02_Util_Counter(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "util",
        item_kind: "struct",
        symbol_name: "Counter",
        upstream_file_loc: 74,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 util::fn (const, 74 LOC)
pub fn mudaSym02_Util_Fn(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "util",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 74,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 util::next (fn, 74 LOC)
pub fn mudaSym02_Util_Next(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "util",
        item_kind: "fn",
        symbol_name: "next",
        upstream_file_loc: 74,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 util::strip_mnemonic (fn, 74 LOC)
pub fn mudaSym02_Util_StripMnemonic(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "util",
        item_kind: "fn",
        symbol_name: "strip_mnemonic",
        upstream_file_loc: 74,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 util::strips_mnemonics (fn, 74 LOC)
pub fn mudaSym02_Util_StripsMnemonics(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "util",
        item_kind: "fn",
        symbol_name: "strips_mnemonics",
        upstream_file_loc: 74,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk::to_gtk (fn, 482 LOC)
pub fn mudaSym02_AcceleratorGtk_ToGtk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk",
        item_kind: "fn",
        symbol_name: "to_gtk",
        upstream_file_loc: 482,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk::modifiers_to_gdk_modifier_type (fn, 482 LOC)
pub fn mudaSym02_AcceleratorGtk_ModifiersToGdkModifierType(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk",
        item_kind: "fn",
        symbol_name: "modifiers_to_gdk_modifier_type",
        upstream_file_loc: 482,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk::code_to_gdk_key (fn, 482 LOC)
pub fn mudaSym02_AcceleratorGtk_CodeToGdkKey(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk",
        item_kind: "fn",
        symbol_name: "code_to_gdk_key",
        upstream_file_loc: 482,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk::key_to_gdk_key (fn, 482 LOC)
pub fn mudaSym02_AcceleratorGtk_KeyToGdkKey(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk",
        item_kind: "fn",
        symbol_name: "key_to_gdk_key",
        upstream_file_loc: 482,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk::character_to_gdk_key (fn, 482 LOC)
pub fn mudaSym02_AcceleratorGtk_CharacterToGdkKey(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk",
        item_kind: "fn",
        symbol_name: "character_to_gdk_key",
        upstream_file_loc: 482,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk::gdk_key_from_name (fn, 482 LOC)
pub fn mudaSym02_AcceleratorGtk_GdkKeyFromName(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk",
        item_kind: "fn",
        symbol_name: "gdk_key_from_name",
        upstream_file_loc: 482,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk::single_character (fn, 482 LOC)
pub fn mudaSym02_AcceleratorGtk_SingleCharacter(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk",
        item_kind: "fn",
        symbol_name: "single_character",
        upstream_file_loc: 482,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk::code_to_gdk_key_name (fn, 482 LOC)
pub fn mudaSym02_AcceleratorGtk_CodeToGdkKeyName(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk",
        item_kind: "fn",
        symbol_name: "code_to_gdk_key_name",
        upstream_file_loc: 482,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk::key_to_gdk_named_key_name (fn, 482 LOC)
pub fn mudaSym02_AcceleratorGtk_KeyToGdkNamedKeyName(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk",
        item_kind: "fn",
        symbol_name: "key_to_gdk_named_key_name",
        upstream_file_loc: 482,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk4::to_gtk (fn, 516 LOC)
pub fn mudaSym02_AcceleratorGtk4_ToGtk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk4",
        item_kind: "fn",
        symbol_name: "to_gtk",
        upstream_file_loc: 516,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk4::modifiers_to_gtk (fn, 516 LOC)
pub fn mudaSym02_AcceleratorGtk4_ModifiersToGtk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk4",
        item_kind: "fn",
        symbol_name: "modifiers_to_gtk",
        upstream_file_loc: 516,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk4::code_to_gtk (fn, 516 LOC)
pub fn mudaSym02_AcceleratorGtk4_CodeToGtk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk4",
        item_kind: "fn",
        symbol_name: "code_to_gtk",
        upstream_file_loc: 516,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk4::key_to_gtk (fn, 516 LOC)
pub fn mudaSym02_AcceleratorGtk4_KeyToGtk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk4",
        item_kind: "fn",
        symbol_name: "key_to_gtk",
        upstream_file_loc: 516,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk4::gdk_key_name_to_gtk (fn, 516 LOC)
pub fn mudaSym02_AcceleratorGtk4_GdkKeyNameToGtk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk4",
        item_kind: "fn",
        symbol_name: "gdk_key_name_to_gtk",
        upstream_file_loc: 516,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk4::character_to_gtk (fn, 516 LOC)
pub fn mudaSym02_AcceleratorGtk4_CharacterToGtk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk4",
        item_kind: "fn",
        symbol_name: "character_to_gtk",
        upstream_file_loc: 516,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk4::unicode_character_to_gtk (fn, 516 LOC)
pub fn mudaSym02_AcceleratorGtk4_UnicodeCharacterToGtk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk4",
        item_kind: "fn",
        symbol_name: "unicode_character_to_gtk",
        upstream_file_loc: 516,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk4::code_to_gdk_key_name (fn, 516 LOC)
pub fn mudaSym02_AcceleratorGtk4_CodeToGdkKeyName(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk4",
        item_kind: "fn",
        symbol_name: "code_to_gdk_key_name",
        upstream_file_loc: 516,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::gtk4::key_to_gdk_named_key_name (fn, 516 LOC)
pub fn mudaSym02_AcceleratorGtk4_KeyToGdkNamedKeyName(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::gtk4",
        item_kind: "fn",
        symbol_name: "key_to_gdk_named_key_name",
        upstream_file_loc: 516,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::ios::dlsym (fn, 251 LOC)
pub fn mudaSym02_AcceleratorIos_Dlsym(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::ios",
        item_kind: "fn",
        symbol_name: "dlsym",
        upstream_file_loc: 251,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::ios::RTLD_DEFAULT (const, 251 LOC)
pub fn mudaSym02_AcceleratorIos_RTLDDEFAULT(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::ios",
        item_kind: "const",
        symbol_name: "RTLD_DEFAULT",
        upstream_file_loc: 251,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::ios::key_input_constant (fn, 251 LOC)
pub fn mudaSym02_AcceleratorIos_KeyInputConstant(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::ios",
        item_kind: "fn",
        symbol_name: "key_input_constant",
        upstream_file_loc: 251,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::ios::key_input (fn, 251 LOC)
pub fn mudaSym02_AcceleratorIos_KeyInput(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::ios",
        item_kind: "fn",
        symbol_name: "key_input",
        upstream_file_loc: 251,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::ios::modifier_flags (fn, 251 LOC)
pub fn mudaSym02_AcceleratorIos_ModifierFlags(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::ios",
        item_kind: "fn",
        symbol_name: "modifier_flags",
        upstream_file_loc: 251,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::ios::modifiers_to_flags (fn, 251 LOC)
pub fn mudaSym02_AcceleratorIos_ModifiersToFlags(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::ios",
        item_kind: "fn",
        symbol_name: "modifiers_to_flags",
        upstream_file_loc: 251,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::ios::code_key_input (fn, 251 LOC)
pub fn mudaSym02_AcceleratorIos_CodeKeyInput(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::ios",
        item_kind: "fn",
        symbol_name: "code_key_input",
        upstream_file_loc: 251,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::ios::named_key_input (fn, 251 LOC)
pub fn mudaSym02_AcceleratorIos_NamedKeyInput(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::ios",
        item_kind: "fn",
        symbol_name: "named_key_input",
        upstream_file_loc: 251,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::ios::code_is_numpad (fn, 251 LOC)
pub fn mudaSym02_AcceleratorIos_CodeIsNumpad(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::ios",
        item_kind: "fn",
        symbol_name: "code_is_numpad",
        upstream_file_loc: 251,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::macos::key_equivalent (fn, 311 LOC)
pub fn mudaSym02_AcceleratorMacos_KeyEquivalent(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::macos",
        item_kind: "fn",
        symbol_name: "key_equivalent",
        upstream_file_loc: 311,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::macos::modifier_mask (fn, 311 LOC)
pub fn mudaSym02_AcceleratorMacos_ModifierMask(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::macos",
        item_kind: "fn",
        symbol_name: "modifier_mask",
        upstream_file_loc: 311,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::macos::modifiers_to_mask (fn, 311 LOC)
pub fn mudaSym02_AcceleratorMacos_ModifiersToMask(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::macos",
        item_kind: "fn",
        symbol_name: "modifiers_to_mask",
        upstream_file_loc: 311,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::macos::code_key_equivalent (fn, 311 LOC)
pub fn mudaSym02_AcceleratorMacos_CodeKeyEquivalent(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::macos",
        item_kind: "fn",
        symbol_name: "code_key_equivalent",
        upstream_file_loc: 311,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::macos::key_key_equivalent (fn, 311 LOC)
pub fn mudaSym02_AcceleratorMacos_KeyKeyEquivalent(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::macos",
        item_kind: "fn",
        symbol_name: "key_key_equivalent",
        upstream_file_loc: 311,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::macos::named_key_key_equivalent (fn, 311 LOC)
pub fn mudaSym02_AcceleratorMacos_NamedKeyKeyEquivalent(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::macos",
        item_kind: "fn",
        symbol_name: "named_key_key_equivalent",
        upstream_file_loc: 311,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::macos::character_key_equivalent (fn, 311 LOC)
pub fn mudaSym02_AcceleratorMacos_CharacterKeyEquivalent(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::macos",
        item_kind: "fn",
        symbol_name: "character_key_equivalent",
        upstream_file_loc: 311,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::macos::code_is_numpad (fn, 311 LOC)
pub fn mudaSym02_AcceleratorMacos_CodeIsNumpad(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::macos",
        item_kind: "fn",
        symbol_name: "code_is_numpad",
        upstream_file_loc: 311,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::CMD_OR_CTRL (const, 1200 LOC)
pub fn mudaSym02_Accelerator_CMDORCTRL(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "const",
        symbol_name: "CMD_OR_CTRL",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::AcceleratorParseError (enum, 1200 LOC)
pub fn mudaSym02_Accelerator_AcceleratorParseError(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "enum",
        symbol_name: "AcceleratorParseError",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::Accelerator (struct, 1200 LOC)
pub fn mudaSym02_Accelerator_Accelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "struct",
        symbol_name: "Accelerator",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::MenuAccelerator (enum, 1200 LOC)
pub fn mudaSym02_Accelerator_MenuAccelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "enum",
        symbol_name: "MenuAccelerator",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::new (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::generate_hash (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_GenerateHash(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "generate_hash",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::id (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_Id(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "id",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::modifiers (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_Modifiers(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "modifiers",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::key (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_Key(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "key",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::matches (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_Matches(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "matches",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::Err (type, 1200 LOC)
pub fn mudaSym02_Accelerator_Err(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "type",
        symbol_name: "Err",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::from_str (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_FromStr(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "from_str",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::Error (type, 1200 LOC)
pub fn mudaSym02_Accelerator_Error(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "type",
        symbol_name: "Error",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::try_from (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_TryFrom(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "try_from",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::parse_accelerator (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_ParseAccelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "parse_accelerator",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::split_key_and_modifiers (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_SplitKeyAndModifiers(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "split_key_and_modifiers",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::parse_modifiers (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_ParseModifiers(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "parse_modifiers",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::parse_modifier (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_ParseModifier(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "parse_modifier",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::parse_code (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_ParseCode(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "parse_code",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::parse_named_code (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_ParseNamedCode(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "parse_named_code",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::KeyAccelerator (struct, 1200 LOC)
pub fn mudaSym02_Accelerator_KeyAccelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "struct",
        symbol_name: "KeyAccelerator",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::parse_key_accelerator (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_ParseKeyAccelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "parse_key_accelerator",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::parse_key (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_ParseKey(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "parse_key",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::parse_named_key (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_ParseNamedKey(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "parse_named_key",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::test_parse_accelerator (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_TestParseAccelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "test_parse_accelerator",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::test_parse_accelerator_error (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_TestParseAcceleratorError(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "test_parse_accelerator_error",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::test_parse_key_accelerator_error (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_TestParseKeyAcceleratorError(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "test_parse_key_accelerator_error",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::test_equality (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_TestEquality(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "test_equality",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::test_parse_key_accelerator (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_TestParseKeyAccelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "test_parse_key_accelerator",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::test_key_accelerator_equality (fn, 1200 LOC)
pub fn mudaSym02_Accelerator_TestKeyAcceleratorEquality(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator",
        item_kind: "fn",
        symbol_name: "test_key_accelerator_equality",
        upstream_file_loc: 1200,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::VK_KEY_SCAN_KEY_MASK (const, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_VKKEYSCANKEYMASK(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "const",
        symbol_name: "VK_KEY_SCAN_KEY_MASK",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::VK_KEY_SCAN_SHIFT (const, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_VKKEYSCANSHIFT(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "const",
        symbol_name: "VK_KEY_SCAN_SHIFT",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::VK_KEY_SCAN_CONTROL (const, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_VKKEYSCANCONTROL(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "const",
        symbol_name: "VK_KEY_SCAN_CONTROL",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::VK_KEY_SCAN_ALT (const, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_VKKEYSCANALT(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "const",
        symbol_name: "VK_KEY_SCAN_ALT",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::to_accel (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_ToAccel(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "to_accel",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::accelerator_to_accel (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_AcceleratorToAccel(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "accelerator_to_accel",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::code_to_vk (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_CodeToVk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "code_to_vk",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::key_to_vk (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_KeyToVk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "key_to_vk",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::named_key_to_vk (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_NamedKeyToVk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "named_key_to_vk",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::character_to_vk (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_CharacterToVk(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "character_to_vk",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::fmt (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_Fmt(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "fmt",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::write_modifiers (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_WriteModifiers(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "write_modifiers",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::code_display (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_CodeDisplay(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "code_display",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::key_display (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_KeyDisplay(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "key_display",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::named_key_display (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_NamedKeyDisplay(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "named_key_display",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 accelerator::windows::character_display (fn, 691 LOC)
pub fn mudaSym02_AcceleratorWindows_CharacterDisplay(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "accelerator::windows",
        item_kind: "fn",
        symbol_name: "character_display",
        upstream_file_loc: 691,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 builders::check::CheckMenuItemBuilder (struct, 114 LOC)
pub fn mudaSym02_BuildersCheck_CheckMenuItemBuilder(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::check",
        item_kind: "struct",
        symbol_name: "CheckMenuItemBuilder",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::check::default (fn, 114 LOC)
pub fn mudaSym02_BuildersCheck_Default(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::check",
        item_kind: "fn",
        symbol_name: "default",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::check::new (fn, 114 LOC)
pub fn mudaSym02_BuildersCheck_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::check",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::check::id (fn, 114 LOC)
pub fn mudaSym02_BuildersCheck_Id(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::check",
        item_kind: "fn",
        symbol_name: "id",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::check::text (fn, 114 LOC)
pub fn mudaSym02_BuildersCheck_Text(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::check",
        item_kind: "fn",
        symbol_name: "text",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::check::enabled (fn, 114 LOC)
pub fn mudaSym02_BuildersCheck_Enabled(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::check",
        item_kind: "fn",
        symbol_name: "enabled",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::check::checked (fn, 114 LOC)
pub fn mudaSym02_BuildersCheck_Checked(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::check",
        item_kind: "fn",
        symbol_name: "checked",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::check::accelerator (fn, 114 LOC)
pub fn mudaSym02_BuildersCheck_Accelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::check",
        item_kind: "fn",
        symbol_name: "accelerator",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::check::key_accelerator (fn, 114 LOC)
pub fn mudaSym02_BuildersCheck_KeyAccelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::check",
        item_kind: "fn",
        symbol_name: "key_accelerator",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::check::build (fn, 114 LOC)
pub fn mudaSym02_BuildersCheck_Build(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::check",
        item_kind: "fn",
        symbol_name: "build",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::icon::IconMenuItemBuilder (struct, 154 LOC)
pub fn mudaSym02_BuildersIcon_IconMenuItemBuilder(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::icon",
        item_kind: "struct",
        symbol_name: "IconMenuItemBuilder",
        upstream_file_loc: 154,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::icon::default (fn, 154 LOC)
pub fn mudaSym02_BuildersIcon_Default(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::icon",
        item_kind: "fn",
        symbol_name: "default",
        upstream_file_loc: 154,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::icon::new (fn, 154 LOC)
pub fn mudaSym02_BuildersIcon_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::icon",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 154,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::icon::id (fn, 154 LOC)
pub fn mudaSym02_BuildersIcon_Id(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::icon",
        item_kind: "fn",
        symbol_name: "id",
        upstream_file_loc: 154,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::icon::text (fn, 154 LOC)
pub fn mudaSym02_BuildersIcon_Text(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::icon",
        item_kind: "fn",
        symbol_name: "text",
        upstream_file_loc: 154,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::icon::enabled (fn, 154 LOC)
pub fn mudaSym02_BuildersIcon_Enabled(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::icon",
        item_kind: "fn",
        symbol_name: "enabled",
        upstream_file_loc: 154,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::icon::icon (fn, 154 LOC)
pub fn mudaSym02_BuildersIcon_Icon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::icon",
        item_kind: "fn",
        symbol_name: "icon",
        upstream_file_loc: 154,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::icon::native_icon (fn, 154 LOC)
pub fn mudaSym02_BuildersIcon_NativeIcon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::icon",
        item_kind: "fn",
        symbol_name: "native_icon",
        upstream_file_loc: 154,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::icon::accelerator (fn, 154 LOC)
pub fn mudaSym02_BuildersIcon_Accelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::icon",
        item_kind: "fn",
        symbol_name: "accelerator",
        upstream_file_loc: 154,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::icon::key_accelerator (fn, 154 LOC)
pub fn mudaSym02_BuildersIcon_KeyAccelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::icon",
        item_kind: "fn",
        symbol_name: "key_accelerator",
        upstream_file_loc: 154,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::icon::build (fn, 154 LOC)
pub fn mudaSym02_BuildersIcon_Build(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::icon",
        item_kind: "fn",
        symbol_name: "build",
        upstream_file_loc: 154,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::normal::MenuItemBuilder (struct, 106 LOC)
pub fn mudaSym02_BuildersNormal_MenuItemBuilder(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::normal",
        item_kind: "struct",
        symbol_name: "MenuItemBuilder",
        upstream_file_loc: 106,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::normal::default (fn, 106 LOC)
pub fn mudaSym02_BuildersNormal_Default(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::normal",
        item_kind: "fn",
        symbol_name: "default",
        upstream_file_loc: 106,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::normal::new (fn, 106 LOC)
pub fn mudaSym02_BuildersNormal_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::normal",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 106,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::normal::id (fn, 106 LOC)
pub fn mudaSym02_BuildersNormal_Id(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::normal",
        item_kind: "fn",
        symbol_name: "id",
        upstream_file_loc: 106,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::normal::text (fn, 106 LOC)
pub fn mudaSym02_BuildersNormal_Text(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::normal",
        item_kind: "fn",
        symbol_name: "text",
        upstream_file_loc: 106,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::normal::enabled (fn, 106 LOC)
pub fn mudaSym02_BuildersNormal_Enabled(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::normal",
        item_kind: "fn",
        symbol_name: "enabled",
        upstream_file_loc: 106,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::normal::accelerator (fn, 106 LOC)
pub fn mudaSym02_BuildersNormal_Accelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::normal",
        item_kind: "fn",
        symbol_name: "accelerator",
        upstream_file_loc: 106,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::normal::key_accelerator (fn, 106 LOC)
pub fn mudaSym02_BuildersNormal_KeyAccelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::normal",
        item_kind: "fn",
        symbol_name: "key_accelerator",
        upstream_file_loc: 106,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::normal::build (fn, 106 LOC)
pub fn mudaSym02_BuildersNormal_Build(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::normal",
        item_kind: "fn",
        symbol_name: "build",
        upstream_file_loc: 106,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 builders::submenu::SubmenuBuilder (struct, 130 LOC)
pub fn mudaSym02_BuildersSubmenu_SubmenuBuilder(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "builders::submenu",
        item_kind: "struct",
        symbol_name: "SubmenuBuilder",
        upstream_file_loc: 130,
        is_platform_impl: false,
    };
}

pub const MUDA_PARITY_02_COUNT: usize = 118;
