"""Build a StarCraft: Remastered Terran Classic diffuse+teamcolour RGBA PNG from SC Evo Complete's
SCVSCBW_KMC diffuse/emissive textures.

SC Evo Complete's SCVSCBW.m3 / SCVSCBW_KMC.m3 share Blizzard's BlizzCon 2018 Classic Brood War SCV
mesh and UV layout, but SCVSCBW_KMC ships with the Kel-Morian Combine gold/hazard skin (with team
colour on the shins and upper biceps instead of the lower forearm cuffs). This script deterministically
remaps the KMC diffuse onto the standard Remastered Terran palette (cool blue-grey steel armor,
dark charcoal twin thrusters with yellow rim stripe, emissive-masked work lamps, bronze tool tips,
and shaded metallic team-colour cuffs exclusively on the lower forearms).

    scv_classic_tex.py KMC_DIFF.dds KMC_EMIS.dds OUT_RGBA.png
"""
import argparse
import os
import cv2
import numpy as np
from PIL import Image


def to_terran_steel(L):
    """Map luminance [0..255] to StarCraft: Remastered SCV cool blue-steel plating."""
    t = np.clip(L / 255.0, 0.0, 1.0)
    g = np.power(t, 0.88)
    r = np.clip((0.82 * g + 0.02 * np.sqrt(g)) * 255.0, 0.0, 255.0)
    gr = np.clip((0.91 * g + 0.03 * np.sqrt(g)) * 255.0, 0.0, 255.0)
    b = np.clip((1.12 * g + 0.08 * np.sqrt(g)) * 255.0, 0.0, 255.0)
    hi = np.clip((g - 0.78) / 0.22, 0.0, 1.0)
    r = r * (1.0 - 0.35 * hi) + 235.0 * (0.35 * hi)
    gr = gr * (1.0 - 0.25 * hi) + 243.0 * (0.25 * hi)
    b = np.minimum(b, 255.0)
    return np.stack([r, gr, b], axis=-1)


def build_classic_scv_texture(diff_path, emis_path):
    kmc = np.array(Image.open(diff_path).convert('RGBA'), dtype=np.float64)
    emis = np.array(Image.open(emis_path).convert('RGB'), dtype=np.float64)
    H, W = kmc.shape[:2]
    if emis.shape[:2] != (H, W):
        emis = np.array(Image.fromarray(emis.astype(np.uint8)).resize((W, H), Image.BILINEAR), dtype=np.float64)
    R, G, B, A = kmc[..., 0], kmc[..., 1], kmc[..., 2], kmc[..., 3]
    Y, X = np.mgrid[0:H, 0:W]

    lum = 0.299 * R + 0.587 * G + 0.114 * B
    maxc = np.maximum(np.maximum(R, G), B)
    minc = np.minimum(np.minimum(R, G), B)
    sat = (maxc - minc) / np.maximum(maxc, 1.0)

    # Scale UV coordinates if texture is not 1024x1024
    sx, sy = W / 1024.0, H / 1024.0
    Xu, Yu = X / sx, Y / sy

    # Regions preserved from original KMC UV layout:
    # - Twin rear thruster barrels (#29) keep dark gunmetal + authentic yellow top-rim stripe
    thruster_barrel = (Xu >= 460) & (Xu <= 785) & (Yu >= 805)
    # - Blue cockpit visor slit (#5)
    visor = (Xu >= 620) & (Xu <= 730) & (Yu >= 15) & (Yu <= 265) & (B > R + 20)
    # - Actual emissive work lights (identified cleanly from the emissive map; avoids cockpit paint flecks)
    work_lights = (emis.max(axis=-1) > 45.0) & (~((Xu <= 465) & (Yu >= 465)))
    # - Right fusion cutter / left clamp tips (#10, #13) for warm bronze/steel accent
    tools_accent = (((Xu >= 420) & (Xu <= 460) & (Yu >= 140) & (Yu <= 240))
                    | ((Xu >= 590) & (Xu <= 625) & (Yu >= 95) & (Yu <= 260)))

    out_rgb = kmc[..., :3].copy()

    # 1. Convert warm KMC gold/brown armor into cool Remastered blue-steel
    steel_gold = to_terran_steel(np.clip(lum * 1.25 + 18.0, 0.0, 255.0))
    warm_w = np.clip((R - B - 6.0) / 26.0, 0.0, 1.0)
    warm_w = np.where(thruster_barrel | visor | work_lights, 0.0, warm_w)
    out_rgb = out_rgb * (1.0 - warm_w[..., None]) + steel_gold * warm_w[..., None]

    # 2. Cool-shift mid/bright neutral armor plates while keeping dark mechanical joints/feet gunmetal
    cool_grey = to_terran_steel(np.clip(lum * 1.06 + 6.0, 0.0, 255.0))
    mid_w = np.clip((lum - 55.0) / 55.0, 0.0, 1.0) * (1.0 - warm_w) * np.clip(1.0 - sat * 2.5, 0.0, 1.0)
    mid_w = np.where(thruster_barrel | visor | work_lights, 0.0, mid_w)
    out_rgb = out_rgb * (1.0 - 0.75 * mid_w[..., None]) + cool_grey * (0.75 * mid_w[..., None])

    # 3. Seamlessly replace KMC white team-colour bands on shins (#18) and upper arms (#28) with steel
    oldtc_w = np.clip((255.0 - A) / 160.0, 0.0, 1.0)
    target_base = np.where(Yu > 700, 174.0, 158.0)
    norm_lum = np.clip(target_base + (lum - 222.0) * 1.15, 70.0, 238.0)
    steel_oldtc = to_terran_steel(norm_lum)
    out_rgb = out_rgb * (1.0 - oldtc_w[..., None]) + steel_oldtc * oldtc_w[..., None]

    # 4. Warm steel-bronze tint on cutter/clamp tips (matches Remastered bronze drill/pincer)
    tool_bronze = np.stack([
        np.clip(lum * 1.18 + 20.0, 0.0, 255.0),
        np.clip(lum * 0.96 + 10.0, 0.0, 255.0),
        np.clip(lum * 0.62, 0.0, 255.0),
    ], axis=-1)
    out_rgb = np.where(tools_accent[..., None], out_rgb * 0.45 + tool_bronze * 0.55, out_rgb)

    # 5. Paint Remastered team-colour cuff on the lower forearm band of island #28 (replacing KMC hazard stripes)
    x_lim = int(round(465 * sx))
    y_lo, y_hi = int(round(710 * sy)), int(round(880 * sy))
    xs_arc = np.arange(x_lim)
    y_bot_white = np.full(x_lim, np.nan)
    for x in range(int(round(10 * sx)), int(round(455 * sx))):
        ys = np.where(A[y_lo:y_hi, x] < 128)[0]
        if len(ys):
            y_bot_white[x] = y_lo + ys.max()
    valid = ~np.isnan(y_bot_white)
    poly = np.polyfit(xs_arc[valid], y_bot_white[valid], 2)
    y_curve_white = np.polyval(poly, np.arange(W))
    y_cuff_start = y_curve_white + 52.0 * sy

    in_island28 = (Xu <= 465) & (Yu >= 705) & ((R + G + B) > 15)
    cuff_mask = in_island28 & (Y >= y_cuff_start[None, :])
    cuff_f = cv2.GaussianBlur(cuff_mask.astype(np.float32), (5, 5), 1.0)
    cuff_f = np.where(in_island28, cuff_f, 0.0)

    # Keep micro-scratches/rivets only (high-pass removes the wide KMC diagonal stripes)
    lum_blur = cv2.GaussianBlur(lum.astype(np.float32), (0, 0), 3.0 * sx)
    hi_detail = np.clip((lum - lum_blur) * 0.45, -18.0, 18.0)

    # Shaded metallic neutral-cool base at Remastered teamcolour diffuse luminance (~145..175)
    # so fp_render.h's `player_rgb * (lum/255 * 1.6)` preserves crisp 3D highlights & dark red shadows
    cuff_t = np.clip((Y - y_cuff_start[None, :]) / (118.0 * sy), 0.0, 1.0)
    bevel = 16.0 * np.exp(-0.5 * ((cuff_t - 0.10) / 0.07) ** 2)
    wrist_ao = -28.0 * np.clip((cuff_t - 0.82) / 0.18, 0.0, 1.0)
    x_norm = (Xu - 225.0) / 230.0
    wrap_ao = -18.0 * np.clip(x_norm * x_norm, 0.0, 1.0)
    seam_top = np.exp(-0.5 * ((Y - y_cuff_start[None, :]) / (2.2 * sy)) ** 2) * in_island28
    seam_mid = np.exp(-0.5 * ((cuff_t - 0.55) / 0.022) ** 2) * in_island28

    cuff_lum = np.clip(162.0 + bevel + wrist_ao + wrap_ao + hi_detail - 55.0 * seam_top - 16.0 * seam_mid, 65.0, 215.0)
    cuff_rgb = np.stack([cuff_lum * 0.96, cuff_lum * 0.98, np.minimum(cuff_lum * 1.08, 225.0)], axis=-1)

    out_rgb = out_rgb * (1.0 - cuff_f[..., None]) + cuff_rgb * cuff_f[..., None]
    out_a = np.where(cuff_f > 0.25, 255.0 * (1.0 - cuff_f * (1.0 - 0.4 * seam_top)), 255.0)

    return np.concatenate([np.clip(out_rgb + 0.5, 0, 255), np.clip(out_a[..., None] + 0.5, 0, 255)], axis=-1).astype(np.uint8)


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('kmc_diff')
    ap.add_argument('kmc_emis')
    ap.add_argument('out_png')
    o = ap.parse_args()
    os.makedirs(os.path.dirname(os.path.abspath(o.out_png)), exist_ok=True)
    rgba = build_classic_scv_texture(o.kmc_diff, o.kmc_emis)
    Image.fromarray(rgba).save(o.out_png)
    print('wrote', o.out_png, rgba.shape)
