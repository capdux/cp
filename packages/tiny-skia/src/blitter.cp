// Ported 1:1 from tiny-skia@0.12.0 `src/blitter.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { ScreenIntRect } from "./geom.cp";

/// Mask is used to describe 1-2 pixel alpha bitmaps for anti-aliased hairline blitting.
pub struct BlitMask {
    pub image: [2]u8,
    pub bounds: ScreenIntRect,
    pub row_bytes: u32,
}

/// Blitter is responsible for writing pixels into destination memory.
///
/// Coordinates passed to `blit*` calls are in destination pixel space.
pub trait Blitter {
    /// Blits a horizontal run of one or more pixels.
    fn blitH(*_, x: u32, y: u32, width: u32);

    /// Blits a horizontal run of antialiased pixels with sparse RLE runs.
    fn blitAntiH(*_, x: u32, y: u32, antialias: []u8, runs: []u16);

    /// Blits a vertical run of pixels with a constant alpha value.
    fn blitV(*_, x: u32, y: u32, height: u32, alpha: u8);

    /// Blits two horizontally adjacent antialiased pixels.
    fn blitAntiH2(*_, x: u32, y: u32, alpha0: u8, alpha1: u8);

    /// Blits two vertically adjacent antialiased pixels.
    fn blitAntiV2(*_, x: u32, y: u32, alpha0: u8, alpha1: u8);

    /// Blits a solid rectangle one or more pixels wide.
    fn blitRect(*_, rect: ScreenIntRect);

    /// Blits a pattern of pixels defined by a rectangle-clipped mask.
    fn blitMask(*_, mask: *const BlitMask, clip: ScreenIntRect);
}
