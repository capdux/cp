// Render effects: Transform, Clip, Opacity (port of render/effects.ts)
import { TransformMatrix } from "../css/property_descriptors.cp";
import { QuadPath } from "./geometry.cp";

pub enum EffectType {
    Transform,
    Clip,
    Opacity,
}

pub const EFFECT_TARGET_BACKGROUND_BORDERS: u32 = 1 << 1;
pub const EFFECT_TARGET_CONTENT: u32 = 1 << 2;
pub const EFFECT_TARGET_ALL: u32 = EFFECT_TARGET_BACKGROUND_BORDERS | EFFECT_TARGET_CONTENT;

pub struct RenderEffect {
    pub kind: EffectType,
    pub target: u32,
    pub offset_x: f64 = 0.0,
    pub offset_y: f64 = 0.0,
    pub matrix: TransformMatrix = TransformMatrix.identity(),
    pub clip_path: QuadPath? = null,
    pub opacity: f64 = 1.0,

    pub static fn transform(offset_x: f64, offset_y: f64, matrix: TransformMatrix): RenderEffect {
        return RenderEffect {
            kind: EffectType.Transform,
            target: EFFECT_TARGET_ALL,
            offset_x: offset_x,
            offset_y: offset_y,
            matrix: matrix,
        };
    }

    pub static fn clip(path: QuadPath, target: u32): RenderEffect {
        return RenderEffect {
            kind: EffectType.Clip,
            target: target,
            clip_path: path,
        };
    }

    pub static fn makeOpacity(alpha: f64): RenderEffect {
        return RenderEffect {
            kind: EffectType.Opacity,
            target: EFFECT_TARGET_ALL,
            opacity: alpha,
        };
    }
}

pub fn isTransformEffect(e: RenderEffect): bool {
    return e.kind == EffectType.Transform;
}

pub fn isClipEffect(e: RenderEffect): bool {
    return e.kind == EffectType.Clip;
}

pub fn isOpacityEffect(e: RenderEffect): bool {
    return e.kind == EffectType.Opacity;
}
