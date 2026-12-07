// SPDX-License-Identifier: LGPL-2.1-only
//! Block compression for surface textures. Plain pixels take 4 bytes each;
//! BC1 (solid textures) takes half a byte and BC3 (textures with alpha) one
//! byte, so the same video memory holds four to eight times as many. Each
//! 4x4 block keeps two end colours and, per pixel, which of the shades
//! between them is nearest.

/// Encodes one RGBA level whose width and height are multiples of 4: BC3
/// with alpha, BC1 without. Blocks run left to right, top to bottom.
pub(crate) fn encode(width: u32, height: u32, rgba: &[u8], alpha: bool) -> Vec<u8> {
    let (across, down) = ((width / 4) as usize, (height / 4) as usize);
    let size = if alpha { 16 } else { 8 };
    let mut out = vec![0_u8; across * down * size];
    let mut block = [[0_u8; 4]; 16];
    for by in 0..down {
        for bx in 0..across {
            for y in 0..4 {
                let row = ((by * 4 + y) * width as usize + bx * 4) * 4;
                for x in 0..4 {
                    block[y * 4 + x].copy_from_slice(&rgba[row + x * 4..row + x * 4 + 4]);
                }
            }
            let at = (by * across + bx) * size;
            if alpha {
                alpha_block(&block, &mut out[at..at + 8]);
                color_block(&block, &mut out[at + 8..at + 16]);
            } else {
                color_block(&block, &mut out[at..at + 8]);
            }
        }
    }
    out
}

/// Whether any pixel is less than fully solid.
pub(crate) fn has_alpha(rgba: &[u8]) -> bool {
    rgba.chunks_exact(4).any(|pixel| pixel[3] != 255)
}

fn to_565(colour: [f32; 3]) -> u16 {
    let level = |value: f32, top: f32| (value.clamp(0.0, 255.0) * top / 255.0 + 0.5) as u16;
    (level(colour[0], 31.0) << 11) | (level(colour[1], 63.0) << 5) | level(colour[2], 31.0)
}

fn from_565(value: u16) -> [i32; 3] {
    let (r, g, b) = (
        i32::from((value >> 11) & 31),
        i32::from((value >> 5) & 63),
        i32::from(value & 31),
    );
    [(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)]
}

/// Two end colours from the block's colour box, its diagonal turned to
/// follow the way red and blue run against green, pulled in a little since
/// the very corners are seldom hit. Each pixel then takes the nearest of the
/// four shades.
fn color_block(block: &[[u8; 4]; 16], out: &mut [u8]) {
    let mut low = [255.0_f32; 3];
    let mut high = [0.0_f32; 3];
    let mut mean = [0.0_f32; 3];
    for pixel in block {
        for c in 0..3 {
            let value = f32::from(pixel[c]);
            low[c] = low[c].min(value);
            high[c] = high[c].max(value);
            mean[c] += value / 16.0;
        }
    }
    let (mut red_green, mut blue_green) = (0.0_f32, 0.0_f32);
    for pixel in block {
        let green = f32::from(pixel[1]) - mean[1];
        red_green += (f32::from(pixel[0]) - mean[0]) * green;
        blue_green += (f32::from(pixel[2]) - mean[2]) * green;
    }
    let mut first = high;
    let mut second = low;
    if red_green < 0.0 {
        std::mem::swap(&mut first[0], &mut second[0]);
    }
    if blue_green < 0.0 {
        std::mem::swap(&mut first[2], &mut second[2]);
    }
    for c in 0..3 {
        let inset = (first[c] - second[c]) / 16.0;
        first[c] -= inset;
        second[c] += inset;
    }
    let (mut a, mut b) = (to_565(first), to_565(second));
    // The first end must be the larger number for four shades.
    if a < b {
        std::mem::swap(&mut a, &mut b);
    }
    out[0..2].copy_from_slice(&a.to_le_bytes());
    out[2..4].copy_from_slice(&b.to_le_bytes());
    let mut bits = 0_u32;
    if a != b {
        let (pa, pb) = (from_565(a), from_565(b));
        let mix = |x: i32, y: i32| (2 * x + y) / 3;
        let shades = [
            pa,
            pb,
            [mix(pa[0], pb[0]), mix(pa[1], pb[1]), mix(pa[2], pb[2])],
            [mix(pb[0], pa[0]), mix(pb[1], pa[1]), mix(pb[2], pa[2])],
        ];
        for (i, pixel) in block.iter().enumerate() {
            let nearest = (0..4_u32)
                .min_by_key(|&s| {
                    let shade = shades[s as usize];
                    (0..3)
                        .map(|c| {
                            let d = i32::from(pixel[c]) - shade[c];
                            d * d
                        })
                        .sum::<i32>()
                })
                .unwrap_or(0);
            bits |= nearest << (i * 2);
        }
    }
    out[4..8].copy_from_slice(&bits.to_le_bytes());
}

/// Alpha as its own block: the highest and lowest value, six steps between,
/// three bits per pixel for the nearest.
fn alpha_block(block: &[[u8; 4]; 16], out: &mut [u8]) {
    let low = block.iter().map(|p| p[3]).min().unwrap_or(255);
    let high = block.iter().map(|p| p[3]).max().unwrap_or(255);
    out[0] = high;
    out[1] = low;
    let mut bits = 0_u64;
    if high != low {
        let (h, l) = (i32::from(high), i32::from(low));
        // Codes: 0 high, 1 low, 2..7 from near high to near low.
        let values: [i32; 8] = [
            h,
            l,
            (6 * h + l) / 7,
            (5 * h + 2 * l) / 7,
            (4 * h + 3 * l) / 7,
            (3 * h + 4 * l) / 7,
            (2 * h + 5 * l) / 7,
            (h + 6 * l) / 7,
        ];
        for (i, pixel) in block.iter().enumerate() {
            let a = i32::from(pixel[3]);
            let nearest = (0..8_u64)
                .min_by_key(|&code| (values[code as usize] - a).abs())
                .unwrap_or(0);
            bits |= nearest << (i * 3);
        }
    }
    out[2..8].copy_from_slice(&bits.to_le_bytes()[..6]);
}

#[cfg(test)]
mod checks {
    use super::*;

    fn decode_colour(block: &[u8]) -> Vec<[i32; 3]> {
        let a = u16::from_le_bytes([block[0], block[1]]);
        let b = u16::from_le_bytes([block[2], block[3]]);
        let bits = u32::from_le_bytes([block[4], block[5], block[6], block[7]]);
        let (pa, pb) = (from_565(a), from_565(b));
        let mix = |x: i32, y: i32| (2 * x + y) / 3;
        let shades = if a > b {
            [
                pa,
                pb,
                [mix(pa[0], pb[0]), mix(pa[1], pb[1]), mix(pa[2], pb[2])],
                [mix(pb[0], pa[0]), mix(pb[1], pa[1]), mix(pb[2], pa[2])],
            ]
        } else {
            [pa, pb, pa, pa]
        };
        (0..16).map(|i| shades[((bits >> (i * 2)) & 3) as usize]).collect()
    }

    #[test]
    fn solid_and_gradient_blocks_stay_close() {
        // One flat colour comes back within the 5-6-5 step.
        let flat: Vec<u8> = (0..16).flat_map(|_| [200_u8, 100, 40, 255]).collect();
        let packed = encode(4, 4, &flat, false);
        assert_eq!(packed.len(), 8);
        for colour in decode_colour(&packed) {
            assert!((colour[0] - 200).abs() <= 8 && (colour[1] - 100).abs() <= 4 && (colour[2] - 40).abs() <= 8);
        }
        // A grey ramp keeps its order and stays near each value.
        let ramp: Vec<u8> = (0..16).flat_map(|i| { let v = (i * 16) as u8; [v, v, v, 255] }).collect();
        let shades = decode_colour(&encode(4, 4, &ramp, false));
        for (i, colour) in shades.iter().enumerate() {
            assert!((colour[1] - i as i32 * 16).abs() <= 48, "pixel {i}: {colour:?}");
        }
        assert!(shades[0][1] < shades[15][1]);
    }

    #[test]
    fn cut_out_alpha_is_exact() {
        let cut: Vec<u8> = (0..16).flat_map(|i| [90_u8, 160, 60, if i % 2 == 0 { 0 } else { 255 }]).collect();
        assert!(has_alpha(&cut));
        let packed = encode(4, 4, &cut, true);
        assert_eq!(packed.len(), 16);
        assert_eq!((packed[0], packed[1]), (255, 0));
        let mut bits = [0_u8; 8];
        bits[..6].copy_from_slice(&packed[2..8]);
        let bits = u64::from_le_bytes(bits);
        for i in 0..16 {
            let code = (bits >> (i * 3)) & 7;
            assert_eq!(code, if i % 2 == 0 { 1 } else { 0 });
        }
        let solid: Vec<u8> = (0..16).flat_map(|_| [1_u8, 2, 3, 255]).collect();
        assert!(!has_alpha(&solid));
    }
}
