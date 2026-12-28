// Origin: Unified barrel entry for @cap/ui (Phase 1 Pure Safe CP GPU UI Engine, ported from _ref/blood/pkg/ui MIT commit 302a713fa5f2)
// Exposes structured namespaces to avoid cross-submodule symbol collisions while preserving direct access.

import style_mod from "./style.cp";
import gpu_mod from "./gpu/index.cp";
import slab_mod from "./slab/index.cp";
import motion_mod from "./motion/index.cp";
import text_mod from "./text/index.cp";
import field_mod from "./field/index.cp";
import view_mod from "./view/index.cp";
import host_mod from "./host/index.cp";
import inspect_mod from "./inspect/index.cp";
import kit_mod from "./kit/index.cp";
import a2ui_mod from "./a2uiRenderer.cp";

pub const style = style_mod;
pub const gpu = gpu_mod;
pub const slab = slab_mod;
pub const motion = motion_mod;
pub const text = text_mod;
pub const field = field_mod;
pub const view = view_mod;
pub const host = host_mod;
pub const inspect = inspect_mod;
pub const kit = kit_mod;
pub const a2ui = a2ui_mod;

pub fn version(): []const u8 {
    return "0.1.0";
}
